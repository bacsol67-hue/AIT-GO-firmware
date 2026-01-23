#include <Arduino.h>
#include <M5Unified.h>
#include <LittleFS.h>
#include <FS.h>
#include "ui.h"
#include "state.h"   // <-- ÚJ: aktív kliens, log
#include "audio.h"   // <-- ÚJ: fejhallgató + lejátszás állapota
#include "prompts.h" // <-- ÚJ: rövid beep a belső hangszórón
#include <OpenFontRender.h>
#include <esp_heap_caps.h>
#include "protocol.h"  // Ezt is!

void ui_on_touch(int x, int y);
void ui_on_playpause_touched();

// A Play/Pause logika garantalja az exkluziv hasznalatot:
// Pause -> zene leall (F), utana beep (H); Resume -> beep (H), utana zene (F).
static void ui_safe_beep(uint16_t freq_hz = 2000, uint16_t duration_ms = 60, uint8_t volume = 140) {
  // Beep kizárólag a beépített hangszórón (M5.Speaker),
  // ne kapcsolgassuk a codec OUT1/OUT2-t, mert az sercegést okozhat a jack-en.
  prompts_beep(freq_hz, duration_ms, volume);
}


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
    M5.Display.setTextSize(1);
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

// READY képernyő: nagy narancs visszaszámláló (30:00 / várakozás) részleges frissítéséhez
static bool     g_ready_cd_rect_ready = false;
static int      g_ready_cd_band_y = 0;
static int      g_ready_cd_h      = 0;
static int      g_ready_cd_cx     = 0;
static int      g_ready_cd_cy     = 0;
static int      g_ready_cd_cell_x[8] = {0};
static int      g_ready_cd_cell_w[8] = {0};
static int      g_ready_cd_len       = 0;
static char     g_ready_cd_last[9]   = {0}; // "HH:MM" (tartalék méret)
static ProtoStartGate g_ready_gate_last = PROTO_GATE_OK;
static int      g_ready_next_block_last = 0;
static String   g_ready_line2_last = "";
static uint32_t g_last_ready_tick_ms = 0;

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
static const char* LOGO_PATH        = "/logo2.png";

// Alsó sáv 64×64-es ikonok
static const char* ICON64_HP      = "/icons/headphone_64x64.png";
static const char* ICON64_PLAY    = "/icons/play.png";
static const char* ICON64_PAUSE   = "/icons/pause.png";
static const char* ICON64_WAIT    = "/icons/sandclock.png";
static const char* ICON64_WARNING = "/icons/warning.png";
static const char* ICON64_DONE    = "/icons/done.png";

// Középső (play/pause/headphone/done) ikon hitbox + cache
static int  g_center_icon_x = 0;
static int  g_center_icon_y = 0;
static int  g_center_icon_w = 0;
static int  g_center_icon_h = 0;
static bool g_center_icon_hit_valid = false;
static const char* g_center_icon_last_path = nullptr;

// Hangerő +/- gombok a play/pause sorban (V3.0)
static int  g_vol_minus_x = 0;
static int  g_vol_minus_y = 0;
static int  g_vol_minus_w = 0;
static int  g_vol_minus_h = 0;
static int  g_vol_plus_x  = 0;
static int  g_vol_plus_y  = 0;
static int  g_vol_plus_w  = 0;
static int  g_vol_plus_h  = 0;
static bool g_vol_btns_hit_valid = false;

// Hangerő overlay (érintésre megjelenik, 30s után eltűnik)
static bool     g_vol_overlay_visible = false;
static uint32_t g_vol_overlay_last_touch_ms = 0;
static const uint32_t VOLUME_OVERLAY_TIMEOUT_MS = 30000;

// Slider hitbox
static int  g_vol_slider_x = 0;
static int  g_vol_slider_y = 0;
static int  g_vol_slider_w = 0;
static int  g_vol_slider_h = 0;
static bool g_vol_slider_hit_valid = false;



static const int LCD_W = 320;
static const int LCD_H = 240;

static const int ICON_W = 24;
static const int ICON_H = 24;

// Sötétzöld kitöltés a körhöz
static const uint16_t COLOR_DARK_GREEN = M5.Display.color565(0, 80, 0);

static const int TOPBAR_H = 32;
static const int CLIENT_BAR_H = 76; // 72px bar + 4px pad (B/C + training)
static const int CENTER_ICON_X_SHIFT = 8; // optikai középre igazítás (ikon PNG margó miatt)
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
  const int barH = CLIENT_BAR_H;
  const int barY = LCD_H - barH;

  // Teljes alsó területet töröljük, hogy a logó ne látszódjon át
  d.startWrite();
  d.fillRect(0, barY, LCD_W, barH, TFT_BLACK);
  d.endWrite();

  // Aktív kliens + tréning blokk meghatározása
  String name = "Nincs kliens";
  int block   = 0;

  // Először a státuszból próbáljuk (ez a jelenlegi blokk sorszáma): "3. tréning ..."
  {
    int dot = g_train_status_line.indexOf('.');
    if (dot > 0) {
      int maybe = g_train_status_line.substring(0, dot).toInt();
      if (maybe > 0) block = maybe;
    }
  }

  // Ha nincs értelmezhető státusz, akkor jöhet a log (utolsó befejezett blokk)
  int idx = state_get_active_client_idx();
  if (idx >= 0) {
    AitClient client;
    if (state_get_client((size_t)idx, client)) {
      name = client.name;
      if (block <= 0) {
        TrainingLog log;
        if (state_load_training_log(client.id, log) && log.last_completed_block > 0) {
          block = log.last_completed_block;
        }
      }
    }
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
static void ui_clear_volume_overlay_region() {
  if (!g_center_icon_hit_valid) return;

  const int ICON_X = g_center_icon_x;
  const int ICON_Y = g_center_icon_y;
  const int ICON_W = g_center_icon_w;
  const int ICON_H = g_center_icon_h;

  const int BAR_W = 120;
  const int BAR_H = 6;
  const int y = ICON_Y + ICON_H + 2;
  const int cx = ICON_X + ICON_W / 2;
  const int x = cx - BAR_W / 2;

  // Bar + number area
  M5.Display.fillRect(x - 6, y - 6, BAR_W + 90, BAR_H + 30, TFT_BLACK);

  // +/- button areas (konzisztens helyen, hogy geometriaváltásnál se maradjon ott régi rajz)
  const int BTN_SZ = 40;
  int btnY = ICON_Y + (ICON_H - BTN_SZ) / 2;
  int minusX = 14;
  int plusX  = LCD_W - BTN_SZ - 14;
  M5.Display.fillRect(minusX - 2, btnY - 2, BTN_SZ + 4, BTN_SZ + 4, TFT_BLACK);
  M5.Display.fillRect(plusX  - 2, btnY - 2, BTN_SZ + 4, BTN_SZ + 4, TFT_BLACK);
}

static void ui_draw_volume_bar(bool force) {
  // Overlay: only while training is active AND a wired headphone is inserted.
  const bool training_active = (g_train_remaining > 0);
  if (!training_active || !audio_headphone_inserted() || !g_vol_overlay_visible) {
    g_vol_btns_hit_valid = false;
    g_vol_slider_hit_valid = false;
    return;
  }

  static uint8_t last_v = 255;
  uint8_t v = protocol_get_current_volume_40();
  if (v > 40) v = 40;

  if (!force && v == last_v) return;
  last_v = v;

  if (!g_center_icon_hit_valid) return;

  auto& d = M5.Display;

  const int ICON_X = g_center_icon_x;
  const int ICON_Y = g_center_icon_y;
  const int ICON_W = g_center_icon_w;
  const int ICON_H = g_center_icon_h;

  // Layout (compact)
  const int BAR_W = 120;
  const int BAR_H = 6;
  const int cx = ICON_X + ICON_W / 2;
  const int x  = cx - BAR_W / 2;
  const int y  = ICON_Y + ICON_H + 2;

  // Slider hitbox (tap-to-set)
  g_vol_slider_x = x;
  g_vol_slider_y = y - 2;
  g_vol_slider_w = BAR_W;
  g_vol_slider_h = BAR_H + 4;
  g_vol_slider_hit_valid = true;

  // +/- buttons: smaller, diszkrét
  const int BTN_SZ = 40;
  int btnY = ICON_Y + (ICON_H - BTN_SZ) / 2;
  int minusX = 14;
  int plusX  = LCD_W - BTN_SZ - 14;

  g_vol_minus_x = minusX;
  g_vol_minus_y = btnY;
  g_vol_minus_w = BTN_SZ;
  g_vol_minus_h = BTN_SZ;
  g_vol_plus_x  = plusX;
  g_vol_plus_y  = btnY;
  g_vol_plus_w  = BTN_SZ;
  g_vol_plus_h  = BTN_SZ;
  g_vol_btns_hit_valid = true;

  // Clear overlay region first
  ui_clear_volume_overlay_region();

  // Bar outline
  d.drawRect(x, y, BAR_W, BAR_H, TFT_WHITE);

  // Fill 1..40 across the bar
  int fill = 0;
  if (v >= 1) {
    // v=1 => tiny fill; v=40 => full
    fill = (BAR_W - 2) * (int)(v - 1) / 39;
    if (fill < 1) fill = 1;
  }
  if (fill > 0) {
    d.fillRect(x + 1, y + 1, fill, BAR_H - 2, TFT_WHITE);
  }

  // Knob
  if (v >= 1) {
    int knobX = x + 1 + (BAR_W - 2) * (int)(v - 1) / 39;
    d.fillCircle(knobX, y + BAR_H / 2, 4, TFT_WHITE);
  }

  // Text: small font (fix: don't inherit DejaVu40)
  d.setFont(&fonts::DejaVu18);
  d.setTextSize(1);
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setTextDatum(textdatum_t::top_left);

  // Value
  char buf[8];
  if (v == 0) snprintf(buf, sizeof(buf), "--");
  else snprintf(buf, sizeof(buf), "%u", (unsigned)v);
  int tx = x + BAR_W + 8;
  int ty = y - 8;
  d.setCursor(tx, ty);
  d.print(buf);

  // +/- symbols
  d.setTextDatum(textdatum_t::middle_center);
  d.drawRoundRect(minusX, btnY, BTN_SZ, BTN_SZ, 8, TFT_WHITE);
  d.drawRoundRect(plusX,  btnY, BTN_SZ, BTN_SZ, 8, TFT_WHITE);
  d.drawString("-", minusX + BTN_SZ / 2, btnY + BTN_SZ / 2);
  d.drawString("+", plusX  + BTN_SZ / 2, btnY + BTN_SZ / 2);
  d.setTextDatum(textdatum_t::top_left);
}

void draw_training_center_and_title();

static void format_mmss(int total_sec, char* out, size_t out_sz) {
  if (total_sec < 0) total_sec = 0;
  int mm = total_sec / 60;
  int ss = total_sec % 60;
  snprintf(out, out_sz, "%02d:%02d", mm, ss);
}

static void format_hhmm(int total_sec, char* out, size_t out_sz) {
  if (total_sec < 0) total_sec = 0;
  // HH:MM kijelzésnél felfelé kerekítjük a perceket, hogy 1..59 sec esetén is 00:01 látszódjon.
  int total_min = (total_sec + 59) / 60;
  int hh = total_min / 60;
  int mm = total_min % 60;
  snprintf(out, out_sz, "%02d:%02d", hh, mm);
}
// READY képernyő: a nagy narancs visszaszámláló cellageometriájának (re)kalkulálása
static void ready_prepare_countdown_geometry(const char* s) {
  if (!s) { g_ready_cd_len = 0; return; }

  auto& d = M5.Display;
  d.setFont(&fonts::DejaVu40);
  d.setTextSize(1);

  int len = (int)strlen(s);
  if (len > 8) len = 8;
  g_ready_cd_len = len;

  int w[8] = {0};
  int total = 0;
  for (int i = 0; i < len; ++i) {
    char ch[2] = { s[i], 0 };
    w[i] = d.textWidth(ch);
    if (w[i] < 1) w[i] = d.textWidth("0");
    total += w[i];
  }

  int x = g_ready_cd_cx - (total / 2);
  for (int i = 0; i < len; ++i) {
    g_ready_cd_cell_x[i] = x;
    g_ready_cd_cell_w[i] = w[i];
    x += w[i];
  }
}

static void draw_ready_countdown_tick(const char* s) {
  if (!g_ready_cd_rect_ready || !s) return;

  int len = (int)strlen(s);
  if (len > 8) len = 8;

  auto& d = M5.Display;
  d.setFont(&fonts::DejaVu40);
  d.setTextSize(1);
  d.setTextDatum(textdatum_t::middle_center);

  uint16_t orange = d.color565(255, 140, 0);
  d.setTextColor(orange, TFT_BLACK);

  // Hosszváltozás / első rajz: egyszerűen újrarajzoljuk a teljes sávot.
  if (g_ready_cd_len != len || g_ready_cd_last[0] == 0) {
    d.fillRect(0, g_ready_cd_band_y, LCD_W, g_ready_cd_h, TFT_BLACK);
    d.drawString(s, g_ready_cd_cx, g_ready_cd_cy);
    d.setTextDatum(top_left);

    strncpy(g_ready_cd_last, s, sizeof(g_ready_cd_last) - 1);
    g_ready_cd_last[sizeof(g_ready_cd_last) - 1] = 0;
    g_ready_cd_len = len;
    ready_prepare_countdown_geometry(s);
    return;
  }

  // Csak a változó karakter cellákat frissítjük (villogás nélkül)
  d.startWrite();
  for (int i = 0; i < len; ++i) {
    if (g_ready_cd_last[i] == s[i]) continue;

    d.fillRect(g_ready_cd_cell_x[i], g_ready_cd_band_y, g_ready_cd_cell_w[i], g_ready_cd_h, TFT_BLACK);
    char ch[2] = { s[i], 0 };
    d.drawString(ch, g_ready_cd_cell_x[i] + (g_ready_cd_cell_w[i] / 2), g_ready_cd_cy);
  }
  d.endWrite();

  d.setTextDatum(top_left);
  strncpy(g_ready_cd_last, s, sizeof(g_ready_cd_last) - 1);
  g_ready_cd_last[sizeof(g_ready_cd_last) - 1] = 0;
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
  const int barH = CLIENT_BAR_H;
  const int barY = LCD_H - barH;

  // Középső terület: topbar alatt, az alsó sáv fölött
  const int clear_top    = TOPBAR_H + 4;
  const int clear_bottom = barY - 4;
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

  // Részleges frissítéshez: foglaljuk le a max szélességet/heightot egyszer
  int maxW = d.textWidth("88:88");
  int maxH = d.fontHeight();
  const int padX = 10;
  const int padY = 8;

  g_train_cd_w  = maxW + padX * 2;
  g_train_cd_h  = maxH + padY * 2;

  // Vertikális elrendezés: a számláló doboz teteje pontosan a clear_top-on,
  // alatta közvetlenül a 64x64 ikon, így nem lóghat bele az alsó sávba.
  const int cdY = clear_top + (g_train_cd_h / 2);
  d.drawString(buf, centerX, cdY);

  g_train_cd_x  = centerX - g_train_cd_w / 2;
  g_train_cd_y  = clear_top;
  g_train_cd_cx = centerX;
  g_train_cd_cy = cdY;

  g_train_cd_rect_ready = true;

  // --- Countdown cella-geometria (5 karakter: MM:SS) ---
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
  g_cd_cell_y = cdY - (h / 2) - 2;
  g_cd_cell_h = h + 4;

  g_cd_last[0] = 0;  // első ticknél mindent rajzolunk

  // --- Ikon (play/pause/headphone) a visszaszámláló alatt ---
  const int ICON_SZ = 64;
  int iconY = g_train_cd_y + g_train_cd_h;
  const int iconMaxY = clear_bottom - ICON_SZ;
  if (iconY > iconMaxY) iconY = iconMaxY;

  const char* iconPath = ICON64_PLAY;
  bool hpConnected = audio_headphone_inserted();
  if (!hpConnected) {
    iconPath = ICON64_HP;
  } else {
    // tréning alatt: pause esetén PLAY ikon, egyébként PAUSE.
    if (protocol_is_session_paused()) iconPath = ICON64_PLAY;
    else iconPath = ICON64_PAUSE;
  }

  // tréning képernyőn mindig újrapozicionáljuk (ready -> tréning váltáskor különben rossz helyen maradna)
  if (g_center_icon_hit_valid) {
    d.fillRect(g_center_icon_x, g_center_icon_y, g_center_icon_w, g_center_icon_h, TFT_BLACK);
  }

  int iconX = centerX - ICON_SZ / 2 + CENTER_ICON_X_SHIFT;
  draw_png_display(iconPath, iconX, iconY);

  g_center_icon_x = iconX;
  g_center_icon_y = iconY;
  g_center_icon_w = ICON_SZ;
  g_center_icon_h = ICON_SZ;
  g_center_icon_hit_valid = true;
  g_center_icon_last_path = iconPath;

  // Volume bar (under center icon)
  // Full redraw path: the area might have been cleared, so always redraw if visible.
  ui_draw_volume_bar(true);

  d.setTextDatum(textdatum_t::top_left);
}





// Alsó státusz-sáv: aktív kliensnél a logó helyett

static void draw_bottom_bar() {
  // Alsó sáv mérete
  const int BAR_H = 72;
  int y0 = LCD_H - BAR_H - 4;
  if (y0 < 0) y0 = 0;
  int h  = LCD_H - y0;

  // A régi (kliens + zöld kör + play) layoutot VÉGLEG eltávolítottuk.
  // Az alsó sáv IDLE képernyőn mindig csak logó lehet.
  M5.Display.fillRect(0, y0, LCD_W, h, TFT_BLACK);

  int LOGO_W = 180;
  int LOGO_H = 60;
  int logo_x = (LCD_W - LOGO_W) / 2;
  if (logo_x < 0) logo_x = 0;
  int logo_y = y0 + (h - LOGO_H) / 2;
  if (logo_y < 0) logo_y = 0;

  draw_png_display(LOGO_PATH, logo_x, logo_y);
}

void ui_ensure_log_reset_for_active_client() {
    int idx = state_get_active_client_idx();
    if (idx < 0) return;
    AitClient client;
    if (!state_get_client(idx, client)) return;
    TrainingLog log;
    bool hasLog = state_load_training_log(client.id, log);

  // V3.0: alap hangerő-eltolás 0.0 dB (ha még nem volt beállítva)
  bool fresh = (log.last_completed_block == 0 && log.last_block_timestamp == 0 && log.blocks_on_last_day == 0);
  if (hasLog && fresh && log.volume_offset_db_x10 == 0) {
    log.volume_offset_db_x10 = 0;
    state_save_training_log(client.id, log);
  }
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


// --- Kliens alsó sáv (B/C képernyő) ---
static void draw_client_bottom_bar(const AitClient& client, const String& line2) {
  const int barH = CLIENT_BAR_H;
  const int barY = LCD_H - barH;

  M5.Display.fillRect(0, barY, LCD_W, barH, TFT_BLACK);

  String line1 = client.name;
  if (line1.length() > 28) line1 = line1.substring(0, 28) + "...";

  // line2-t a hívó állítja össze (pl. "Blokk: 3 / 20 | Várj: 2:15")

  // stabil TTF baseline
  ui_draw_text_ttf_left(10, barY + 12, 20, line1, TFT_WHITE, TFT_BLACK);
  ui_draw_text_ttf_left(10, barY + 40, 18, line2, TFT_WHITE, TFT_BLACK);
}

static void draw_ready_screen_static(const AitClient& client, uint8_t next_block) {
  // Középső terület: topbar alatt, alsó sáv fölött
  const int barH = CLIENT_BAR_H;
  const int barY = LCD_H - barH;
  const int clear_top    = TOPBAR_H + 4;
  const int clear_bottom = barY - 4;
  const int clear_h      = clear_bottom - clear_top;
  if (clear_h <= 0) return;

  const int centerX = LCD_W / 2;

  M5.Display.fillRect(0, clear_top, LCD_W, clear_h, TFT_BLACK);

  // 30:00 narancs visszaszámláló (A/B képernyőn ne lógjon bele az alsó sávba)
  M5.Display.setFont(&fonts::DejaVu40);
  M5.Display.setTextSize(1);
  M5.Display.setTextDatum(textdatum_t::middle_center);
  uint16_t orange = M5.Display.color565(255, 140, 0);
  M5.Display.setTextColor(orange, TFT_BLACK);
  const int maxH = M5.Display.fontHeight();
  const int cd_h = maxH + 16;                 // padY=8 felül+alul
  const int cdY  = clear_top + (cd_h / 2);    // pontosan a középső terület tetejéhez igazítjuk

  M5.Display.drawString("30:00", centerX, cdY);
  M5.Display.setTextDatum(textdatum_t::top_left);

  // READY nagy narancs visszaszámláló részleges frissítés inicializálása
  g_ready_cd_rect_ready = true;
  g_ready_cd_band_y = clear_top;
  g_ready_cd_h      = cd_h;
  g_ready_cd_cx     = centerX;
  g_ready_cd_cy     = cdY;
  strncpy(g_ready_cd_last, "30:00", sizeof(g_ready_cd_last) - 1);
  g_ready_cd_last[sizeof(g_ready_cd_last) - 1] = 0;
  g_ready_cd_len = 5;
  ready_prepare_countdown_geometry(g_ready_cd_last);
  g_last_ready_tick_ms = millis();

  // Ikon a szám alatt
  const int ICON_SZ = 64;
  int iconY = clear_top + cd_h;
  const int iconMaxY = clear_bottom - ICON_SZ;
  if (iconY > iconMaxY) iconY = iconMaxY;

  int waitSec = 0;
  int nb = 0;
  ProtoStartGate gate = protocol_check_start_gate(&waitSec, &nb);

  // Várakozás esetén a visszaszámláló kerüljön a 30:00 helyére (nagy narancs számokkal).
  char cdBuf[16];
  const char* cdText = "30:00";
  if (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT) {
    format_hhmm(waitSec, cdBuf, sizeof(cdBuf));
    cdText = cdBuf;
  } else if (gate == PROTO_GATE_TIME_NOT_READY) {
    cdText = "--:--";
  }
  if (strcmp(g_ready_cd_last, cdText) != 0) {
    draw_ready_countdown_tick(cdText);
  }
  g_ready_gate_last = gate;
  g_ready_next_block_last = next_block;

  const char* iconPath = ICON64_PLAY;
  if (gate == PROTO_GATE_NO_HEADPHONE) {
    iconPath = ICON64_HP;
  } else if (gate == PROTO_GATE_WAIT_3H) {
    iconPath = ICON64_WAIT;
  } else if (gate == PROTO_GATE_DAILY_LIMIT) {
    iconPath = ICON64_WAIT;
  } else if (gate == PROTO_GATE_TIME_NOT_READY) {
    iconPath = ICON64_WARNING;
  } else {
    iconPath = ICON64_PLAY;
  }

  // töröljük a korábbi ikont (ha volt)
  if (g_center_icon_hit_valid) {
    M5.Display.fillRect(g_center_icon_x, g_center_icon_y, g_center_icon_w, g_center_icon_h, TFT_BLACK);
  }

  int iconX = centerX - ICON_SZ / 2 + CENTER_ICON_X_SHIFT;
  draw_png_display(iconPath, iconX, iconY);

  g_center_icon_x = iconX;
  g_center_icon_y = iconY;
  g_center_icon_w = ICON_SZ;
  g_center_icon_h = ICON_SZ;
  g_center_icon_hit_valid = true;
  g_center_icon_last_path = iconPath;

  // Alsó sor (kliens név + blokk / szabály információ)
  String line2 = String("Blokk: ") + String((unsigned)next_block) + " / 20";
  if (gate == PROTO_GATE_WAIT_3H) {
    line2 += " | Szünet";
  } else if (gate == PROTO_GATE_DAILY_LIMIT) {
    line2 += " | Mai limit: 2/2";
  } else if (gate == PROTO_GATE_TIME_NOT_READY) {
    line2 += " | Idő szinkron...";
  }

  draw_client_bottom_bar(client, line2);
  g_ready_line2_last = line2;
}

static void draw_done_screen_static(const AitClient& client) {
  const int barH = CLIENT_BAR_H;
  const int barY = LCD_H - barH;
  const int clear_top    = TOPBAR_H + 4;
  const int clear_bottom = barY - 4;
  const int clear_h      = clear_bottom - clear_top;
  if (clear_h <= 0) return;

  const int centerX = LCD_W / 2;

  M5.Display.fillRect(0, clear_top, LCD_W, clear_h, TFT_BLACK);

  // "KÉSZ"
  M5.Display.setFont(&fonts::DejaVu40);
  M5.Display.setTextSize(1);
  M5.Display.setTextDatum(textdatum_t::middle_center);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  const int maxH = M5.Display.fontHeight();
  const int cd_h = maxH + 16;
  const int cdY  = clear_top + (cd_h / 2);
  M5.Display.drawString("K\xC3\x89SZ", centerX, cdY);
  M5.Display.setTextDatum(textdatum_t::top_left);

  // Done ikon
  const int ICON_SZ = 64;
  int iconY = clear_top + cd_h;
  const int iconMaxY = clear_bottom - ICON_SZ;
  if (iconY > iconMaxY) iconY = iconMaxY;
  const char* iconPath = ICON64_DONE;

  if (g_center_icon_hit_valid) {
    M5.Display.fillRect(g_center_icon_x, g_center_icon_y, g_center_icon_w, g_center_icon_h, TFT_BLACK);
  }

  int iconX = centerX - ICON_SZ / 2 + CENTER_ICON_X_SHIFT;
  draw_png_display(iconPath, iconX, iconY);

  g_center_icon_x = iconX;
  g_center_icon_y = iconY;
  g_center_icon_w = ICON_SZ;
  g_center_icon_h = ICON_SZ;
  g_center_icon_hit_valid = false; // DONE képernyőn ne legyen érinthető
  g_center_icon_last_path = iconPath;

  draw_client_bottom_bar(client, String("Blokk: 20 / 20"));
}

// Összes releváns rész újrarajzolása (nem törlünk teljes képernyőt)

static void ui_redraw_all_immediate() {
  // teljes képernyő törlés csak akkor, amikor tényleg kell (g_dirty)
  M5.Display.fillRect(0, 0, LCD_W, LCD_H, TFT_BLACK);

  // READY countdown state reset (ne maradjon aktív más képernyőkön)
  g_ready_cd_rect_ready = false;
  g_ready_cd_len = 0;
  g_ready_cd_last[0] = 0;
  g_ready_gate_last = PROTO_GATE_OK;
  g_ready_next_block_last = 0;
  g_ready_line2_last = "";
  g_last_ready_tick_ms = 0;

  // Topbar ikonok
  refresh_wifi_icon();
  refresh_hp_icon();
  refresh_mqtt_icon();
  refresh_battery();

  const bool training_active = (g_train_remaining > 0);
  if (training_active) {
    // tréning alatt nem itt rajzolunk (a training ág kezeli)
    return;
  }

  int activeIdx = state_get_active_client_idx();
  if (activeIdx < 0) {
    // A képernyő: idle + logó
    g_center_icon_hit_valid = false;
    g_center_icon_last_path = nullptr;
    draw_bottom_bar();
    draw_center_clock_big();
    return;
  }

  AitClient client;
  if (!state_get_client((size_t)activeIdx, client)) {
    // fallback: idle
    g_center_icon_hit_valid = false;
    g_center_icon_last_path = nullptr;
    draw_bottom_bar();
    draw_center_clock_big();
    return;
  }

  // Log alapján: következő blokk (1..20)
  TrainingLog log;
  state_load_training_log(client.id, log);

  if (log.last_completed_block >= 20) {
    // C képernyő: KÉSZ
    draw_done_screen_static(client);
    return;
  }

  uint8_t nextBlock = (uint8_t)(log.last_completed_block + 1);
  if (nextBlock < 1) nextBlock = 1;
  if (nextBlock > 20) nextBlock = 20;

  // B képernyő: indítható
  draw_ready_screen_static(client, nextBlock);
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


void ui_loop() {
  static uint32_t last_full_draw   = 0;
  static int      last_idle_sec    = -1;  // idle állapotban használt
  static int      last_train_sec   = -1;  // tréning közbeni utolsó kirajzolt másodperc
  static uint32_t last_train_draw  = 0;   // tréning közbeni utolsó rajzolás ideje (ms)

  uint32_t now = millis();
  bool training_active = (g_train_remaining > 0);

  // --- Fejhallgató ikon debounce (jack kihúzásnál) ---
  // ui_update_bt(false) csak "pending"-re állít, hogy egy-egy átmeneti I2C/Wire hiba
  // ne villogtassa az ikont. Itt érvényesítjük a kikapcsolást rövid késleltetéssel.
  if (g_bt_pending_off) {
    static constexpr uint32_t HP_OFF_DEBOUNCE_MS = 350;
    if ((uint32_t)(now - g_bt_off_since) >= HP_OFF_DEBOUNCE_MS) {
      g_bt_pending_off = false;
      if (g_bt_ok) {
        g_bt_ok = false;
        refresh_hp_icon();
      }
    }
  }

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

    // --- Hangerő overlay auto-hide (30s) ---
    if (g_vol_overlay_visible) {
      // Ha közben kihúzzák a fejhallgatót, azonnal tüntessük el.
      if (!audio_headphone_inserted()) {
        g_vol_overlay_visible = false;
        ui_clear_volume_overlay_region();
        g_vol_btns_hit_valid = false;
        g_vol_slider_hit_valid = false;
      } else if ((uint32_t)(now - g_vol_overlay_last_touch_ms) >= VOLUME_OVERLAY_TIMEOUT_MS) {
        g_vol_overlay_visible = false;
        ui_clear_volume_overlay_region();
        g_vol_btns_hit_valid = false;
        g_vol_slider_hit_valid = false;
      }
    }

    // Tréning közben SOHA nem hívjuk a ui_redraw_all_immediate()-et,
    // hogy a nagy TTF + teljes framebuffer frissítés ne foglalja el az SPI buszt.
  }



// --- CENTER ICON POLL (READY/TRAINING) ---
// READY módban: szabályok szerint (PLAY / homokóra / figyelmeztetés / fejhallgató)
// frissítsük az ikont villogás nélkül, és a várakozási visszaszámlálót 1 Hz-en csak a szám sávjában.
if (!training_active) {
  int activeIdx = state_get_active_client_idx();
  if (activeIdx >= 0) {
    int waitSec = 0;
    int nb = 0;
    ProtoStartGate gate = protocol_check_start_gate(&waitSec, &nb);

    // 1) Középső ikon frissítése (villogás nélkül)
    if (g_center_icon_hit_valid) {
      const char* want = ICON64_PLAY;
      if (gate == PROTO_GATE_NO_HEADPHONE) {
        want = ICON64_HP;
      } else if (gate == PROTO_GATE_WAIT_3H) {
        want = ICON64_WAIT;
      } else if (gate == PROTO_GATE_DAILY_LIMIT) {
        want = ICON64_WAIT;
      } else if (gate == PROTO_GATE_TIME_NOT_READY) {
        want = ICON64_WARNING;
      } else {
        want = ICON64_PLAY;
      }

      if (g_center_icon_last_path != want) {
        M5.Display.fillRect(g_center_icon_x, g_center_icon_y, g_center_icon_w, g_center_icon_h, TFT_BLACK);
        draw_png_display(want, g_center_icon_x, g_center_icon_y);
        g_center_icon_last_path = want;
      }
    }

    // 2) READY nagy narancs visszaszámláló frissítése (1 Hz, csak a szám sávja)
    uint32_t nowms = millis();
    if (nowms - g_last_ready_tick_ms >= 900) {
      g_last_ready_tick_ms = nowms;

      char cdBuf[16];
      const char* cdText = "30:00";
      if (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT) {
        format_hhmm(waitSec, cdBuf, sizeof(cdBuf));
        cdText = cdBuf;
      } else if (gate == PROTO_GATE_TIME_NOT_READY) {
        cdText = "--:--";
      }

      if (strcmp(g_ready_cd_last, cdText) != 0) {
        draw_ready_countdown_tick(cdText);
      }
    }

    // 3) Alsó sáv frissítése, ha a gate / következő blokk változott (ritka)
    if (gate != g_ready_gate_last || nb != g_ready_next_block_last) {
      AitClient client;
      if (state_get_client((size_t)activeIdx, client)) {
        String line2 = String("Blokk: ") + String((unsigned)nb) + " / 20";
        if (gate == PROTO_GATE_WAIT_3H) {
          line2 += " | Szünet";
        } else if (gate == PROTO_GATE_DAILY_LIMIT) {
          line2 += " | Mai limit: 2/2";
        } else if (gate == PROTO_GATE_TIME_NOT_READY) {
          line2 += " | Idő szinkron...";
        }

        if (line2 != g_ready_line2_last) {
          draw_client_bottom_bar(client, line2);
          g_ready_line2_last = line2;
        }
      }
      g_ready_gate_last = gate;
      g_ready_next_block_last = nb;
    }
  }
} else {
  // tréning közben: play/pause váltásnál frissítsük az ikont
  if (g_center_icon_hit_valid) {
    const char* want = ICON64_PLAY;
    if (!audio_headphone_inserted()) want = ICON64_HP;
    else if (!protocol_is_session_paused()) want = ICON64_PAUSE;
    else want = ICON64_PLAY;

    if (g_center_icon_last_path != want) {
      M5.Display.fillRect(g_center_icon_x, g_center_icon_y, g_center_icon_w, g_center_icon_h, TFT_BLACK);
      draw_png_display(want, g_center_icon_x, g_center_icon_y);
      g_center_icon_last_path = want;
    }
  }
}
  // Touch kezel s: gyors poll a main loopban (ui_main_touch_poll), hogy a r vid tapok se vesszenek el.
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

    // A/B/C képernyő: nagy óra csak akkor, ha NINCS aktív kliens
    int activeIdx = state_get_active_client_idx();
    if (activeIdx < 0 && g_ui_state == UI_IDLE) {
      clear_time_rect();
      draw_center_clock_big();
    } else if (activeIdx >= 0) {
      // Aktív kliensnél NEM csinálunk teljes redraw-t másodpercenként.
      // A READY visszaszámlálót (30:00 / várakozás / holnap) a ui_loop() 1 Hz-en,
      // csak a szám sávjában frissíti (villogás nélkül).
      // (Ha a kliensváltás / tréning állapot változik, úgyis g_dirty lesz.)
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

    // Hangerő overlay belépéskor rejtett
    g_vol_overlay_visible = false;
    g_vol_btns_hit_valid = false;
    g_vol_slider_hit_valid = false;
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

    g_vol_overlay_visible = false;
    g_vol_btns_hit_valid = false;
    g_vol_slider_hit_valid = false;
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
bool ui_main_touch_poll() {
    auto event = M5.Touch.getDetail();
    if (event.wasPressed()) {
        Serial.printf("[UI] Touch x=%d y=%d\n", event.x, event.y);
        ui_on_touch(event.x, event.y);
        return true;
    }
    return false;
}

void ui_on_touch(int x, int y) {
  Serial.printf("[UI] ui_on_touch() x=%d y=%d\n", x, y);

  const bool training_active = (g_train_remaining > 0);

  // Hangerő overlay: tréning közben, vezetékes fejhallgatóval bármely érintésre jelenjen meg,
  // és az utolsó érintéstől számított 30s múlva eltűnik (ui_loop kezeli).
  if (training_active && audio_headphone_inserted()) {
    g_vol_overlay_last_touch_ms = millis();
    if (!g_vol_overlay_visible) {
      g_vol_overlay_visible = true;
      ui_draw_volume_bar(true);
    }
  }

  // Hangerő állítás csak akkor, ha az overlay látható
  if (training_active && g_vol_overlay_visible) {
    const int PAD = 10;
    // '-' / '+'
    if (g_vol_btns_hit_valid) {
      if (x >= (g_vol_minus_x - PAD) && x < (g_vol_minus_x + g_vol_minus_w + PAD) &&
          y >= (g_vol_minus_y - PAD) && y < (g_vol_minus_y + g_vol_minus_h + PAD)) {
        Serial.println("[UI] Hangerő -1");
        protocol_adjust_master_volume_40(-1);
        ui_draw_volume_bar(true);
        return;
      }
      if (x >= (g_vol_plus_x - PAD) && x < (g_vol_plus_x + g_vol_plus_w + PAD) &&
          y >= (g_vol_plus_y - PAD) && y < (g_vol_plus_y + g_vol_plus_h + PAD)) {
        Serial.println("[UI] Hangerő +1");
        protocol_adjust_master_volume_40(+1);
        ui_draw_volume_bar(true);
        return;
      }
    }

    // Slider tap-to-set
    if (g_vol_slider_hit_valid) {
      if (x >= g_vol_slider_x && x < (g_vol_slider_x + g_vol_slider_w) &&
          y >= g_vol_slider_y && y < (g_vol_slider_y + g_vol_slider_h)) {
        int rel = x - g_vol_slider_x;
        if (rel < 0) rel = 0;
        if (rel > (g_vol_slider_w - 1)) rel = g_vol_slider_w - 1;
        // 0..(w-1) -> 1..40
        int step = 1 + (rel * 39 + ((g_vol_slider_w - 1) / 2)) / (g_vol_slider_w - 1);
        if (step < 1) step = 1;
        if (step > 40) step = 40;
        Serial.printf("[UI] Hangerő slider -> %d\n", step);
        protocol_set_master_volume_40((uint8_t)step);
        ui_draw_volume_bar(true);
        return;
      }
    }
  }

  // 1) Középső ikon hitbox (B és tréning képernyőn)
  if (g_center_icon_hit_valid) {
    const int HIT_PAD = 18;
    if (x >= (g_center_icon_x - HIT_PAD) && x < (g_center_icon_x + g_center_icon_w + HIT_PAD) &&
        y >= (g_center_icon_y - HIT_PAD) && y < (g_center_icon_y + g_center_icon_h + HIT_PAD)) {
      // csak vezetékes fejhallgatóval engedjük
      if (!audio_headphone_inserted()) {
        Serial.println("[UI] Nincs vezetékes fejhallgató -> nem indítunk zenét.");
        // ikon frissítés (headphone)
        g_center_icon_last_path = nullptr;
        g_dirty = true;
        return;
      }

      // Toggle logika:
      // - tréning képernyőn: pause/resume (protocol_handle_pause() kezeli a két állapotot)
      // - ready képernyőn: play (következő blokk indítása)
      if (training_active) {
        Serial.println("[UI] Ikon -> TOGGLE (PAUSE/RESUME)");
        // Ne csipogjunk a zene alatt: ha épp fut, először pause, utána beep.
        // Ha paused állapotból ...
        const bool was_paused = protocol_is_session_paused();
        if (was_paused) {
          ui_safe_beep(2000, 60, 140);
          protocol_handle_pause(); // RESUME
        } else {
          protocol_handle_pause(); // PAUSE
          ui_safe_beep(2000, 60, 140);
        }
      } else {
        Serial.println("[UI] Ikon -> PLAY");

        // A) Szabályok: napi limit + 3 óra szünet. Ha tiltás van, ne indítsunk.
        int waitSec = 0;
        int nb = 0;
        ProtoStartGate gate = protocol_check_start_gate(&waitSec, &nb);
        if (gate != PROTO_GATE_OK) {
          // diszkrét "nem" csippanás
          ui_safe_beep(800, 50, 120);
          g_dirty = true;
          return;
        }

        // (H) beep (csak belső hangszóró)
        ui_safe_beep(2000, 60, 140);

        // (F) zene (audio.cpp automatikusan a jack kimenetre routol)
        protocol_handle_play();
      }

      // ikon biztos frissítése
      g_center_icon_last_path = nullptr;
      return;
    }
  }

  // 2) Tréning közben: az alsó sáv NEM érinthető (V3.0: gombok a középső sorban)
  int h = M5.Display.height();
  const int BAR_H  = 40;
  int bar_y0 = h - BAR_H;
  if (training_active && y >= bar_y0) {
    return;
  }

}

// Play/Pause logika (ikon / alsó BAL)
void ui_on_playpause_touched() {
  // Marad kompatibilitásból, de már nem használjuk a régi 'alsó harmad' logikát.
  if (!audio_headphone_inserted()) return;
  // Tréning közben: a protocol_handle_pause() toggol (PAUSE/RESUME).
  // Ha nincs aktív tréning, akkor PLAY.
  if (protocol_is_session_paused() || audio_is_playing()) {
    protocol_handle_pause();
  } else {
    protocol_handle_play();
  }
}



