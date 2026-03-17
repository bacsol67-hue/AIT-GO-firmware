#pragma once

#include <Arduino.h>

enum UiState {
  UI_IDLE     = 0,
  UI_RUNNING  = 1,
  UI_TRAINING = UI_RUNNING,
  UI_PAUSED   = 2,
  UI_TRAINER  = 3,
  UI_BOOTING  = 4,
};

// Poll touch input from the main loop so short taps are not missed.
bool ui_main_touch_poll();

void ui_begin();
void ui_loop();

void ui_set_fs_ready(bool ready);
void ui_set_state(UiState st);

void ui_update_time(const String& hhmm, const String& ymd);

void ui_update_network(bool wifi_ok, const String& ip, int rssi_dbm = 0);
inline void ui_update_network(bool wifi_ok, const String& ip) {
  ui_update_network(wifi_ok, ip, 0);
}

// Indicates whether the configured target SSID is visible, even without a connection.
void ui_update_wifi_visibility(bool visible);

void ui_update_trainer_ip(const String& ip);

void ui_update_bt(bool connected, int headphone_batt);
void ui_update_bt(bool connected, const String& name, int headphone_batt);

void ui_update_battery(int dev_percent, bool dev_charging);

void ui_update_training_status(const String& status_line, int remaining_sec);
void ui_update_training_info(const String& status_line, int remaining_sec);

// MQTT icon state: disconnected / connected / recent activity.
void ui_update_mqtt(bool connected, bool active);

void ui_training_start(const String& clientName,
                       int currentBlock,
                       int totalBlocks,
                       int remainingMinutes,
                       const String& trackTitle);

void ui_training_update_remaining_minutes(int remainingMinutes);
void ui_training_stop();
void ui_set_firmware_version(const String& fw);
