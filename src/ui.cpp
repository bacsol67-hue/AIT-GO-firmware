#include <Arduino.h>
#include <M5Unified.h>
#include <LittleFS.h>
#include <FS.h>
#include "ui.h"
#include "logo2_rgb565.h"
#include "state.h"   // <-- ÚJ: aktív kliens, log
#include "audio.h"   // <-- ÚJ: fejhallgató + lejátszás állapota
#include "prompts.h" // <-- ÚJ: rövid beep a belső hangszórón
#include <OpenFontRender.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include "protocol.h"
#include "i2c_bus.h"  // Ezt is!
#include "ui_gauge.h"
#include "runtime_state.h"

void ui_on_touch(int x, int y);
void ui_on_playpause_touched();


// Boot screen state
static uint32_t g_boot_start_ms = 0;
static bool g_boot_drawn = false;
static bool g_boot_done = false;
static bool g_boot_text_dirty = true;
static String g_fw_version;

// Forward declaration (used before definition)
static void ui_draw_boot_screen(bool force);

// Forward declarations (ui.cpp több helyen használja ezeket a definíció előtt)
enum class BottomBlockMode : uint8_t {
  RUN,
  WAIT,
  DONE,
  INLINE_WARN, // pl. "Csatlakoztasd a fejhallgatót." + név egy sorban
};

static void draw_client_bottom_bar(const AitClient& client, const String& line2, int block_n, BottomBlockMode mode);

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
  // If no explicit path requested, try standard locations.
  if (!path || !path[0]) {
    static const char* kCandidates[] = {
      "/fonts/Roboto-Regular.ttf",
      "/Roboto-Regular.ttf",
      "/fonts/DejaVuSans.ttf",
      "/DejaVuSans.ttf",
    };
    for (auto* c : kCandidates) {
      if (LittleFS.exists(c)) { path = c; break; }
    }
    if (!path || !path[0]) path = "/Roboto-Regular.ttf";
  }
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
// Helper: try default Roboto locations
static bool ui_load_ttf_auto() {
  if (ui_load_ttf("/fonts/Roboto-Regular.ttf")) return true;
  if (ui_load_ttf("/Roboto-Regular.ttf")) return true;
  return false;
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
int ui_ttf_text_width(const String& s) {
  if (s.length() == 0) return 0;
  // OpenFontRender in this project provides getTextWidth() (not getStringWidth()).
  // getTextWidth() is UTF-8 aware in the used renderer, which we need for HU accents.
  if (g_ttf_ok) return (int)g_font.getTextWidth(s.c_str());
  return (int)M5.Display.textWidth(s.c_str());
}
int ui_ttf_font_height() { return M5.Display.fontHeight(); }


// Truncate a UTF-8 string at a byte boundary (avoid cutting multibyte chars).
static String ui_utf8_safe_prefix(const String& s, int byteLen) {
  if (byteLen <= 0) return String();
  int n = min(byteLen, (int)s.length());
  while (n > 0) {
    uint8_t c = (uint8_t)s[n - 1];
    // UTF-8 continuation bytes are 0b10xxxxxx
    if ((c & 0xC0) != 0x80) break;
    n--;
  }
  return s.substring(0, n);
}

// Return s truncated with "..." so that it fits into maxW pixels at font size px.
static String ui_ttf_ellipsis_px(const String& s, int px, int maxW) {
  if (maxW <= 0) return String();
  if (!g_ttf_ok) return s;  // fallback: caller may clip elsewhere

  ui_ttf_set_px(px);

  const String ell = "...";
  const int wEll = ui_ttf_text_width(ell);
  if (ui_ttf_text_width(s) <= maxW) return s;
  if (wEll >= maxW) return String();  // not enough space even for ellipsis

  // Binary search the largest prefix that fits.
  int lo = 0;
  int hi = (int)s.length();  // bytes
  int best = 0;

  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    String pref = ui_utf8_safe_prefix(s, mid);
    int w = ui_ttf_text_width(pref + ell);
    if (w <= maxW) { best = pref.length(); lo = mid + 1; }
    else { hi = mid - 1; }
  }

  String pref = ui_utf8_safe_prefix(s, best);
  return pref + ell;
}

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

// READY képernyő: a protokoll indíthatósági "gate" értéke alapján beállítja a gauge állapotát.
// Megjegyzés: PROTO_GATE_OK esetén play ikont szeretnénk ("Start"), ezért UiGaugeState::PAUSED-ot használunk
// (PAUSED -> play ikon), míg PROTO_GATE_NO_HEADPHONE esetén UiGaugeState::READY-t (READY -> fejhallgató ikon).
// ---- belső állapot ----
static UiState g_ui_state = UI_IDLE;

// Defer UI state changes coming from other tasks (e.g. web server callbacks)
static volatile bool   g_ui_state_pending = false;
static volatile UiState g_ui_state_req    = UI_IDLE;

static String g_clock_str = "--:--";
static String g_date_str  = "----.--.--";

static bool   g_fs_ready  = false;

static bool   g_wifi_ok      = false;
static bool   g_wifi_visible = false;  // true, ha a cél SSID látható scan-ben (akkor is, ha még nincs kapcsolat)
static bool   g_hp_ok        = false;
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

// Ha a topbar ikonok első rajzolása LittleFS előtt fut, a PNG betöltés elbukhat.
// Change-detect mellett ezután „sosem” rajzolnánk újra. Ezzel a flaggel tudunk
// egyszeri kényszerített újrarajzolást kérni (pl. LittleFS ready vagy full redraw).
static bool g_force_status_redraw = false;

// redraw időzítés
static bool     g_dirty     = true;
static bool     g_need_full_clear = true;
static bool     g_need_topbar_clear = true;
static uint32_t g_no_full_clear_until_ms = 0;  // boot->main stabilizáló ablak (villanás elkerülése)  // clear top bar region once (boot residue)
  // csak képernyőváltáskor töröljünk teljeset (villanás nélkül)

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
static const char* LOGO_BAR_PATH    = "/logo_bar.png";

static const char* LOGO_TOP_PATH = "/logo_bar.png";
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
// Volume overlay state (runtime only)
static bool     g_vol_overlay_visible = false;
static uint32_t g_vol_overlay_last_change_ms = 0;
static uint32_t g_vol_overlay_last_touch_ms = 0;
static const uint32_t VOLUME_OVERLAY_TIMEOUT_MS = 10000;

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

// Top status bar height (must fit the centered logo)
static const int TOPBAR_H = 36;
static const int CLIENT_BAR_H = 76; // 72px bar + 4px pad (B/C + training)
static const int CENTER_ICON_X_SHIFT = 8;
// Gauge UI-hoz használt fix idők (a protocol.cpp-ben is ezek vannak).
static const int UI_GAUGE_SESSION_BLOCKLEN_SEC = 30 * 60;     // 30 perc
static const int UI_GAUGE_MIN_BREAK_SEC        = 3 * 60 * 60; // 3 óra

// DAILY_LIMIT esetén a "teljes várakozási idő" nem fix, ezért belépéskor cache-eljük.
static int g_daily_limit_total_sec = 0;
// COOLDOWN (3h szünet) esetén a total_s legyen stabil (különben a gauge full redraw-t csinálhat és villoghat).
static int g_cooldown_total_sec = 0;

static void ready_gate_to_gauge(ProtoStartGate gate,
                                int waitSec,
                                UiGaugeState& gs,
                                uint32_t& rem,
                                uint32_t& tot,
                                const char*& overrideTimeText) {
  overrideTimeText = nullptr;

  // Ha nem napi limit képernyőn vagyunk, a napi-limit total cache-t nullázzuk.
  if (gate != PROTO_GATE_DAILY_LIMIT) g_daily_limit_total_sec = 0;

  // Ha nem COOLDOWN állapotban vagyunk, reseteljük a COOLDOWN total cache-t.
  if (gate != PROTO_GATE_WAIT_3H) {
    g_cooldown_total_sec = 0;
  }

  switch (gate) {
    case PROTO_GATE_OK:
      gs = UiGaugeState::PAUSED; // play ikon: indítás
      rem = UI_GAUGE_SESSION_BLOCKLEN_SEC;
      tot = UI_GAUGE_SESSION_BLOCKLEN_SEC;
      break;

    case PROTO_GATE_NO_HEADPHONE:
      gs = UiGaugeState::READY; // fejhallgató ikon: csatlakoztatás szükséges
      rem = UI_GAUGE_SESSION_BLOCKLEN_SEC;
      tot = UI_GAUGE_SESSION_BLOCKLEN_SEC;
      break;

    case PROTO_GATE_WAIT_3H:
      gs = UiGaugeState::COOLDOWN; // narancs: várakozás (3h szünet)
      rem = (waitSec > 0) ? (uint32_t)waitSec : 0;

      // COOLDOWN-ban a "total" mindig a teljes kötelező minimum szünet (3 óra),
      // így akkor is arányos marad az ív, ha az eszköz később kapcsol be.
      // (A villogást a total stabilitása miatt így is elkerüljük.)
      tot = (uint32_t)UI_GAUGE_MIN_BREAK_SEC;
      if (tot < 1) tot = 1;
      if (rem > tot) rem = tot;
      break;

    case PROTO_GATE_DAILY_LIMIT:
      // Napi limit elérve: várakozás holnapig (időt a protocol adja vissza waitSec-ben).
      gs = UiGaugeState::COOLDOWN;
      rem = (waitSec > 0) ? (uint32_t)waitSec : 0u;
      // Total legyen stabil: első belépéskor rögzítjük, utána nem csökkentjük.
      if (g_daily_limit_total_sec == 0 || rem > g_daily_limit_total_sec) {
        g_daily_limit_total_sec = rem;
      }
      tot = g_daily_limit_total_sec;
      overrideTimeText = nullptr;
      break;

    case PROTO_GATE_DONE:
      // Teljes protokoll vége (20/20).
      gs = UiGaugeState::DONE;
      rem = 0;
      tot = 0;
      overrideTimeText = "VÉGE";
      break;
    case PROTO_GATE_TIME_NOT_READY:
      gs = UiGaugeState::COOLDOWN;
      rem = 0;
      tot = 1;
      overrideTimeText = "--:--";
      break;

    case PROTO_GATE_NO_CLIENT:
    default:
      gs = UiGaugeState::READY;
      rem = 0;
      tot = 1;
      overrideTimeText = "";
      break;
  }
}

 // optikai középre igazítás (ikon PNG margó miatt)
static const int TIME_Y   = 40;
static const int TIME_H   = 60;

// Ikon pozíciók (egyszer számoljuk ki)
// Bal oldal sorrend: HEADPHONE, WIFI, MQTT
static int POS_HP_X   = 4;
static int POS_HP_Y   = (TOPBAR_H - ICON_H) / 2;
static int POS_WIFI_X = POS_HP_X + ICON_W + 6;
static int POS_WIFI_Y = (TOPBAR_H - ICON_H) / 2;
static int POS_MQTT_X = POS_WIFI_X + ICON_W + 6;
static int POS_MQTT_Y = (TOPBAR_H - ICON_H) / 2;

// Akku megjelenítés helye (jobb oldal)
static int POS_BAT_ICON_X = LCD_W - ICON_W - 4;
static int POS_BAT_ICON_Y = (TOPBAR_H - ICON_H) / 2;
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
static void draw_training_overlay_minimal(bool force) {
  if (g_train_remaining <= 0) return;

  // Alsó sáv: normál esetben csak egyszer rajzoljuk meg, de force=true esetén újrarajzoljuk.
  if (!force && g_training_bottom_bar_initialized) return;

  // Aktív kliens + tréning blokk meghatározása
  AitClient client;
  bool hasClient = false;
  int block = 0;

  // Először a státuszból próbáljuk (ez a jelenlegi blokk sorszáma): "3. tréning ..."
  {
    int dot = g_train_status_line.indexOf('.');
    if (dot > 0) {
      int maybe = g_train_status_line.substring(0, dot).toInt();
      if (maybe > 0) block = maybe;
    }
  }

  int idx = state_get_active_client_idx();
  if (idx >= 0) {
    if (state_get_client((size_t)idx, client)) {
      hasClient = true;
      if (block <= 0) {
        TrainingLog log;
        if (state_load_training_log(client.id, log) && log.last_completed_block > 0) {
          block = log.last_completed_block;
        }
      }
    }
  }
  if (block <= 0) block = 1;
  if (block > 20) block = 20;

  // Felül: "X/20"

  // Alul: logó + kliensnév (középen). Tréning közben nem írunk plusz üzenetet.
  if (hasClient) {
    // Fejhallgató kihúzva tréning közben: kötelező figyelmeztetés a felső sorban.
    String warn = audio_headphone_cached() ? "" : String("Csatlakoztasd a fejhallgatót");
    draw_client_bottom_bar(client, warn, block, BottomBlockMode::RUN);
  }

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
    // Csak a csúszka környékét töröljük, ne takarjuk ki az alsó üzenetet / kliens sort.
  int yy = y - 6;
  int hh = BAR_H + 18;
  // Biztonsági clamp: a törlés maradjon a gauge zónán belül (ne menjen az alsó sáv fölé).
  const int MAX_Y = LCD_H - 76; // alsó kliens sáv teteje
  if (yy + hh > MAX_Y) hh = MAX_Y - yy;
  if (hh > 0) M5.Display.fillRect(x - 6, yy, BAR_W + 12, hh, TFT_BLACK);
// +/- button areas (konzisztens helyen, hogy geometriaváltásnál se maradjon ott régi rajz)
  const int BTN_SZ = 40;
  int btnY = ICON_Y + (ICON_H - BTN_SZ) / 2;
  int minusX = 14;
  int plusX  = LCD_W - BTN_SZ - 14;
  M5.Display.fillRect(minusX - 2, btnY - 2, BTN_SZ + 4, BTN_SZ + 4, TFT_BLACK);
  M5.Display.fillRect(plusX  - 2, btnY - 2, BTN_SZ + 4, BTN_SZ + 4, TFT_BLACK);
}

static void ui_draw_volume_bar(bool force) {
  // Overlay: csak tréning közben, vezetékes fejhallgatóval.
  const bool training_active = (g_train_remaining > 0);
  if (!training_active || !audio_headphone_cached() || !g_vol_overlay_visible) {
    g_vol_btns_hit_valid = false;
    g_vol_slider_hit_valid = false;
    return;
  }

  static uint8_t last_v = 255;
  uint8_t v = protocol_get_current_volume_40();
  if (v > 40) v = 40;

  if (!force && v == last_v) return;
  last_v = v;

  auto& d = M5.Display;
  const uint16_t blue = d.color565(0, 160, 255);

  // --- "Egységes kép": a gauge ideiglenesen átvált hangerő kijelzésre (kék) ---
  // A középső ikon továbbra is a PLAY/PAUSE állapotot mutatja, csak a szám+ív vált át.
  UiGaugeState iconState = protocol_is_session_paused() ? UiGaugeState::PAUSED : UiGaugeState::RUNNING;
  // Fix hossz (2 karakter), hogy +/- nyomogatáskor ne legyen teljes gauge redraw.
  char vtxt[6];
  if (v == 0) snprintf(vtxt, sizeof(vtxt), "--");
  else snprintf(vtxt, sizeof(vtxt), "%02u", (unsigned)v);

  UiGaugeLayout lay;
  ui_gauge_render(d, iconState, (uint32_t)v, 40u, &lay, vtxt, blue);

  // Touch hitbox frissítése (pause/play)
  g_center_icon_x = lay.icon_x;
  g_center_icon_y = lay.icon_y;
  g_center_icon_w = lay.icon_w;
  g_center_icon_h = lay.icon_h;
  g_center_icon_hit_valid = true;
  g_center_icon_last_path = nullptr;

  // --- +/- (kék) ---
  // A vízszintes csúszka már nem kell -> csak +/- gombok.
  g_vol_slider_hit_valid = false;

  const int BTN_SZ = 40;
  int btnY = lay.icon_y + (lay.icon_h - BTN_SZ) / 2;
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

  // Kis célzott törlés (csak a gombok alá)
  d.fillRect(minusX - 2, btnY - 2, BTN_SZ + 4, BTN_SZ + 4, TFT_BLACK);
  d.fillRect(plusX  - 2, btnY - 2, BTN_SZ + 4, BTN_SZ + 4, TFT_BLACK);

  // +/- gombok
  d.setFont(&fonts::DejaVu18);
  d.setTextSize(1);
  d.setTextColor(blue, TFT_BLACK);
  d.setTextDatum(textdatum_t::middle_center);
  d.drawRoundRect(minusX, btnY, BTN_SZ, BTN_SZ, 8, blue);
  d.drawRoundRect(plusX,  btnY, BTN_SZ, BTN_SZ, 8, blue);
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
  // A /data/icons alatt a play/pause/headphone ikonok valójában 40x40 px-ek.
  // 64-es feltételezés esetén elcsúszik a középre igazítás.
  // A center ikon PNG-k 64x64-esek. Ha itt kisebb mérettel számolunk,
  // az előző ikon sarkaiból „maradék” maradhat (ghosting).
  const int ICON_SZ = 64;
  // kis légrés a számláló és az ikon között
  // (ha túl közel van az ívhez, az ikon „doboz” betakarhatja az ívet)
  int iconY = g_train_cd_y + g_train_cd_h + 14;
  const int iconMaxY = clear_bottom - ICON_SZ;
  if (iconY > iconMaxY) iconY = iconMaxY;

  const char* iconPath = ICON64_PLAY;
  bool hpConnected = audio_headphone_cached();  // cache: Wire1 csak audioTask-ból
  if (!hpConnected) {
    iconPath = ICON64_HP;
  } else {
    // tréning alatt: pause esetén PLAY ikon, egyébként PAUSE.
    if (protocol_is_session_paused()) iconPath = ICON64_PLAY;
    else iconPath = ICON64_PAUSE;
  }

  // tréning képernyőn mindig újrapozicionáljuk (ready -> tréning váltáskor különben rossz helyen maradna)
  if (g_center_icon_hit_valid) {
    // A korábbi ikon teljes téglalapját töröljük (különben a sarkokban „szemetelhet” play/pause váltáskor).
    // A pozícionálást lejjebb visszük, így ez a törlés már nem ér az ívbe.
    const int pad = 2;
    d.fillRect(g_center_icon_x - pad, g_center_icon_y - pad,
               g_center_icon_w + pad * 2, g_center_icon_h + pad * 2,
               TFT_BLACK);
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
  // WiFi ikon: csak változáskor rajzoljuk újra, különben villoghat.
  static bool inited = false;
  static bool last_ok = false;
  static bool last_vis = false;

  WifiStatus ws;
  rt_get_wifi(&ws);

  const bool vis = ws.trainer_visible || ws.client_visible || ws.connected;
  const bool ok  = ws.connected;

  if (!g_force_status_redraw) {
    if (inited && ok == last_ok && vis == last_vis) return;
  }
  inited = true;
  last_ok  = ok;
  last_vis = vis;

  clear_icon_rect(POS_WIFI_X, POS_WIFI_Y);

  // Ha a cél SSID nem látható, ne jelenítsünk meg WiFi ikont.
  if (!vis) return;

  draw_png_display(ok ? ICON_WIFI_ON : ICON_WIFI_OFF, POS_WIFI_X, POS_WIFI_Y);
}

static void refresh_hp_icon() {
  // fejhallgató ikon (jack detect) – debouncolva, hogy ne villogjon bizonytalan kontaktus / I2C glitch esetén.
  static bool inited = false;
  static bool last_raw = false;
  static uint32_t raw_changed_ms = 0;

  RuntimeAudioState as;
  rt_get_audio(&as);
  const bool raw = as.headphone_inserted;

  const uint32_t now = millis();

  if (!inited) {
    last_raw = raw;
    raw_changed_ms = now;
  } else if (raw != last_raw) {
    last_raw = raw;
    raw_changed_ms = now;
  }

  // csak akkor tekintjük stabilnak, ha ennyi ideje nem változott
  static constexpr uint32_t HP_DEBOUNCE_MS = 250;
  const bool ok = (uint32_t)(now - raw_changed_ms) >= HP_DEBOUNCE_MS ? last_raw : g_hp_ok;

  // Ha stabil állapotváltás történt (kihúzás / visszadugás),
  // akkor a gauge középső ikonja és az alsó üzenetek is változhatnak.
  // Ilyenkor dobnunk kell a gauge cache-t és kényszeríteni egy egyszeri
  // teljes tréning UI újrarajzolást, különben régi pixelek maradhatnak.
  if (inited && ok != g_hp_ok) {
    ui_gauge_invalidate();
    g_training_ui_initialized         = false;
    g_training_bottom_bar_initialized = false;
    g_train_cd_rect_ready             = false;
    g_need_full_clear                 = true;  // képernyő tartalom változhat -> törölhető
  }

  // Csak akkor frissítünk, ha még nem rajzoltuk ki egyszer sem,
  // vagy változott a stabil állapot. Kényszerített topbar redraw esetén
  // (pl. LittleFS után) engedjük az újrarajzolást akkor is, ha ugyanaz.
  if (!g_force_status_redraw) {
    if (inited && ok == g_hp_ok) return;
  }

  inited = true;
  g_hp_ok = ok;

  clear_icon_rect(POS_HP_X, POS_HP_Y);
  draw_png_display(ok ? ICON_HP_ON : ICON_HP_OFF, POS_HP_X, POS_HP_Y);
}

static void refresh_mqtt_icon() {
  // Tréning közben is látszódjon az MQTT ikon, csak ne villogjon:
  // kizárólag változáskor frissítünk (change-detect), különben nem nyúlunk hozzá.
  static bool inited = false;
  static bool last_connected = false;
  static bool last_active = false;
  static bool last_enabled = false;

  WifiStatus ws;
  rt_get_wifi(&ws);
  const bool vis_wifi = ws.trainer_visible || ws.client_visible || ws.connected;
  const bool ok_wifi  = ws.connected;

  RuntimeMqttState ms;
  rt_get_mqtt(&ms);

  const bool enabled   = ms.enabled;
  const bool connected = ms.connected;
  const bool active    = ms.allow_cmds;

  if (!g_force_status_redraw) {
    if (inited && last_connected == connected && last_active == active && last_enabled == enabled) return;
  }
  inited = true;
  last_connected = connected;
  last_active = active;
  last_enabled = enabled;

  clear_icon_rect(POS_MQTT_X, POS_MQTT_Y);

  // WiFi kapcsolat nélkül MQTT ikont sem rajzolunk.
  if (!vis_wifi || !ok_wifi || !enabled) return;

  const char* mi = ICON_MQTT_OFF;
  if (connected) {
    mi = active ? ICON_MQTT_GREEN : ICON_MQTT_ORANGE;
  }
  draw_png_display(mi, POS_MQTT_X, POS_MQTT_Y);
}

static void refresh_logo_top() {
  // Top státuszsor: NEM rajzolunk logót (a logó lekerült az alsó sáv üzenet sorába).
  // Itt csak töröljük a középső területet, hogy soha ne maradjon ott "régi" logó.
  const int w = 120;
  const int x = (LCD_W - w) / 2;
  M5.Display.fillRect(x - 2, 0, w + 4, TOPBAR_H, TFT_BLACK);
}




static void refresh_battery() {
  // Kérés: csak ikon, NINCS %, és legyen kb. dupla széles.
  // Tréning közben is látszódjon.
  // A 24px magas ikon aránya "túl vékony" volt a TOPBAR_H=36 sávban.
  // Emeljük a magasságot, de maradjunk a felső sávon belül.
  const int iconH = ICON_H + 6;  // 30px
  const int iconW = ICON_W * 2;  // 48px ha ICON_W=24
  const int y = (TOPBAR_H - iconH) / 2;
  // A POS_BAT_ICON_X a régi (24px) ikon bal széle volt. Tartsuk a jobb szélét, ezért balra toljuk.
  const int x = POS_BAT_ICON_X - ICON_W;

  // Change-detect + force redraw (LittleFS/full redraw után).
  static bool inited = false;
  static uint8_t last_bucket = 255;
  static bool last_charging = false;

  int pct = g_dev_batt;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  const uint8_t bucket = (pct >= 70) ? 2 : (pct >= 30) ? 1 : 0; // zöld / sárga / piros
  const bool charging = g_dev_charging;

  if (!g_force_status_redraw) {
    if (inited && bucket == last_bucket && charging == last_charging) return;
  }
  inited = true;
  last_bucket = bucket;
  last_charging = charging;

  // Törlés
  M5.Display.fillRect(x - 2, y - 2, iconW + 4, iconH + 4, TFT_BLACK);

  // pct már clamped fent.

  // Test (battery body) és "pöcök"
  const int bodyX = x;
  const int bodyY = y + 6;
  const int bodyW = iconW - 6;
  const int bodyH = iconH - 12;
  const int tipW  = 5;
  const int tipH  = bodyH / 2;
  const int tipX  = bodyX + bodyW;
  const int tipY  = bodyY + (bodyH - tipH) / 2;

  // Kontúr
  M5.Display.drawRoundRect(bodyX, bodyY, bodyW, bodyH, 3, TFT_WHITE);
  M5.Display.fillRoundRect(tipX, tipY, tipW, tipH, 2, TFT_WHITE);

  // Belső kitöltés 4 szegmenssel
  const int pad = 3;
  const int inX = bodyX + pad;
  const int inY = bodyY + pad;
  const int inW = bodyW - 2 * pad;
  const int inH = bodyH - 2 * pad;

  // százalék -> 0..4 szegmens
  int seg = (pct + 24) / 25;     // 0..4, kerekítve
  if (seg < 0) seg = 0;
  if (seg > 4) seg = 4;

  // 3-színű töltöttség (piros/sárga/zöld)
  const uint16_t fillColor = (pct <= 20) ? TFT_RED : ((pct <= 50) ? TFT_YELLOW : TFT_GREEN);

  const int gap = 2;
  const int segW = (inW - 3 * gap) / 4;

  // háttér törlés (biztos ami biztos)
  M5.Display.fillRect(inX, inY, inW, inH, TFT_BLACK);

  for (int i = 0; i < seg; ++i) {
    const int sx = inX + i * (segW + gap);
    M5.Display.fillRect(sx, inY, segW, inH, fillColor);
  }

  // Töltés jel (villám) – diszkrét overlay
  if (g_dev_charging) {
    const int cx = bodyX + bodyW / 2;
    const int cy = bodyY + bodyH / 2;
    M5.Display.drawLine(cx - 3, cy - 5, cx + 1, cy - 1, TFT_BLACK);
    M5.Display.drawLine(cx + 1, cy - 1, cx - 2, cy - 1, TFT_BLACK);
    M5.Display.drawLine(cx - 2, cy - 1, cx + 3, cy + 5, TFT_BLACK);
  } else if (pct <= 15) {
    // Kritikus jel (!)
    const int cx = bodyX + bodyW / 2;
    M5.Display.fillRect(cx - 1, bodyY + 3, 2, bodyH - 8, TFT_BLACK);
    M5.Display.fillRect(cx - 1, bodyY + bodyH - 4, 2, 2, TFT_BLACK);
  }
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





// --- TTF igazítás segédfüggvények (Roboto) ---
// Roboto is proportional; we only need "good enough" centering for short labels.
// UTF-8 kódpontok száma (ékezetes betűk is 1-nek számítanak)
static int ui_utf8_codepoints(const String& s) {
  const char* p = s.c_str();
  int n = 0;
  while (*p) {
    utf8_next(p);
    ++n;
  }
  return n;
}

static int ui_ttf_est_width_px(const String& s, int px) {
  if (s.length() == 0) return 0;
  if (g_ttf_ok) {
    g_font.setFontSize(px);
    return (int)g_font.getTextWidth(s.c_str()); // UTF-8 aware
  }
  // Fallback (ha nincs TTF betöltve)
  M5.Display.setFont(&fonts::DejaVu18);
  M5.Display.setTextSize(1);
  return (int)M5.Display.textWidth(s.c_str());
}

// UTF-8 (kódpont-alapú) truncálás becsült pixel-szélességre.
// Nem tökéletes tipográfia, de stabil és gyors, és a UI-ban jól használható.
static String ui_ttf_truncate_to_width(const String& s, int px, int maxW) {
  if (maxW <= 0) return String("");
  if (ui_ttf_est_width_px(s, px) <= maxW) return s;

  const String ell = "...";
  const int ellW = ui_ttf_est_width_px(ell, px);
  if (ellW >= maxW) return ell;

  const char* base = s.c_str();
  const char* p = base;
  int cps = 0;
  while (*p) {
    const char* before = p;
    utf8_next(p);
    ++cps;
    const int w = (int)(cps * px * 0.56f);
    if (w + ellW > maxW) {
      const int cut = (int)(before - base);
      return s.substring(0, cut) + ell;
    }
  }
  return s;
}

static void ui_draw_text_ttf_center(int cx, int y, int px, const String& s, uint16_t fg, uint16_t bg) {
  const int w = ui_ttf_est_width_px(s, px);
  ui_draw_text_ttf_left(cx - (w / 2), y, px, s, fg, bg);
}

static void ui_draw_text_ttf_right(int rx, int y, int px, const String& s, uint16_t fg, uint16_t bg) {
  const int w = ui_ttf_est_width_px(s, px);
  ui_draw_text_ttf_left(rx - w, y, px, s, fg, bg);
}


// --- Kliens alsó sáv (B/C képernyő) ---

// --- Kliens alsó sáv (B/C + tréning) ---
// Szabályok (V3.0 UI redesign):
// - Fix magasság, soha nem tolódik el.
// - Max 2 sor:
//    * felső sor: opcionális figyelmeztetés / információ (pl. "Csatlakoztasd a fejhallgatót.")
//    * alsó sor: "Név (n/20)" középre igazítva, név fontja fix
// - Nincs overlay doboz, nincs egy sorba zsúfolás.
static void draw_client_bottom_bar(const AitClient& client, const String& line2, int block, BottomBlockMode mode) {
  const int barH = CLIENT_BAR_H;
  const int barY = LCD_H - barH;

  const int pxName = 22;   // alsó sor
  const int pxMsg  = 16;   // üzenet sáv
  const int xPad   = 12;

  // --- ALSÓ STÁTUSZ SÁV (fix magasság, fix pozíció) ---
  // A bottom bar mindig 2 soros lehet: felső sor üzenet (opcionális), alsó sor név+(n/20).
  // Fontos: az üzenet NEM kerülhet a visszaszámláló (gauge) frissítési régiójába, különben
  // részleges redraw-nál "katyvasz" keletkezik. Ezért az üzenet a bar-on BELÜL van.
  const bool hasMsg = (line2.length() > 0);

  // blokk sorszám (1..20)
  const int totalBlocks = 20;
  int b = block;
  if (b < 1) b = 1;
  if (b > totalBlocks) b = totalBlocks;
  const String suffix = String(" (") + String(b) + "/" + String(totalBlocks) + ")";

  uint16_t suffixColor = TFT_GREEN;
  if (mode == BottomBlockMode::WAIT) suffixColor = TFT_YELLOW;
  if (mode == BottomBlockMode::DONE) suffixColor = TFT_WHITE;

  // --- flicker fix: csak akkor frissítünk, ha tényleg változott a tartalom ---
  static String s_last_key;
  String key = String(client.name) + "|" + String((int)mode) + "|" + String(b) + "|" + line2;
  if (key == s_last_key) return;
  s_last_key = key;

  // háttér törlése
  M5.Display.fillRect(0, barY, LCD_W, CLIENT_BAR_H, TFT_BLACK);

  // Felső sor: üzenet vagy (ha nincs üzenet) AIT-GO logó
  const int yMsg = barY + 2;
  if (hasMsg) {
    String msg = line2;
    if (msg.length() && msg[msg.length() - 1] != '.') msg += ".";
    ui_draw_text_ttf_center(LCD_W / 2, yMsg, pxMsg, msg, TFT_LIGHTGREY, TFT_BLACK);
  } else {
    // Profi elrendezés: aktív képernyőkön a logó a bottom bar üzenet sorába kerül.
    // (Ha üzenet van, a logót nem rajzoljuk.)
    const int w = 120; // a logo_bar.png kb. ekkora; draw_png_display kezeli a ténylegeset
    const int x = (LCD_W - w) / 2;
    const int y = yMsg;
    draw_png_display(LOGO_TOP_PATH, x, y);
  }

  // Alsó sor: Név + (n/20) — mindig UGYANOTT
  const int maxW = LCD_W - 2 * xPad;
  String name = client.name;

  int wSuf = ui_ttf_est_width_px(suffix, pxName);
  int availName = maxW - 8 - wSuf;
  if (availName < 40) availName = 40;
  name = ui_ttf_ellipsis_px(name, pxName, availName);

  int wName = ui_ttf_est_width_px(name, pxName);
  int totalW = wName + 8 + wSuf;
  int x0 = (LCD_W - totalW) / 2;
  if (x0 < xPad) x0 = xPad;

  // FIX Y: a bar aljától számolva (nem ugrál msg-től)
  // Ha van üzenet, ettől függetlenül ugyanott marad.
  // A Core2 alsó érintő gombok jelölései miatt hagyjunk fix alsó margót.
  // Így a név+(n/20) nem csúszik ki, és optikailag stabilan "alul" marad.
  const int bottomPad = 28;
  int yName = barY + barH - bottomPad - pxName;
  ui_draw_text_ttf_left(x0, yName, pxName, name, TFT_WHITE, TFT_BLACK);
  ui_draw_text_ttf_left(x0 + wName + 8, yName, pxName, suffix, suffixColor, TFT_BLACK);
}


static void draw_ready_screen_static(const AitClient& client, uint8_t next_block) {
  int waitSec = 0;
  int nb = 0;
  ProtoStartGate gate = protocol_check_start_gate(&waitSec, &nb);

  UiGaugeState gs;
  uint32_t rem, tot;
  const char* overrideText = nullptr;
  ready_gate_to_gauge(gate, waitSec, gs, rem, tot, overrideText);

  UiGaugeLayout lay;
  ui_gauge_render(M5.Display, gs, rem, tot, &lay, overrideText);

  // Tréning sorszám felül: "X/20"
  // Középső ikon hitbox a touch-hoz
  g_center_icon_x = lay.icon_x;
  g_center_icon_y = lay.icon_y;
  g_center_icon_w = lay.icon_w;
  g_center_icon_h = lay.icon_h;
  g_center_icon_hit_valid = true;
  g_center_icon_last_path = nullptr;

  // Alsó sor (kliens név + blokk / szabály információ)
  String line2 = "";
  BottomBlockMode bbm = BottomBlockMode::RUN;
  int display_block = (int)next_block;

  if (gate == PROTO_GATE_DONE) {
    // 20. után: ne legyen "várakozás" üzenet és a blokk jelölés legyen fehér.
    line2 = "";
    display_block = 20;
    bbm = BottomBlockMode::DONE;
  } else if (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT) {
    line2 = u8"Várakozás következő tréningig.";
    bbm = BottomBlockMode::WAIT;
  } else if (gate == PROTO_GATE_TIME_NOT_READY) {
    line2 = "Idő szinkron...";
    bbm = BottomBlockMode::WAIT;
  } else if (gate == PROTO_GATE_NO_HEADPHONE) {
    line2 = "Csatlakoztasd a fejhallgatót.";
    bbm = BottomBlockMode::INLINE_WARN;
  }

  draw_client_bottom_bar(client, line2, display_block, bbm);

  g_ready_gate_last = gate;
  g_ready_next_block_last = next_block;
  g_ready_line2_last = line2;
  g_last_ready_tick_ms = millis();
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
  const uint16_t bg = TFT_BLACK;

  // "VÉGE" felirat (TTF, ékezet biztos)
  ui_draw_text_ttf_center(LCD_W / 2, clear_top + 36, 58, "VÉGE", TFT_GREEN, bg);


  // Done ikon
  const int ICON_SZ = 64;
  int iconY = clear_top + 70;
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
  draw_client_bottom_bar(client, "", 20, BottomBlockMode::DONE);
}

// Összes releváns rész újrarajzolása (nem törlünk teljes képernyőt)

static void ui_redraw_all_immediate() {
  // Teljes törlés csak képernyőváltáskor kell (különben villanás). Általános státusz-frissítésnél ne töröljünk.
  // Fontos: tréning közben a UI csak részleges redraw-t csinál (óra + alsó sáv), ezért ilyenkor TILOS
  // teljes képernyőt letörölni, mert fekete maradna a háttér, és csak a "változó" részek rajzolódnának ki.
  const bool training_active = (g_train_remaining > 0);

// A "full clear" csak olyan képernyőn engedhető meg, ahol a teljes UI úgyis full redraw-t csinál.
// A gauge-alapú képernyők (READY/COOLDOWN/DAILY_LIMIT) és a tréning képernyő részleges rajzolást használnak,
// ezért ott TILOS a teljes képernyő törlése, különben fekete marad a háttér és csak a változó részek rajzolódnak ki.
if (g_need_full_clear) {
  bool allow_full_clear = true;

  // Boot->main után rövid ideig tiltsuk a full clear-t a főképernyőn, hogy ne villanjon.
  if (g_ui_state == UI_TRAINER && g_no_full_clear_until_ms != 0 && (int32_t)(millis() - g_no_full_clear_until_ms) < 0) {
    allow_full_clear = false;
  }

  if (training_active) {
    allow_full_clear = false;
  } else {
    // Ha aktív kliens van, és a protokoll READY/WAIT típusú (gauge), inkább invalidáljuk a gauge cache-t,
    // és hagyjuk, hogy a UI saját maga rajzolja újra a szükséges régiókat.
    int activeIdx0 = state_get_active_client_idx();
    if (activeIdx0 >= 0) {
      int waitSec0 = 0;
      int nb0 = 0;
      ProtoStartGate gate0 = protocol_check_start_gate(&waitSec0, &nb0);

      const bool gauge_screen = (gate0 != PROTO_GATE_OK) || (waitSec0 > 0);
      if (gauge_screen) {
        allow_full_clear = false;
        ui_gauge_invalidate(); // következő render full redraw-t csinál a gauge sávban
      }
    }
  }

  if (allow_full_clear) {
    M5.Display.fillRect(0, 0, LCD_W, LCD_H, TFT_BLACK);
  }

  // A "full clear" igényt itt elhasználtuk (akár töröltünk, akár cache-t invalidáltunk).
  g_need_full_clear = false;
}

  // READY countdown state reset (ne maradjon aktív más képernyőkön)
  g_ready_cd_rect_ready = false;
  g_ready_cd_len = 0;
  g_ready_cd_last[0] = 0;
  g_ready_gate_last = PROTO_GATE_OK;
  g_ready_next_block_last = 0;
  g_ready_line2_last = "";
  g_last_ready_tick_ms = 0;

  // Topbar ikonok
// Boot->main vagy "no full clear" esetén előfordulhat, hogy a boot logó maradványa a topbar szélein látszik.
// Itt egyszer célzottan töröljük a TOPBAR sávot, villanás nélkül.
if (g_need_topbar_clear) {
  M5.Display.fillRect(0, 0, LCD_W, TOPBAR_H, TFT_BLACK);
  g_need_topbar_clear = false;
}

  g_force_status_redraw = true;
  refresh_wifi_icon();
  refresh_hp_icon();
  refresh_mqtt_icon();
  refresh_battery();

  refresh_logo_top();
  g_force_status_redraw = false;
  if (training_active) {
    // Tréning alatt is lehet képernyőváltás (touch, overlay, stb.), ilyenkor a "full clear" helyett
    // célzottan rajzoljuk újra a tréning középrészt + alsó sávot.
    if (g_need_full_clear) {
      draw_training_center_and_title();
      draw_training_overlay_minimal(true);
      g_need_full_clear = false;
    }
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

  g_need_full_clear = false;
}





// --- Boot screen helpers (ported from src_0202) ---
static String ui_boot_make_serial() {
  uint64_t efuse = ESP.getEfuseMac();
  uint32_t sn32 = (uint32_t)(efuse & 0xFFFFFFFFULL);
  char buf[12];
  snprintf(buf, sizeof(buf), "%08X", (unsigned)sn32);
  return String(buf);
}

static String ui_boot_build_yyyymmdd() {
  const char* d = __DATE__;
  if (!d || strlen(d) < 11) return String("00000000");
  char mon[4] = { d[0], d[1], d[2], 0 };
  int day  = atoi(d + 4);
  int year = atoi(d + 7);
  int m = 0;
  if      (!strcmp(mon, "Jan")) m = 1;
  else if (!strcmp(mon, "Feb")) m = 2;
  else if (!strcmp(mon, "Mar")) m = 3;
  else if (!strcmp(mon, "Apr")) m = 4;
  else if (!strcmp(mon, "May")) m = 5;
  else if (!strcmp(mon, "Jun")) m = 6;
  else if (!strcmp(mon, "Jul")) m = 7;
  else if (!strcmp(mon, "Aug")) m = 8;
  else if (!strcmp(mon, "Sep")) m = 9;
  else if (!strcmp(mon, "Oct")) m = 10;
  else if (!strcmp(mon, "Nov")) m = 11;
  else if (!strcmp(mon, "Dec")) m = 12;
  char buf[12];
  snprintf(buf, sizeof(buf), "%04d%02d%02d", year, m, day);
  return String(buf);
}

static String ui_boot_get_mac_str() {
  uint8_t mac6[6] = {0};
  if (esp_read_mac(mac6, ESP_MAC_WIFI_STA) != ESP_OK) {
    uint64_t mac = ESP.getEfuseMac();
    for (int i = 0; i < 6; ++i) mac6[5 - i] = (mac >> (i * 8)) & 0xFF;
  }
  char buf[20];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac6[0], mac6[1], mac6[2], mac6[3], mac6[4], mac6[5]);
  return String(buf);
}

static void ui_draw_boot_screen(bool force) {
  // Boot képernyő: logó + szövegek. Ne villogjon: ne töröljük és ne rajzoljuk újra az egész képernyőt folyamatosan.
  // A logó nyers RGB565 tömbből jön (logo2_rgb565.h), a szövegek Roboto TTF-fel (ha LittleFS már kész).

  static bool bg_drawn = false;
  static bool logo_conv_ready = false;
  static uint16_t logo_conv[logo2_rgb565_w * logo2_rgb565_h];

  // TTF csak FS után tölthető (ha később válik elérhetővé, a következő hívás betölti)
  if (g_fs_ready && !g_ttf_ok) {
    ui_load_ttf_auto();  // tries /fonts/Roboto-Regular.ttf and /Roboto-Regular.ttf
  }

  // Első rajzolás (vagy force): háttér + logó
  if (force || !bg_drawn) {
    M5.Display.fillScreen(TFT_BLACK);

    // A nyers tömb színrendjét illesztjük a panelhez.
    // A nyers tömb "big-endian" byte-sorrenddel készült; pushImage-hez little-endian 16 bit kell.
    // Ezért byte-swap-ot végzünk (nem csatorna-cserét).
    if (!logo_conv_ready) {
      const int n = logo2_rgb565_w * logo2_rgb565_h;
      for (int i = 0; i < n; ++i) {
        // A generátor "big-endian" (byte-sorrend) 565 értékeket ad; az ESP32 little-endian.
        // Itt byte-swap-ot végzünk, NEM R<->B csere!
        uint16_t v = logo2_rgb565[i];
        logo_conv[i] = (uint16_t)((v << 8) | (v >> 8));
      }
      logo_conv_ready = true;
    }

    const int logoW = logo2_rgb565_w;
    const int logoH = logo2_rgb565_h;
    const int logoX = (LCD_W - logoW) / 2;
    // Logo as high as possible (user request). Keep only a minimal margin.
    const int logoY = 2;

    M5.Display.pushImage(logoX, logoY, logoW, logoH, logo_conv);

    bg_drawn = true;
  }

  // A logó alatti szöveges területet minden alkalommal töröljük, különben az
  // újrarajzolás (FS/TTF későbbi betöltése, FW string frissülése) "ráír" a korábbi
  // tartalomra és összecsúszik.
  {
    const int yTextTop = 2 + logo2_rgb565_h;  // clear from logo bottom
    if (yTextTop < LCD_H) {
      M5.Display.fillRect(0, yTextTop, LCD_W, LCD_H - yTextTop, TFT_BLACK);
    }
  }

  // --- Szlogen: logó alatt, a rendelkezésre álló helyhez igazítva ---
  // A 30px-es betű túl mélyre tolta az alsó infó blokkot, ezért itt kicsit feszesebbre vesszük.
  const int sloganPx = 28;
  const int logoY_const = 2;
  const int logoH_const = logo2_rgb565_h;
  const int sloganY1 = logoY_const + logoH_const - 20;  // 1 line higher, closer to logo
  // TTF-nél a tényleges sor-magasság nem pontosan = px, ezért adjunk biztos sortávot.
  const int sloganLineStep = 32;
  // A logó piros eleméhez illő szín (ha inkább zöld kell, állítsd TFT_GREEN-re).
  const uint16_t sloganColor = 0xE904; // sampled from logo red pixels
  ui_draw_text_ttf_center(LCD_W / 2, sloganY1,                   sloganPx, u8"Audit\u00edv feldolgoz\u00e1st", sloganColor, TFT_BLACK);
  ui_draw_text_ttf_center(LCD_W / 2, sloganY1 + sloganLineStep,  sloganPx, u8"seg\u00edt\u0151 tr\u00e9ning",       sloganColor, TFT_BLACK);

  // --- Info sorok: jól olvashatóan ---
  const int infoPx = 20;
  int y = sloganY1 + (3 * sloganLineStep) + 6;  // a 2. sor alatt

  // Biztosítsuk, hogy mindhárom info sor (FW/SN/MAC) szépen kiférjen.
  // (Garantáljuk, hogy a MAC ne lógjon le a kijelző alján.)
  const int infoLineStep = 26;
  const int infoBlockH = infoLineStep * 3;
  const int bottomMargin = 4;
  const int maxTop = (LCD_H - bottomMargin) - infoBlockH;
  if (y > maxTop) y = maxTop;

  const String mac = ui_boot_get_mac_str();
  const String sn  = ui_boot_make_serial();
  const String bld = ui_boot_build_yyyymmdd();
  const String fw  = g_fw_version.length() ? g_fw_version : String("v0.0.0");

  // Order requested: FW, SN, MAC
  ui_draw_text_ttf_left(18, y, infoPx, "FW: " + fw + " | " + bld, TFT_WHITE, TFT_BLACK);
  y += infoLineStep;
  ui_draw_text_ttf_left(18, y, infoPx, "SN: " + sn, TFT_WHITE, TFT_BLACK);
  y += infoLineStep;
  ui_draw_text_ttf_left(18, y, infoPx, "MAC: " + mac, TFT_WHITE, TFT_BLACK);
}
// ---- PUBLIC API ----
void ui_begin() {
  Serial.println("[UI] Inicializálás...");

  // Firmware version string for boot screen (from build_flags -DAITGO_FIRMWARE_VERSION=...)
  #ifdef AITGO_FIRMWARE_VERSION
    g_fw_version = String(AITGO_FIRMWARE_VERSION);
  #endif

  M5.Display.setColorDepth(16);
  M5.Display.setTextWrap(false);

  g_ui_state   = UI_BOOTING;
  g_dirty      = true;
  g_last_draw  = 0;
  g_fs_ready   = false;
  g_logo_drawn = false;

  g_boot_start_ms = millis();
  rt_set_booting(true);
  g_boot_drawn = false;
  g_boot_done = false;
  g_boot_text_dirty = true;

  // Boot screen (logo + text)
  ui_load_ttf_auto();  // ensure Roboto is available for boot screen (HU accents)
  ui_draw_boot_screen(true);
}


void ui_loop() {
  static uint32_t last_full_draw   = 0;
  static int      last_idle_sec    = -1;  // idle állapotban használt
  static int      last_train_sec   = -1;  // tréning közbeni utolsó kirajzolt másodperc
  static int      last_train_mode  = -1;  // 0=RUNNING(pause icon), 1=PAUSED(play icon), 2=NO_HP(headphone)
  static uint32_t last_train_draw  = 0;   // tréning közbeni utolsó rajzolás ideje (ms)
  static uint32_t last_ready_gauge = 0;   // READY/cooldown gauge frissítés (ms)

  uint32_t now = millis();

  // ---- Boot képernyő (villanásmentes) ----
  // A boot képernyőt ~2.2s-ig stabilan tartjuk, hogy FS/TTF be tudjon töltődni.
  // Utána egyetlen "full clear" redraw, majd innentől csak szükség szerint frissítünk.
  if (rt_is_booting()) {
    const uint32_t elapsed = (uint32_t)(now - g_boot_start_ms);
    if (elapsed < 2200) {
      if (g_boot_text_dirty || !g_boot_drawn) {
        ui_draw_boot_screen(false);
        g_boot_drawn = true;
        g_boot_text_dirty = false;
      }
      return;
    }
    // Boot vége -> egyszeri teljes redraw (képernyőváltás)
    rt_set_booting(false);
    g_need_topbar_clear = true;
    // Boot->main után rövid ideig ne legyen újabb full clear (különben villan a fő képernyő)
    g_no_full_clear_until_ms = millis() + 1500;

    g_need_full_clear = true;
    g_need_topbar_clear = true;
    g_dirty = true;
  }


  // Apply deferred UI state change requests (safe cross-task handoff)
  if (g_ui_state_pending) {
    g_ui_state_pending = false;
    ui_set_state((UiState)g_ui_state_req);
  }
  bool training_active = (g_train_remaining > 0);

  // --- Fejhallgató ikon debounce (jack kihúzásnál) ---
  // ui_update_bt(false) csak "pending"-re állít, hogy egy-egy átmeneti I2C/Wire hiba
  // ne villogtassa az ikont. Itt érvényesítjük a kikapcsolást rövid késleltetéssel.
  if (g_bt_pending_off) {
    static constexpr uint32_t HP_OFF_DEBOUNCE_MS = 120;
    if ((uint32_t)(now - g_bt_off_since) >= HP_OFF_DEBOUNCE_MS) {
      g_bt_pending_off = false;
      if (g_bt_ok) {
        g_bt_ok = false;
        refresh_hp_icon();
      }
    }
  }
  // Fejhallgató (jack detect) ikon frissítése periodikusan (tréning közben is fontos visszajelzés).
  static uint32_t last_hp_poll = 0;
  if ((uint32_t)(now - last_hp_poll) >= 500) {
    last_hp_poll = now;
    refresh_hp_icon();
  }


  if (!training_active) {
    // --- NINCS TRÉNING ---
    last_train_sec  = -1;
    last_train_mode = -1;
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

    // READY/cooldown gauge 1 Hz frissítés (csak ha van aktív kliens és nem "KÉSZ")
    if ((uint32_t)(now - last_ready_gauge) >= 900) {
      last_ready_gauge = now;

      int activeIdx = state_get_active_client_idx();
      if (activeIdx >= 0) {
        AitClient client;
        if (state_get_client((size_t)activeIdx, client)) {
          TrainingLog log;
          state_load_training_log(client.id, log);
          if (log.last_completed_block < 20) {
            uint8_t nextBlock = (uint8_t)(log.last_completed_block + 1);
            if (nextBlock < 1) nextBlock = 1;
            if (nextBlock > 20) nextBlock = 20;

            int waitSec = 0;
            int nb = 0;
            ProtoStartGate gate = protocol_check_start_gate(&waitSec, &nb);

            UiGaugeState gs;
            uint32_t rem, tot;
            const char* overrideText = nullptr;
            ready_gate_to_gauge(gate, waitSec, gs, rem, tot, overrideText);

            UiGaugeLayout lay;
            ui_gauge_render(M5.Display, gs, rem, tot, &lay, overrideText);
            // Touch hitbox
            g_center_icon_x = lay.icon_x;
            g_center_icon_y = lay.icon_y;
            g_center_icon_w = lay.icon_w;
            g_center_icon_h = lay.icon_h;
            g_center_icon_hit_valid = true;
            g_center_icon_last_path = nullptr;

            // Alsó sor csak változáskor (ne villogjon)
            String line2 = "";
            if (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT) {
              line2 = u8"Várakozás következő tréningig.";
            } else if (gate == PROTO_GATE_TIME_NOT_READY) {
              line2 = "Idő szinkron...";
            } else if (gate == PROTO_GATE_NO_HEADPHONE) {
              line2 = "Csatlakoztasd a fejhallgatót.";
            }
            {
              // Bottom bar + üzenetsáv: READY/COOLDOWN alatt a gauge frissítés törölheti ezt a területet,
              // ezért 1 Hz-en újrarajzoljuk (deterministikus, villogás nélkül).
              BottomBlockMode bbm2 = BottomBlockMode::RUN;
              int display_block2 = (int)nextBlock;
              if (gate == PROTO_GATE_DONE) { display_block2 = 20; bbm2 = BottomBlockMode::DONE; }
              else if (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT || gate == PROTO_GATE_TIME_NOT_READY) { bbm2 = BottomBlockMode::WAIT; }
              else if (gate == PROTO_GATE_NO_HEADPHONE) { bbm2 = BottomBlockMode::INLINE_WARN; }

              draw_client_bottom_bar(client, line2, display_block2, bbm2);

              g_ready_line2_last = line2;
              g_ready_gate_last = gate;
              g_ready_next_block_last = nextBlock;
            }
          }
        }
      }
    }

  } else {
    // --- TRÉNING FUT ---
    int remaining = g_train_remaining;
    if (remaining < 0) remaining = 0;

    // mód: ikon / logika
    int mode = 0;
    if (!audio_headphone_cached()) mode = 2;
    else if (protocol_is_session_paused()) mode = 1;
    else mode = 0;

    // Belépéskor: statikus elemek egyszeri kirajzolása + gauge
    if (!g_training_ui_initialized) {
      g_training_ui_initialized         = true;
      g_training_bottom_bar_initialized = false; // alul egyszer rajzoljuk
      g_train_cd_rect_ready             = false;

      // alsó kliens sáv (név + tréning sorszám)
      draw_training_overlay_minimal(false);

      // gauge + ikon hitbox
      UiGaugeState gs = (mode == 2) ? UiGaugeState::READY : (mode == 1 ? UiGaugeState::PAUSED : UiGaugeState::RUNNING);
      UiGaugeLayout lay;
      ui_gauge_render(M5.Display, gs, (uint32_t)remaining, (uint32_t)UI_GAUGE_SESSION_BLOCKLEN_SEC, &lay, nullptr);
      draw_training_overlay_minimal(false);
      g_center_icon_x = lay.icon_x;
      g_center_icon_y = lay.icon_y;
      g_center_icon_w = lay.icon_w;
      g_center_icon_h = lay.icon_h;
      g_center_icon_hit_valid = true;
      g_center_icon_last_path = nullptr;

      last_train_sec  = remaining;
      last_train_mode = mode;
      last_train_draw = now;
    }

    // 1 Hz: gauge frissítés (másodperc változás) + azonnal, ha mód vált (pause/resume, fejhallgató)
    // Ha épp hangerő-overlay van (kék hangerő-mód), akkor a másodperc változás NEM rajzolhatja vissza
    // a normál (zöld) idő-kijelzést. Ilyenkor csak a módváltás (pause/resume, HP) frissítsen.
    bool need_redraw = (mode != last_train_mode) || (!g_vol_overlay_visible && (remaining != last_train_sec));
    if (need_redraw) {
      // módváltásnál ne várjunk 900ms-ot
      const uint32_t minGap = (mode != last_train_mode) ? 60 : 900;
      if ((uint32_t)(now - last_train_draw) >= minGap) {
        int prev_mode = last_train_mode;
        last_train_sec  = remaining;
        last_train_mode = mode;
        last_train_draw = now;

        // Alsó sáv: csak módváltáskor rajzoljuk újra (pl. fejhallgató kihúzás -> figyelmeztetés).
        if (prev_mode != mode) {
          g_training_bottom_bar_initialized = false;
          draw_training_overlay_minimal(false);
        }

        if (g_vol_overlay_visible) {
          // Hangerő-módban (kék) csak az ikon/állapot frissüljön – a ui_draw_volume_bar() újrarajzolja a gauge-t is.
          ui_draw_volume_bar(true);
          draw_training_overlay_minimal(false);
        } else {
          UiGaugeState gs = (mode == 2) ? UiGaugeState::READY : (mode == 1 ? UiGaugeState::PAUSED : UiGaugeState::RUNNING);
          UiGaugeLayout lay;
          ui_gauge_render(M5.Display, gs, (uint32_t)remaining, (uint32_t)UI_GAUGE_SESSION_BLOCKLEN_SEC, &lay, nullptr);
          draw_training_overlay_minimal(false);
          g_center_icon_x = lay.icon_x;
          g_center_icon_y = lay.icon_y;
          g_center_icon_w = lay.icon_w;
          g_center_icon_h = lay.icon_h;
          g_center_icon_hit_valid = true;
          g_center_icon_last_path = nullptr;
        }
      }
    }

    // --- Hangerő overlay auto-hide (30s) ---
    if (g_vol_overlay_visible) {
      // Ha közben kihúzzák a fejhallgatót, azonnal tüntessük el.
      if (!audio_headphone_cached()) {
        // Commit last volume tweak (persist once) when the overlay is dismissed.
        protocol_commit_pending_volume(true);
        g_vol_overlay_visible = false;
        g_vol_btns_hit_valid = false;
        g_vol_slider_hit_valid = false;
        // Visszaállítás normál (idő) gauge-ra
        UiGaugeState gs = UiGaugeState::READY;
        int remaining2 = g_train_remaining;
        if (remaining2 < 0) remaining2 = 0;
        UiGaugeLayout lay;
        ui_gauge_render(M5.Display, gs, (uint32_t)remaining2, (uint32_t)UI_GAUGE_SESSION_BLOCKLEN_SEC, &lay, nullptr);
        draw_training_overlay_minimal(false);
        g_center_icon_x = lay.icon_x; g_center_icon_y = lay.icon_y; g_center_icon_w = lay.icon_w; g_center_icon_h = lay.icon_h;
        g_center_icon_hit_valid = true; g_center_icon_last_path = nullptr;
      } else if ((uint32_t)(now - g_vol_overlay_last_touch_ms) >= VOLUME_OVERLAY_TIMEOUT_MS) {
        // Commit last volume tweak (persist once) when the overlay times out.
        protocol_commit_pending_volume(true);
        g_vol_overlay_visible = false;
        g_vol_btns_hit_valid = false;
        g_vol_slider_hit_valid = false;
        // Visszaállítás normál (idő) gauge-ra
        int remaining2 = g_train_remaining;
        if (remaining2 < 0) remaining2 = 0;
        int mode2 = 0;
        if (!audio_headphone_cached()) mode2 = 2;
        else if (protocol_is_session_paused()) mode2 = 1;
        else mode2 = 0;
        UiGaugeState gs = (mode2 == 2) ? UiGaugeState::READY : (mode2 == 1 ? UiGaugeState::PAUSED : UiGaugeState::RUNNING);
        UiGaugeLayout lay;
        ui_gauge_render(M5.Display, gs, (uint32_t)remaining2, (uint32_t)UI_GAUGE_SESSION_BLOCKLEN_SEC, &lay, nullptr);
        draw_training_overlay_minimal(false);
        g_center_icon_x = lay.icon_x; g_center_icon_y = lay.icon_y; g_center_icon_w = lay.icon_w; g_center_icon_h = lay.icon_h;
        g_center_icon_hit_valid = true; g_center_icon_last_path = nullptr;
      }
    }

    // Tréning közben továbbra sem hívjuk a ui_redraw_all_immediate()-et.
  }

  // Touch kezelése: gyors poll a main loopban (ui_main_touch_poll), hogy a rövid tapok se vesszenek el.
}

void ui_set_fs_ready(bool ready) {
  if (g_fs_ready != ready) {
    g_fs_ready = ready;
    g_dirty    = true;
    g_boot_text_dirty = true;

    if (g_fs_ready) {
      // Kényszerített topbar redraw: ha a státusz ikonok PNG-ként már korábban
      // próbáltak kirajzolódni LittleFS nélkül, akkor a change-detect miatt
      // később nem frissülnének.
      g_force_status_redraw = true;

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

void ui_set_firmware_version(const String& fw) {
  if (g_fw_version != fw) {
    g_fw_version = fw;
    g_boot_text_dirty = true;
  }
}


void ui_set_state(UiState st) {
  if (g_ui_state != st) {
    g_ui_state = st;
    g_dirty = true;
    // Valódi képernyőváltáskor engedjük a full clear-t azonnal
    g_no_full_clear_until_ms = 0;
    g_need_full_clear = true;
  }
}

void ui_request_state(UiState st) {
  g_ui_state_req = st;
  g_ui_state_pending = true;
}


void ui_update_time(const String& hhmm, const String& ymd) {
  // csak akkor dolgozunk, ha tényleg változott
  if (g_clock_str != hhmm || g_date_str != ymd) {
    g_clock_str = hhmm;
    g_date_str  = ymd;

    // Tréning közben nem frissítjük a felső óra/dátum mezőket,
    // és NEM állítjuk g_dirty-t, mert az perc/másodperc alapon
    // felesleges teljes redraw-t okozna (ikon "villogás").
    if (g_train_remaining > 0) return;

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

void ui_update_wifi_visibility(bool visible) {
  if (g_wifi_visible == visible) return;
  g_wifi_visible = visible;
  // WiFi ikon láthatósága változott → frissítjük (és ezzel együtt az MQTT-t is, mert WiFi nélkül nincs MQTT ikon)
  refresh_wifi_icon();
  refresh_mqtt_icon();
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
  // FIX05b: battery smoothing + outlier rejection + slower UI updates (avoid 0% flashes)
  static bool     s_have_valid = false;
  static int      s_last_raw   = -1;
  static float    s_ema        = -1.0f;
  static uint32_t s_last_ms    = 0;
  static int      s_last_shown = -1;
  static bool     s_last_chg   = false;

  // Basic clamp
  if (dev_percent < 0) dev_percent = 0;
  if (dev_percent > 100) dev_percent = 100;

  const uint32_t now = millis();

  // Update at most every 3000ms (battery changes slowly)
  if (now - s_last_ms < 3000) {
    return;
  }
  s_last_ms = now;

  // Reject obvious bogus spikes (common during I2C hiccups / early boot)
  if (s_last_raw >= 0) {
    const int jump = abs(dev_percent - s_last_raw);

    // "0%" flash guard: if we had a sane value, and suddenly 0 while not charging -> ignore once
    if (!dev_charging && dev_percent == 0 && s_last_raw >= 10) {
      return;
    }

    // Sudden big jump without charging is suspicious
    if (!dev_charging && jump >= 25) {
      return;
    }
  }
  s_last_raw = dev_percent;

  // Need 2 samples to lock-in initial value (avoid boot-time trash)
  if (!s_have_valid) {
    static int s_first = -1;
    if (s_first < 0) {
      s_first = dev_percent;
      return;
    }
    if (abs(dev_percent - s_first) > 20) {
      s_first = dev_percent;
      return;
    }
    s_have_valid = true;
    s_ema = (float)dev_percent;
  }

  // Exponential moving average
  const float alpha = 0.12f;
  s_ema = (alpha * (float)dev_percent) + ((1.0f - alpha) * s_ema);

  int shown = (int)lroundf(s_ema);
  if (shown < 0) shown = 0;
  if (shown > 100) shown = 100;

  // Only refresh UI if visible value or charging state changed
  if (shown != s_last_shown || dev_charging != s_last_chg) {
    g_dev_batt = shown;
    g_dev_charging = dev_charging;
    s_last_shown = shown;
    s_last_chg = dev_charging;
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
    g_need_full_clear                 = true;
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
    g_need_full_clear                 = true;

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
    if (!i2c_lock(2)) return false;
    auto event = M5.Touch.getDetail();
    i2c_unlock();
    if (event.wasPressed()) {
            ui_on_touch(event.x, event.y);
        return true;
    }
    return false;
}

void ui_on_touch(int x, int y) {
  // Ismétlődő érintés szűrő: ugyanaz a pozíció 150ms-en belül többször = csak egyszer kezeljük.
  // Ez szűri a FT6336 által generált "phantom repeat" eseményeket (fejhallgató csatlakoztatás
  // kapacitív csatolása, ujj tartás közben generált duplikált touch eventok).
  {
    static int      s_last_x  = -999;
    static int      s_last_y  = -999;
    static uint32_t s_last_ms = 0;
    const uint32_t now_t = millis();
    if (abs(x - s_last_x) <= 6 && abs(y - s_last_y) <= 10 &&
        now_t - s_last_ms < 150) {
      return;  // gyors ismétlés ugyanazon a pozíción -> eldobjuk
    }
    s_last_x  = x;
    s_last_y  = y;
    s_last_ms = now_t;
  }

  Serial.printf("[UI] ui_on_touch() x=%d y=%d\n", x, y);

  const bool training_active = (g_train_remaining > 0);

  // Ha a hangerő overlay látható, bármely érintés hosszabbítja az élettartamát.
  if (training_active && g_vol_overlay_visible) {
    g_vol_overlay_last_touch_ms = millis();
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
        draw_training_overlay_minimal(false);
        return;
      }
      if (x >= (g_vol_plus_x - PAD) && x < (g_vol_plus_x + g_vol_plus_w + PAD) &&
          y >= (g_vol_plus_y - PAD) && y < (g_vol_plus_y + g_vol_plus_h + PAD)) {
        Serial.println("[UI] Hangerő +1");
        protocol_adjust_master_volume_40(+1);
        ui_draw_volume_bar(true);
        draw_training_overlay_minimal(false);
        return;
      }
    }

    // (A vízszintes csúszka megszüntetve – csak +/-)
  }

  // 1) Középső ikon hitbox (B és tréning képernyőn)
  if (g_center_icon_hit_valid) {
    const int HIT_PAD = 18;
    if (x >= (g_center_icon_x - HIT_PAD) && x < (g_center_icon_x + g_center_icon_w + HIT_PAD) &&
        y >= (g_center_icon_y - HIT_PAD) && y < (g_center_icon_y + g_center_icon_h + HIT_PAD)) {
      // csak vezetékes fejhallgatóval engedjük
      if (!audio_headphone_cached()) {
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
        const bool was_paused = protocol_is_session_paused();

        // Azonnali ikon frissítés: ne várjunk a protocol_loop következő tickjére
        g_center_icon_last_path = nullptr;
        g_dirty = true;

        if (was_paused) {
          protocol_handle_pause(); // RESUME (beep a resume_internal()-ből)
        } else {
          protocol_handle_pause(); // PAUSE (beep a pause_internal()-ből)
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

        g_dirty = true;

        // Beep: az audió modul még ki van kapcsolva, M5.Speaker biztonságos
        ui_safe_beep(2000, 60, 140);

        // Zene + prompt indítása (ez lassú: ~3-4 mp, ikon a tréning képernyővel vált)
        protocol_handle_play();
        return;
      }  // end else (PLAY)

      // ikon biztos frissítése (TOGGLE ágból ideér ha nem returnölt)
      g_center_icon_last_path = nullptr;
      return;
    }  // end center icon hitbox
  }  // end g_center_icon_hit_valid

  
  // COOLDOWN / start-gate: ha a tréning nem aktív és még várakozni kell,
  // akkor a homokóra képernyőn ne legyen "érintőgomb" (ne nyisson overlay-t, ne törölje a kijelzőt).
  // A terapeuta ilyenkor úgysem tud indítani, csak megjelenítjük a várakozást.
  if (!training_active) {
    int wait_sec = 0;
    int next_block = 0;
    ProtoStartGate gate = protocol_check_start_gate(&wait_sec, &next_block);
    if (gate != PROTO_GATE_OK) {
      // biztosan maradjon rajzolt állapotban a képernyő
      g_dirty = true;
      return;
    }
  }

// 2) Hangerő overlay megnyitása csak a középső mező BAL/JOBB oldalán.
  // Így a középső PLAY/PAUSE ikon érintése nem hozza elő a +/− és csúszka elemeket.
  if (training_active && audio_headphone_cached()) {
    const int w = M5.Display.width();
    const int h = M5.Display.height();
    const int midTop = TOPBAR_H + 6;
    const int midBot = h - CLIENT_BAR_H - 6;
    const int sideW  = 90; // kb. 1/3 szélesség

    const bool inMid = (y >= midTop && y <= midBot);
    const bool inSide = (x <= sideW) || (x >= (w - sideW));
    if (inMid && inSide && !g_vol_overlay_visible) {
      g_vol_overlay_visible = true;
      g_vol_overlay_last_touch_ms = millis();
      ui_draw_volume_bar(true);
      draw_training_overlay_minimal(false);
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
// Azonnali ikon újrarajzolás: PAUSE ikon megjelenítése a prompt előtt.
// protocol_handle_play()-ból hívjuk, mielőtt a prompt lejátszódna.
void ui_force_pause_icon()
{
  if (!g_center_icon_hit_valid) return;
  const int pad = 2;
  M5.Display.fillRect(g_center_icon_x - pad, g_center_icon_y - pad,
                      g_center_icon_w + pad * 2, g_center_icon_h + pad * 2,
                      TFT_BLACK);
  draw_png_display(ICON64_PAUSE, g_center_icon_x, g_center_icon_y);
  g_center_icon_last_path = ICON64_PAUSE;
}

void ui_on_playpause_touched() {
  // Marad kompatibilitásból, de már nem használjuk a régi 'alsó harmad' logikát.
  if (!audio_headphone_cached()) return;
  // Tréning közben: a protocol_handle_pause() toggol (PAUSE/RESUME).
  // Ha nincs aktív tréning, akkor PLAY.
  if (protocol_is_session_paused() || audio_is_playing()) {
    protocol_handle_pause();
  } else {
    protocol_handle_play();
  }
}