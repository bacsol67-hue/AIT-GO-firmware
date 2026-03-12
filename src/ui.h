#pragma once
#include <Arduino.h>

// A kijelző állapotai
enum UiState {
    UI_IDLE     = 0,
    UI_RUNNING  = 1,
    UI_TRAINING = UI_RUNNING,
    UI_PAUSED   = 2,
    UI_TRAINER  = 3,
    UI_BOOTING  = 4
};

// Touch poll a main loopból (hogy a rövid tap se vesszen el)
// Returns true if a new press was detected in this tick.
bool ui_main_touch_poll();

void ui_begin();

// Fő redraw loop (throttlinggal)
void ui_loop();

// FS állapot
void ui_set_fs_ready(bool ready);

// Fő státusz
void ui_set_state(UiState st);
// Thread-safe request: applies on next ui_loop() tick (safe to call from web handlers)
void ui_request_state(UiState st);

// Idő/dátum
void ui_update_time(const String& hhmm, const String& ymd);

// Hálózat
void ui_update_network(bool wifi_ok, const String& ip, int rssi_dbm = 0);
inline void ui_update_network(bool wifi_ok, const String& ip) { ui_update_network(wifi_ok, ip, 0); }

// True, ha a konfigurált cél SSID látható a scan-ben (akkor is, ha még nincs kapcsolat).
void ui_update_wifi_visibility(bool visible);

// Tréner IP (TRAINER módban)
void ui_update_trainer_ip(const String& ip);

// Bluetooth/fejhallgató státusz
void ui_update_bt(bool connected, int headphone_batt);
void ui_update_bt(bool connected, const String& name, int headphone_batt);

// Saját eszköz akku
void ui_update_battery(int dev_percent, bool dev_charging);

// Tréning sor / hátralévő idő
void ui_update_training_status(const String& status_line, int remaining_sec);
void ui_update_training_info(const String& status_line, int remaining_sec);

// --- ÚJ: MQTT ikon (fehér = off, narancs = connected, zöld = recent activity) ---
void ui_update_mqtt(bool connected, bool active);

// Tréning overlay bekapcsolása és első kirajzolása
void ui_training_start(const String& clientName,
                       int currentBlock,      // pl. 5
                       int totalBlocks,       // pl. 20
                       int remainingMinutes,  // teljes blokk hátralévő perc
                       const String& trackTitle);

// Csak a hátralévő percek frissítése (percenként egyszer)
void ui_training_update_remaining_minutes(int remainingMinutes);

// Tréning overlay kikapcsolása, visszaállás normál óra/dátum nézetre
void ui_training_stop();
void ui_set_firmware_version(const String& fw);

// Azonnali PAUSE ikon rajzolás (protocol_handle_play()-ból, prompt előtt hívandó)
void ui_force_pause_icon();
