#include <Arduino.h>
#include <M5Unified.h>
#include <LittleFS.h>
#include <FS.h>
#include "ui.h"
#include "state.h"   // <-- ÚJ: aktív kliens, log
#include "audio.h"   // <-- ÚJ: fejhallgató + lejátszás állapota
#include <OpenFontRender.h>
#include <esp_heap_caps.h>
#include "protocol.h"  // Ezt is!

void ui_on_touch(int x, int y);
void ui_on_playpause_touched();
static void draw_logo_once();   // elődeklaráció, hogy a fordító ismerje a nevet

static OpenFontRender g_font;
static uint8_t* g_ttf_buf = nullptr;
static size_t   g_ttf_sz  = 0;
static bool     g_ttf_ok  = false;

// ==== Tréning overlay belső állapota ====

static bool   g_training_ui_active       = false;
static String g_training_client_name     = "";
static int    g_training_block_index     = 0;
static int    g_training_block_total     = 0;
static int    g_training_remaining_min   = 0;
static String g_training_track_title     = "";
static int    g_training_last_drawn_min  = -1;

// Egyszerű TTF betöltés LittleFS-ből (binary bufferbe)
bool ui_load_ttf(const char* path) {
  if (!path || !*path) return false;

  File f = LittleFS.open(path, "r");
  if (!f) {
    Serial.printf("[UI] TTF nem nyitható: %s\n", path);
    return false;
  }

  size_t sz = f.size();
  uint8_t* buf = (uint8_t*)heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) {
    Serial.printf("[UI] Nincs elég PSRAM a TTF-hez (%u byte)\n", (unsigned)sz);
    f.close();
    return false;
  }

  size_t nread = f.read(buf, sz);
  f.close();
  if (nread != sz) {
    Serial.printf("[UI] TTF olvasási hiba (%u/%u byte)\n", (unsigned)nread, (unsigned)sz);
    heap_caps_free(buf);
    return false;
  }

  // Ha volt korábbi font, felszabadítjuk
  if (g_ttf_buf) {
    heap_caps_free(g_ttf_buf);
    g_ttf_buf = nullptr;
    g_ttf_sz  = 0;
  }

  if (g_font.loadFont(buf, sz)) {
    Serial.println("[UI] OpenFontRender.loadFont() hiba");
    heap_caps_free(buf);
    return false;
  }

  g_font.setDrawer(M5.Display);
  g_font.setSerial(Serial);

  g_ttf_buf = buf;
  g_ttf_sz  = sz;
  g_ttf_ok  = true;

  Serial.printf("[UI] TTF betöltve: %s (%u byte)\n", path, (unsigned)sz);
  return true;
}

// TTF rajzoló segédfüggvény (balra igazítva, UTF-8 támogatással)
static void ui_draw_text_ttf_left(int x, int y, int px, const String& s,
                                  uint16_t fg, uint16_t bg) {
  if (!g_ttf_ok) {
    // Fallback: DejaVu-val rajzolunk ugyanoda
    M5.Display.setFont(&fonts::DejaVu18);
    M5.Display.setTextSize(1);
    M5.Display.setTextDatum(textdatum_t::top_left);
    M5.Display.setTextColor(fg, bg);
    M5.Display.drawString(s, x, y);
    return;
  }

  g_font.setFontColor(fg, bg);
  g_font.setFontSize(px);
  g_font.setCursor(x, y + px);  // egyszerű baseline
  g_font.printf("%s", s.c_str());
}

// Ha valahol középre igazítva akarunk TTF-et rajzolni, ez maradhat
static inline void ui_ttf_set_px(int px) { g_font.setFontSize(px); }
int ui_ttf_text_width(const String& s) { return M5.Display.textWidth(s.c_str()); }
int ui_ttf_font_height() { return M5.Display.fontHeight(); }

static void ui_draw_text_centered(const String& s, int cx, int cy, int px) {
  if (g_ttf_ok) {
    ui_ttf_set_px(px);
    int tw = ui_ttf_text_width(s);
    int th = ui_ttf_font_height();
    int x  = cx - tw / 2;
    int yb = cy + th / 2;
    M5.Display.startWrite();
    g_font.setCursor(x, yb);
    g_font.printf("%s", s.c_str());
    M5.Display.endWrite();
  } else {
    M5.Display.startWrite();
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setTextDatum(textdatum_t::middle_center);
    M5.Display.setTextSize(2);
    M5.Display.drawString(s, cx, cy);
    M5.Display.setTextDatum(textdatum_t::top_left);
    M5.Display.endWrite();
  }
}

// ---- belső állapot ----
static UiState g_ui_state = UI_IDLE;

static String g_clock_str = "--:--";
static String g_date_str  = "----.--.--";

static bool   g_fs_ready  = false;

static bool   g_wifi_ok   = false;
static String g_ip_str    = "";
static int    g_rssi_dbm  = 0;

static bool   g_bt_ok     = false;
static String g_bt_name   = "";
static int    g_hp_batt   = -1;

static const uint32_t BT_OFF_DEBOUNCE_MS = 3000;
static bool     g_bt_pending_off = false;
static uint32_t g_bt_off_since   = 0;

static int    g_dev_batt       = 0;
static bool   g_dev_charging   = false;

static String g_train_status_line = "";
static int    g_train_remaining   = 0;

// Tréning alatti minimál UI állapot
static bool   g_training_ui_initialized = false;
static int    g_training_ui_last_sec    = -1;
// Alsó tréning sáv „statikus” része (bal szöveg + VOL) ki van-e már rajzolva?
static bool   g_training_bottom_bar_initialized = false;
// Középső visszaszámláló (MM:SS) részleges frissítéséhez
static bool g_train_cd_rect_ready = false;
static int  g_train_cd_x = 0, g_train_cd_y = 0, g_train_cd_w = 0, g_train_cd_h = 0;
static int  g_train_cd_cx = 0, g_train_cd_cy = 0;

// Countdown "MM:SS" cellák – másodpercenként csak a változó karakter(ek) kis területét frissítjük
static int  g_cd_cell_x[5] = {0};
static int  g_cd_cell_w[5] = {0};
static int  g_cd_cell_y    = 0;
static int  g_cd_cell_h    = 0;
static char g_cd_last[6]   = {0};  // "MM:SS"

static bool   g_mqtt_connected = false;
static bool   g_mqtt_active    = false;

// redraw időzítés
static bool     g_dirty     = true;
static uint32_t g_last_draw = 0;
static const uint32_t UI_REDRAW_MIN_INTERVAL_MS = 120;


// logo egyszer
static bool g_logo_drawn = false;

// ---- konstansok / elrendezés ----
static const char* ICON_WIFI_OFF    = "/icons/wifi.png";
static const char* ICON_WIFI_ON     = "/icons/wifi_green.png";
static const char* ICON_HP_OFF      = "/icons/headphone.png";
static const char* ICON_HP_ON       = "/icons/headphone_green.png";
static const char* ICON_MQTT_OFF    = "/icons/mqtt.png";
static const char* ICON_MQTT_ORANGE = "/icons/mqtt_orange.png";
static const char* ICON_MQTT_GREEN  = "/icons/mqtt_green.png";
static const char* ICON_BATTERY     = "/icons/battery.png";
static const char* LOGO_PATH        = "/logo.png";

// Alsó sáv 64×64-es ikonok
static const char* ICON64_HP      = "/icons/headphone_64x64.png";
static const char* ICON64_PLAY    = "/icons/play.png";
static const char* ICON64_PAUSE   = "/icons/pause.png";
static const char* ICON64_WAIT    = "/icons/sandclock.png";
static const char* ICON64_WARNING = "/icons/warning.png";
static const char* ICON64_DONE    = "/icons/done.png";

static const int LCD_W = 320;
static const int LCD_H = 240;

static const int ICON_W = 24;
static const int ICON_H = 24;

// Sötétzöld kitöltés a körhöz
static const uint16_t COLOR_DARK_GREEN = M5.Display.color565(0, 80, 0);

static const int TOPBAR_H = 32;
static const int TIME_Y   = 40;
static const int TIME_H   = 60;

// Ikon pozíciók (egyszer számoljuk ki)
static int POS_WIFI_X = 4;
static int POS_WIFI_Y = 4;
static int POS_HP_X   = POS_WIFI_X + ICON_W + 10;
static int POS_HP_Y   = 4;
static int POS_MQTT_X = POS_HP_X   + ICON_W + 10;
static int POS_MQTT_Y = 4;

// Akku megjelenítés helye (jobb oldal)
static int POS_BAT_ICON_X = LCD_W - ICON_W - 4;
static int POS_BAT_ICON_Y = 4;
static int POS_BAT_TXT_Y  = POS_BAT_ICON_Y + 8;

// ---- segédek ----
static inline void clear_icon_rect(int x, int y) {
  M5.Display.fillRect(x, y, ICON_W, ICON_H, TFT_BLACK);
}
static inline void clear_time_rect() {
  M5.Display.fillRect(0, TIME_Y - 6, LCD_W, TIME_H + 12, TFT_BLACK);
}

static void draw_png_display(const char* path, int x, int y) {
  // Biztonság kedvéért: csak akkor rajzolunk, ha a FS már kész
  if (!g_fs_ready) {
    // Ha nagyon akarsz logot:
    // Serial.printf("[UI] FS not ready, skip PNG: %s\n", path);
    return;
  }

  File f = LittleFS.open(path, "r");
  if (!f) {
    Serial.printf("[UI] PNG open fail: %s\n", path);
    return;
  }

  M5.Display.drawPng(&f, x, y);
  f.close();
}
// ---- UTF-8 → Unicode szöveg rajzolása DejaVu fonttal ----

// Egy UTF-8 karakter dekódolása, a pointert előrelépteti.
// Visszatérési érték: Unicode kódpont (0 = string vége / hiba).
static uint32_t utf8_next(const char*& p) {
  uint8_t c = (uint8_t)*p++;
  if (!c) return 0;

  // 1 bájtos (ASCII)
  if (c < 0x80) return c;

  // 2 bájtos
  if ((c & 0xE0) == 0xC0) {
    uint8_t c2 = (uint8_t)*p++;
    if ((c2 & 0xC0) != 0x80) return c; // hibás folytatás
    return ((c & 0x1F) << 6) | (c2 & 0x3F);
  }

  // 3 bájtos (é, á, ő, ű stb.)
  if ((c & 0xF0) == 0xE0) {
    uint8_t c2 = (uint8_t)*p++;
    uint8_t c3 = (uint8_t)*p++;
    if ((c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return c;
    return ((c & 0x0F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F);
  }

  // 4 bájtos karaktereket nem használunk, átugorjuk
  while ((*p & 0xC0) == 0x80) ++p;
  return '?';
}

// UTF-8 string rajzolása (top-left igazítással)
static void drawStringUtf8(const char* text, int32_t x, int32_t y) {
  if (!text) return;
  const char* p = text;
  int32_t cx = x;
  while (*p) {
    uint32_t cp = utf8_next(p);
    if (!cp) break;
    cx += (int32_t)M5.Display.drawChar((uint16_t)cp, cx, y);
  }
}

static void drawStringUtf8(const String& s, int32_t x, int32_t y) {
  drawStringUtf8(s.c_str(), x, y);
}

// --- Minimál tréning UI: visszaszámláló + hangerő eltolás ---
// Csak kis területen, csak szöveg, NINCS PNG, NINCS teljes képernyő clear.
// --- Minimál tréning UI: visszaszámláló + hangerő eltolás ---
// Csak kis területen, csak szöveg, NINCS PNG, NINCS teljes képernyő clear.
// --- Minimál tréning UI: visszaszámláló + hangerő eltolás ---
// 1) Blokk indulásakor: teljes alsó sáv kirajzolása (bal szöveg + VOL + idő kezdeti értéke)
// 2) Utána másodpercenként: CSAK a középső "mm:ss" kis téglalapot frissítjük.
// --- Minimál tréning UI: visszaszámláló + hangerő eltolás ---
// 1) Blokk indulásakor: teljes alsó sáv kirajzolása (bal szöveg + VOL)
// 2) Utána másodpercenként: CSAK a középső "mm:ss" kis téglalapot frissítjük.
// --- Minimál tréning UI: visszaszámláló + hangerő eltolás ---
// 1) Blokk indulásakor: teljes alsó sáv egyszeri kirajzolása (bal szöveg + VOL)
// 2) Utána másodpercenként: CSAK egy nagyon kicsi középső "mm:ss" téglalap frissítése

// Csak az alsó keskeny sávot rajzoljuk újra, a lehető legkevesebb SPI-forgalommal.
static void draw_training_overlay_minimal() {
  if (g_train_remaining <= 0) return;

  // Alsó sávot CSAK egyszer rajzoljuk meg (ne villogjon, ne terhelje a CPU-t 1Hz-en)
  if (g_training_bottom_bar_initialized) return;

  auto& d = M5.Display;

  // Ugyanakkora legyen, mint a normál draw_bottom_bar() területe (LOGO is itt volt)
  const int BAR_H = 72;
  const int PAD_B = 4;
  const int barH  = BAR_H + PAD_B;
  const int barY  = LCD_H - barH;

  // Teljes alsó területet töröljük, hogy a logó ne látszódjon át
  d.startWrite();
  d.fillRect(0, barY, LCD_W, barH, TFT_BLACK);
  d.endWrite();

  // Aktív kliens + tréning blokk meghatározása
  String name = "Nincs kliens";
  int block   = 1;

  int idx = state_get_active_client_idx();
  if (idx >= 0) {
    AitClient client;
    if (state_get_client((size_t)idx, client)) {
      name = client.name;
      TrainingLog log;
      if (state_load_training_log(client.id, log) && log.last_completed_block > 0) {
        block = log.last_completed_block;
      }
    }
  }

  // Fallback: ha a log nem ad blokkot, próbáljuk a státuszból (pl. "3. tréning ...")
  if (block <= 0) {
    int dot = g_train_status_line.indexOf('.');
    if (dot > 0) block = g_train_status_line.substring(0, dot).toInt();
  }
  if (block <= 0) block = 1;

  if (name.length() > 26) name = name.substring(0, 26) + "...";

  // Magyar ékezetekhez: TTF-es rajzoló (Roboto) → ui_draw_text_ttf_left
  ui_draw_text_ttf_left(10, barY + 6,  22, name, TFT_WHITE, TFT_BLACK);

  String line2 = String("Tréning: ") + String(block) + " / 20";
  ui_draw_text_ttf_left(10, barY + 40, 18, line2, TFT_WHITE, TFT_BLACK);

  g_training_bottom_bar_initialized = true;
}



// === Tréning overlay – minimális, részleges redraw ===

static String   g_training_status_line;
static int      g_training_remaining_sec = -1;

// --- Tréning közbeni középső perc-visszaszámláló + "track" cím ---
// Középső nagy óra helyén: csak percek, narancs színnel.
// A dátum helyén: a g_train_status_line (később ide kerülhet a konkrét track cím).
static void draw_training_center_and_title();

static void format_mmss(int total_sec, char* out, size_t out_sz) {
  if (total_sec < 0) total_sec = 0;
  int mm = total_sec / 60;
  int ss = total_sec % 60;
  snprintf(out, out_sz, "%02d:%02d", mm, ss);
}

static void draw_training_center_countdown_tick() {
  if (g_train_remaining <= 0) return;

  auto& d = M5.Display;

  // Ha még nincs felparaméterezve a layout / cellageometria, rajzoljuk meg teljesen
  if (!g_train_cd_rect_ready) {
    draw_training_center_and_title();
    return;
  }

  char buf[8];
  format_mmss(g_train_remaining, buf, sizeof(buf)); // "MM:SS"

  char now5[6];
  memcpy(now5, buf, 5);
  now5[5] = 0;

  d.setFont(&fonts::DejaVu40);
  d.setTextSize(1);
  d.setTextDatum(textdatum_t::middle_center);

  uint16_t orange = d.color565(255, 140, 0);
  d.setTextColor(orange, TFT_BLACK);

  // Csak a változó cellákat frissítjük (általában 1–2 darab / sec)

  // Egyetlen SPI tranzakció: minimális overhead + rövidebb össz-idő.
  d.startWrite();

  for (int i = 0; i < 5; ++i) {
    if (g_cd_last[0] != 0 && g_cd_last[i] == now5[i]) continue;

    const int x = g_cd_cell_x[i];
    const int w = g_cd_cell_w[i];

    // Karakter újrarajzolása a cella közepére.
    // A setTextColor(orange, TFT_BLACK) miatt a háttér is felülíródik,
    // így nem kell külön fillRect(), ami SPI-n drága.
    char ch[2] = { now5[i], 0 };
    d.drawString(ch, x + w / 2, g_train_cd_cy);
  }

  d.endWrite();


  strncpy(g_cd_last, now5, sizeof(g_cd_last));
  d.setTextDatum(textdatum_t::top_left);
}

void draw_training_center_and_title
()
{
  auto &d = M5.Display;

  // Alsó sáv geometriája (ugyanaz, mint draw_training_overlay_minimal)
  const int BAR_H = 72;
  const int PAD_B = 4;
  const int barH  = BAR_H + PAD_B;
  const int barY  = LCD_H - barH;

  // Középső terület: topbar alatt, az alsó sáv fölött
  const int clear_top    = TOPBAR_H + 4;
  const int clear_bottom = barY - 4;   // hagyjunk kis rést a sáv fölött
  const int clear_h      = clear_bottom - clear_top;
  if (clear_h <= 0) return;

  const int centerX = LCD_W / 2;
  const int centerY = clear_top + clear_h / 2;

  // Egyszeri teljes törlés (belépéskor)
  d.fillRect(0, clear_top, LCD_W, clear_h, TFT_BLACK);

  // --- Középre: MM:SS visszaszámláló (nagy, narancs) ---
  char buf[8];
  format_mmss(g_train_remaining, buf, sizeof(buf));

  d.setFont(&fonts::DejaVu40);
  d.setTextSize(1);
  d.setTextDatum(textdatum_t::middle_center);

  uint16_t orange = d.color565(255, 140, 0);
  d.setTextColor(orange, TFT_BLACK);

  const int cdY = centerY - 10;
  d.drawString(buf, centerX, cdY);

  // Részleges frissítéshez: foglaljuk le a max szélességet/heightot egyszer
  int maxW = d.textWidth("88:88");
  int maxH = d.fontHeight();
  const int padX = 10;
  const int padY = 8;

  g_train_cd_w  = maxW + padX * 2;
  g_train_cd_h  = maxH + padY * 2;
  g_train_cd_x  = centerX - g_train_cd_w / 2;
  g_train_cd_y  = cdY    - g_train_cd_h / 2;
  g_train_cd_cx = centerX;
  g_train_cd_cy = cdY;
  
g_train_cd_rect_ready = true;

// --- Countdown cella-geometria (5 karakter: MM:SS) ---
// (DejaVu40-al mért fix cellák; TTF itt nem szükséges)
const int digitW = d.textWidth("8");
const int colonW = d.textWidth(":");
const int h      = d.fontHeight();
const int totalW = digitW * 4 + colonW;
const int startX = centerX - totalW / 2;

int x = startX;
for (int i = 0; i < 5; ++i) {
  const int w = (i == 2) ? colonW : digitW;
  g_cd_cell_x[i] = x;
  g_cd_cell_w[i] = w;
  x += w;
}
// Kis plusz padding a "szemcsés" maradványok ellen
g_cd_cell_y = cdY - (h / 2) - 2;
g_cd_cell_h = h + 4;

g_cd_last[0] = 0;  // első ticknél mindent rajzolunk

  // --- Cím (státusz) a visszaszámláló alatt ---
  String title = g_train_status_line;
  if (title.length() == 0) title = "Tréning folyamatban";

  // .wav levágás, ha véletlen track cím lenne
  int dot = title.lastIndexOf('.');
  if (dot > 0 && dot >= (int)title.length() - 4) {
    String ext = title.substring(dot);
    ext.toLowerCase();
    if (ext == ".wav") title = title.substring(0, dot);
  }
  if (title.length() > 40) title = title.substring(0, 40) + "...";

  // Ékezetekhez TTF (Roboto) – csak egyszer rajzoljuk
  // Középre igazítva (egyszeri költség, nem 1Hz)
  if (g_ttf_ok) {
    g_font.setFontColor(TFT_WHITE, TFT_BLACK);
    g_font.setFontSize(18);

    const int y = cdY + (g_train_cd_h / 2) + 10;

    // A Roboto TTF-hez itt egyszerű, stabil középre igazítást használunk:
    // szélességet DejaVu18-cal közelítünk, és szükség esetén levágjuk.
    d.setFont(&fonts::DejaVu18);
    const int maxW = LCD_W - 16;

    String t = title;
    int tw = d.textWidth(t.c_str());
    while (tw > maxW && t.length() > 4) {
      t = t.substring(0, t.length() - 4) + "...";
      tw = d.textWidth(t.c_str());
    }

    int x = centerX - tw / 2;
    if (x < 8) x = 8;
    if (x + tw > LCD_W - 8) x = (LCD_W - 8) - tw;

    g_font.setCursor(x, y + 18);
    g_font.printf("%s", t.c_str());
  } else {
    d.setFont(&fonts::DejaVu18);
    d.setTextDatum(textdatum_t::top_center);
    d.setTextColor(TFT_WHITE, TFT_BLACK);
    int titleY = cdY + (g_train_cd_h / 2) + 10;
    d.drawString(title, centerX, titleY);
    d.setTextDatum(textdatum_t::top_left);
  }

  d.setTextDatum(textdatum_t::top_left);
}




// Alsó státusz-sáv: aktív kliensnél a logó helyett
static void draw_bottom_bar() {
  // Alsó sáv mérete
  const int BAR_H = 72;
  int y0 = LCD_H - BAR_H - 4;
  if (y0 < 0) y0 = 0;
  int h  = LCD_H - y0;

  // Megnézzük, van-e aktív kliens az eszközön
  int activeIdx = state_get_active_client_idx();

  // Ha nincs aktív kliens: logót rajzolunk az alsó sávba
  if (activeIdx < 0) {
    M5.Display.fillRect(0, y0, LCD_W, h, TFT_BLACK);

    int LOGO_W = 180;
    int LOGO_H = 60;
    int logo_x = (LCD_W - LOGO_W) / 2;
    if (logo_x < 0) logo_x = 0;
    int logo_y = y0 + (h - LOGO_H) / 2;
    if (logo_y < 0) logo_y = 0;

    draw_png_display(LOGO_PATH, logo_x, logo_y);
    return;
  }

  AitClient client;
  if (!state_get_client((size_t)activeIdx, client)) {
    // Biztonsági fallback: ha nem sikerül a kliens, akkor is logó
    M5.Display.fillRect(0, y0, LCD_W, h, TFT_BLACK);

    int LOGO_W = 180;
    int LOGO_H = 60;
    int logo_x = (LCD_W - LOGO_W) / 2;
    if (logo_x < 0) logo_x = 0;
    int logo_y = y0 + (h - LOGO_H) / 2;
    if (logo_y < 0) logo_y = 0;

    draw_png_display(LOGO_PATH, logo_x, logo_y);
    return;
  }

  // Innentől: alsó sáv törlése és új UI
  M5.Display.fillRect(0, y0, LCD_W, h, TFT_BLACK);

  // --- Bal oldali, sötétzöld kör + ikon ---
  // Kisebb sugár, hogy ne legyen csonkolva
  const int circleR  = 30;
  const int circleCx = circleR + 10;            // bal margó
  const int circleCy = y0 + h / 2;

  uint16_t darkGreen = M5.Display.color565(0, 80, 0);
  M5.Display.fillCircle(circleCx, circleCy, circleR, darkGreen);
  M5.Display.drawCircle(circleCx, circleCy, circleR, TFT_WHITE);

  // Ikon kiválasztása
  const char* iconPath = "/icons/headphone_64x64.png";

  bool hpConnected = audio_is_bt_connected() || audio_headphone_inserted();
  bool isPlaying   = audio_is_running();

  if (!hpConnected) {
    iconPath = "/icons/headphone_64x64.png";  // nincs füles
  } else if (isPlaying) {
    iconPath = "/icons/pause.png";            // lejátszás folyamatban
  } else {
    iconPath = "/icons/play.png";             // indítható blokk
  }

  // Jelenleg a PNG-k 64x64-esek; ha csinálsz 40x40 fehér ikonokat,
  // akkor elég ezt az értéket 40-re átírni.
  const int ICON_W = 40;
  const int ICON_H = 40;

  int iconX = circleCx - ICON_W / 2;
  int iconY = circleCy - ICON_H / 2;
  draw_png_display(iconPath, iconX, iconY);

  // --- Jobb oldali szövegrész (KERET NÉLKÜL) ---
  int rectX = circleCx + circleR + 12;
  int rectY = y0 + 6;
  int rectW = LCD_W - rectX - 8;
  int rectH = h - 12;
  if (rectW < 20) return; // túl kicsi, nem rajzolunk

  // NINCS fehér keret:
  // M5.Display.drawRoundRect(rectX, rectY, rectW, rectH, 10, TFT_WHITE);

  // Blokkszám: napló alapján a következő blokk (1..20)
  TrainingLog log;
  uint8_t nextBlock = 1;
  if (state_load_training_log(client.id, log)) {
    if (log.last_completed_block >= 1 && log.last_completed_block < 20) {
      nextBlock = log.last_completed_block + 1;
    } else if (log.last_completed_block >= 20) {
      nextBlock = 20; // tréning vége
    }
  }

  // Hátralévő idő: ha a protokoll nem ad mást, default 30:00
  int remaining = g_train_remaining;
  if (remaining <= 0) remaining = 30 * 60;

    // Hátralévő idő...
  int mm = remaining / 60;
  int ss = remaining % 60;

  char line2buf[64];
  // Itt az „é” UTF-8 hex kódokkal: Tr\xC3\xA9ning, és a „–” (\xE2\x80\x93)
  snprintf(line2buf, sizeof(line2buf),
           "Tr\xC3\xA9ning: %u / 20  \xE2\x80\x93  %02d:%02d",
           (unsigned)nextBlock, mm, ss);

  // --- Szöveg kirajzolása TTF-fel (magyar ékezetek!) ---
  int textX = rectX + 8;
  int textY = rectY + 6;

  // 1. sor: kliens neve (pl. "Próba Péter")
  String line1 = client.name;
  if (line1.length() > 28) {
    line1 = line1.substring(0, 28) + "...";
  }

  // 2. sor: "Tréning: N / 20 – mm:ss"
  String line2(line2buf);

  // Nincs keret, de a háttér legyen biztosan fekete
  M5.Display.setTextDatum(textdatum_t::top_left);
  M5.Display.fillRect(textX, textY,
                      rectW - 16,   // kis margó jobbra
                      rectH - 12,
                      TFT_BLACK);

  // Roboto TTF: ~20 px a névhez, ~18 px az alsó sorhoz
  ui_draw_text_ttf_left(textX,         textY,        20, line1, TFT_WHITE, TFT_BLACK);
  int lineH = 22; // kb. 20 px magas sor + kis térköz
  ui_draw_text_ttf_left(textX,         textY + lineH, 18, line2, TFT_WHITE, TFT_BLACK);
}

void ui_ensure_log_reset_for_active_client() {
    int idx = state_get_active_client_idx();
    if (idx < 0) return;
    AitClient client;
    if (!state_get_client(idx, client)) return;
    TrainingLog log;
    bool hasLog = state_load_training_log(client.id, log);
    if (!hasLog || log.last_completed_block >= 20 || log.last_completed_block < 0) {
        log.last_completed_block = 0;
        log.last_block_timestamp = 0;
        log.blocks_on_last_day   = 0;
        log.volume_offset_db_x10 = 0;
        state_save_training_log(client.id, log);
    }
}
// ---- célzott, kis területű redraw-k ----
static void refresh_wifi_icon() {
  // TRÉNING KÖZBEN NEM RAJZOLUNK!
  if (g_train_remaining > 0) {
    g_dirty = true;   // tréning vége után majd teljes redraw
    return;
  }

  clear_icon_rect(POS_WIFI_X, POS_WIFI_Y);
  draw_png_display(g_wifi_ok ? ICON_WIFI_ON : ICON_WIFI_OFF, POS_WIFI_X, POS_WIFI_Y);
}

static void refresh_hp_icon() {
  // TRÉNING KÖZBEN NEM RAJZOLUNK!
  if (g_train_remaining > 0) {
    g_dirty = true;
    return;
  }

  clear_icon_rect(POS_HP_X, POS_HP_Y);
  draw_png_display(g_bt_ok ? ICON_HP_ON : ICON_HP_OFF, POS_HP_X, POS_HP_Y);
}

static void refresh_mqtt_icon() {
  // TRÉNING KÖZBEN NEM RAJZOLUNK!
  if (g_train_remaining > 0) {
    g_dirty = true;
    return;
  }

  clear_icon_rect(POS_MQTT_X, POS_MQTT_Y);
  const char* mi = ICON_MQTT_OFF;
  if (g_mqtt_connected) {
    mi = g_mqtt_active ? ICON_MQTT_GREEN : ICON_MQTT_ORANGE;
  }
  draw_png_display(mi, POS_MQTT_X, POS_MQTT_Y);
}

static void refresh_battery() {
  // TRÉNING KÖZBEN NEM RAJZOLUNK!
  if (g_train_remaining > 0) {
    g_dirty = true;
    return;
  }

  // 1. Terület törlése (szöveg + ikon helye)
  int clear_w = 60; 
  int clear_x = POS_BAT_ICON_X - clear_w;
  M5.Display.fillRect(clear_x, POS_BAT_ICON_Y, clear_w + ICON_W, ICON_H, TFT_BLACK);

  // 2. Ikon kirajzolása (ez fix helyen van a jobb szélen)
  draw_png_display(ICON_BATTERY, POS_BAT_ICON_X, POS_BAT_ICON_Y);

  // 3. Szöveg kirajzolása
  String batt_txt = String(g_dev_batt) + (g_dev_charging ? "%+" : "%");

  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::DejaVu18);
  M5.Display.setTextSize(1);
  M5.Display.setTextDatum(middle_right); 
  M5.Display.drawString(batt_txt, POS_BAT_ICON_X - 5, POS_BAT_ICON_Y + (ICON_H / 2));
  M5.Display.setTextDatum(top_left);
}


static void refresh_timebox() {
  clear_time_rect();
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::DejaVu18);
  M5.Display.setTextSize(1);

  // --- POZICIONÁLÁS KÖZÉPRE ---
  M5.Display.setTextDatum(top_center); // Fentről, középre igazítva

  // Óra
  // (LCD_W / 2) a vízszintes közép, TIME_Y a függőleges kezdőpont
  M5.Display.drawString(g_clock_str, LCD_W / 2, TIME_Y);

  // Dátum (az óra alá)
  // TIME_Y + font magasság + kis térköz
  int date_y = TIME_Y + M5.Display.fontHeight() + 2;
  M5.Display.drawString(g_date_str, LCD_W / 2, date_y);

  // Visszaállítás
  M5.Display.setTextDatum(top_left);
}
static void draw_center_clock_big() {
  // Középső sáv törlése
  int clear_top    = TOPBAR_H + 4;
  int clear_bottom = LCD_H - 70; 
  if (clear_bottom <= clear_top) return;
  int clear_h = clear_bottom - clear_top;

  M5.Display.fillRect(0, clear_top, LCD_W, clear_h, TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);

  M5.Display.setTextDatum(middle_center);

  int centerX = LCD_W / 2;
  int centerY = clear_top + (clear_h / 2);

  // --- Nagy óra ---
  // Módosítás: DejaVu40 marad, de a méretet visszavesszük 1-re.
  M5.Display.setFont(&fonts::DejaVu40); 
  M5.Display.setTextSize(1); // <--- ITT A VÁLTOZÁS (kisebb lesz)
  
  // Módosítás: Kicsit lejjebb hozzuk (-10), hogy közelebb legyen a középvonalhoz
  M5.Display.drawString(g_clock_str, centerX, centerY - 10);

  // --- Dátum ---
  M5.Display.setFont(&fonts::DejaVu18);
  M5.Display.setTextSize(1);
  
  // Módosítás: A dátumot feljebb hozzuk (+25), így kisebb a rés
  M5.Display.drawString(g_date_str, centerX, centerY + 25);

  M5.Display.setTextDatum(top_left);
}
// Összes releváns rész újrarajzolása (nem törlünk teljes képernyőt)
static void ui_redraw_all_immediate() {
  M5.Display.fillRect(0, 0, LCD_W, LCD_H, TFT_BLACK);
  
  // Ikonok kirajzolása
  refresh_wifi_icon();
  refresh_hp_icon();
  refresh_mqtt_icon();
  refresh_battery();

  // Alsó sáv: aktív kliensnél státusz, különben logó
  draw_bottom_bar();

  // Óra megjelenítése az UI állapot alapján
  if (g_ui_state == UI_IDLE) {
    // Üresjárat: nagy középső óra
    draw_center_clock_big(); 
  } else {
    // Tréning / lejátszás közben a kicsi óra marad felül
    refresh_timebox();
  }
}



// ---- PUBLIC API ----
void ui_begin() {
  Serial.println("[UI] Inicializálás...");
  M5.Display.setColorDepth(16);
  M5.Display.setTextWrap(false);
  
  // --- FONT / ENCODING BEÁLLÍTÁS ---
  // UTF-8 kódolás kényszerítése a szöveghez
 
  // Magyar ékezetes, szép anti-aliased font (NEM TTF, beépített DejaVu)
  M5.Display.setFont(&fonts::DejaVu18);
  M5.Display.setTextSize(1);

  g_ui_state   = UI_BOOTING;
  g_dirty      = true;
  g_last_draw  = 0;
  g_fs_ready   = false;
  g_logo_drawn = false;

  // Boot felirat kicsiben
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(10, 10);
  M5.Display.print("AIT_GO indul...");
}
void ui_main_touch_poll(); // prototípus!

void ui_loop() {
  static uint32_t last_full_draw   = 0;
  static int      last_idle_sec    = -1;  // idle állapotban használt
  static int      last_train_sec   = -1;  // tréning közbeni utolsó kirajzolt másodperc
  static uint32_t last_train_draw  = 0;   // tréning közbeni utolsó rajzolás ideje (ms)

  uint32_t now = millis();
  bool training_active = (g_train_remaining > 0);

  if (!training_active) {
    // --- NINCS TRÉNING ---
    // Reseteljük a tréninghez kapcsolódó változókat.
    last_train_sec  = -1;
    last_train_draw = 0;

    int curr_sec = 0;  // itt nincs valós visszaszámláló
    bool redraw_needed = g_dirty || (curr_sec != last_idle_sec);
    if (curr_sec != last_idle_sec) {
      last_idle_sec = curr_sec;
    }

    // Korlátozott full redraw (ikonok, óra, stb.)
    if (redraw_needed && (now - last_full_draw) > UI_REDRAW_MIN_INTERVAL_MS) {
      last_full_draw = now;
      g_dirty        = false;
      ui_redraw_all_immediate();
    }
  } else {
    // --- TRÉNING FUT ---
    int remaining = g_train_remaining;
    if (remaining < 0) remaining = 0;

    // Belépéskor: statikus elemek egyszeri kirajzolása
    if (!g_training_ui_initialized) {
      g_training_ui_initialized         = true;
      g_training_bottom_bar_initialized = false;
      g_train_cd_rect_ready             = false;

      draw_training_overlay_minimal();     // alsó: név + tréning szám (statikus)
      draw_training_center_and_title();    // közép: MM:SS + cím (statikus)

      last_train_sec  = remaining;
      last_train_draw = now;
    }

    // 1 Hz: CSAK a középső MM:SS kis téglalap frissül
    if (remaining != last_train_sec && (now - last_train_draw) >= 900) {
      last_train_sec  = remaining;
      last_train_draw = now;
      draw_training_center_countdown_tick();
    }

    // Tréning közben SOHA nem hívjuk a ui_redraw_all_immediate()-et,
    // hogy a nagy TTF + teljes framebuffer frissítés ne foglalja el az SPI buszt.
  }

  // Touch kezelés mindig él
  auto event = M5.Touch.getDetail();
  if (event.wasPressed()) {
    Serial.printf("[UI] Touch x=%d y=%d\n", event.x, event.y);
    ui_on_touch(event.x, event.y);
  }
}


void ui_set_fs_ready(bool ready) {
  if (g_fs_ready != ready) {
    g_fs_ready = ready;
    g_dirty    = true;

    if (g_fs_ready) {
      // LittleFS már elérhető → TTF betöltés
      // Nálad a Roboto-Regular.ttf a gyökérben ÉS a /fonts alatt is ott van.
      if (!ui_load_ttf("/Roboto-Regular.ttf")) {
        ui_load_ttf("/fonts/Roboto-Regular.ttf");
      }

      // Ha tréning közben lett elérhető a LittleFS/TTF, kényszerítsünk egyszeri újrarajzolást,
      // különben a már kirajzolt (fallback) szövegből hiányozhatnak az ékezetek.
      if (g_train_remaining > 0) {
        g_training_ui_initialized         = false;
        g_training_bottom_bar_initialized = false;
        g_train_cd_rect_ready             = false;
      }
    }
  }
}

void ui_set_state(UiState st) {
  if (g_ui_state != st) { g_ui_state = st; g_dirty = true; }
}

void ui_update_time(const String& hhmm, const String& ymd) {
  // csak akkor dolgozunk, ha tényleg változott
  if (g_clock_str != hhmm || g_date_str != ymd) {
    g_clock_str = hhmm;
    g_date_str  = ymd;

    // TRÉNING KÖZBEN NEM RAJZOLUNK!
    if (g_train_remaining > 0) {
      g_dirty = true;   // tréning vége után majd teljes redraw
      return;
    }

    if (g_ui_state == UI_IDLE) {
      // IDLE: csak nagy, középső óra, a felső kis óra törölve
      clear_time_rect();
      draw_center_clock_big();
    } else {
      // Nem tréning közben (pl. menük, stb.): kis óra frissítése
      refresh_timebox();
    }
  }
}


void ui_update_network(bool wifi_ok, const String& ip, int rssi_dbm) {
  bool changed = (g_wifi_ok != wifi_ok) || (g_ip_str != ip) || (g_rssi_dbm != rssi_dbm);
  g_wifi_ok = wifi_ok; g_ip_str = ip; g_rssi_dbm = rssi_dbm;
  if (changed) refresh_wifi_icon();
}

void ui_update_trainer_ip(const String& ip) { (void)ip; }

void ui_update_bt(bool connected, int headphone_batt) {
  if (connected) {
    bool changed = (!g_bt_ok);
    g_bt_ok = true;
    g_bt_pending_off = false;
    g_hp_batt = headphone_batt;
    if (changed) refresh_hp_icon();
  } else {
    if (!g_bt_pending_off) { g_bt_pending_off = true; g_bt_off_since = millis(); }
    g_hp_batt = headphone_batt;
  }
}

void ui_update_bt(bool connected, const String& name, int headphone_batt) {
  if (name != g_bt_name) g_bt_name = name;
  ui_update_bt(connected, headphone_batt);
}

void ui_update_battery(int dev_percent, bool dev_charging) {
  if (g_dev_batt != dev_percent || g_dev_charging != dev_charging) {
    g_dev_batt = dev_percent; g_dev_charging = dev_charging;
    refresh_battery();
  }
}

void ui_update_training_status(const String& status_line, int remaining_sec)
{
  static bool was_training = false;

  // 1) Globális állapot frissítése
  g_train_status_line = status_line;
  g_train_remaining   = remaining_sec;

  const bool training_now = (remaining_sec > 0);

  // 2) Friss belépés tréningbe -> egyszeri teljes redraw előkészítése
  if (!was_training && training_now) {
    g_dirty                          = true;
    g_training_ui_initialized        = false;
    g_training_bottom_bar_initialized= false;
    g_training_ui_last_sec           = -1;
    g_train_cd_rect_ready          = false;
  }

  // 3) Tréningből kilépés -> állapot reset + full redraw
  if (was_training && !training_now) {
    g_train_status_line.clear();
    g_train_remaining                = 0;
    g_training_ui_initialized        = false;
    g_training_bottom_bar_initialized= false;
    g_training_ui_last_sec           = -1;
    g_train_cd_rect_ready          = false;
    g_dirty                          = true;
  }

  was_training = training_now;
}


void ui_update_training_info(const String& status_line, int remaining_sec) {
  ui_update_training_status(status_line, remaining_sec);
}

void ui_update_mqtt(bool connected, bool active) {
  bool changed = (g_mqtt_connected != connected) || (g_mqtt_active != active);
  g_mqtt_connected = connected; g_mqtt_active = active;
  if (changed) refresh_mqtt_icon();
}


// Touch poll (main loop vagy ui_loop végén):
void ui_main_touch_poll() {
    auto event = M5.Touch.getDetail();
    if (event.wasPressed()) {
        Serial.printf("[UI] Touch x=%d y=%d\n", event.x, event.y);
        ui_on_touch(event.x, event.y);
    }
}
void ui_on_touch(int x, int y) {
  Serial.printf("[UI] ui_on_touch() meghívva: x=%d y=%d\n", x, y);

  int h = M5.Display.height();
  int w = M5.Display.width();
  const int BAR_H  = 40;
  int bar_y0 = h - BAR_H;

  bool training_active = (g_train_remaining > 0);

  // --- Tréning közben: alsó sáv 3 részre osztva ---
  if (training_active && y >= bar_y0) {
    int third = w / 3;

    if (x < third) {
      // BAL harmad – ide később tehetünk Play/Pause funkciót, most csak logolunk
      Serial.println("[UI] Alsó sáv BAL – (jelenleg nincs akció)");
    } else if (x < 2 * third) {
      // KÖZÉP – Volume -1 dB
      Serial.println("[UI] Alsó sáv KÖZÉP – Volume -1 dB");
      protocol_adjust_volume_offset(-10); // -1.0 dB
    } else {
      // JOBB – Volume +1 dB
      Serial.println("[UI] Alsó sáv JOBB – Volume +1 dB");
      protocol_adjust_volume_offset(+10); // +1.0 dB
    }
    return;
  }

  // --- Nem tréning: alsó sáv érintése = Play/Pause, mint korábban ---
  if (!training_active && y > (h * 2) / 3) {
    Serial.println("[UI] Alsó státuszsáv/KÖR érintve -> Play/Pause HANDLER HÍVÁSA");
    ui_on_playpause_touched();
  }
}

// Play/Pause logika (nem tréning alatt)
void ui_on_playpause_touched() {
  Serial.println("[UI] Play/Pause handler HÍVÁSA");
  protocol_handle_play();
}

