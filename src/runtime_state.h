#pragma once
#include <Arduino.h>
#include "wifi_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

// A közös, RAM-ban élő "single source of truth" állapot.
// Ezt olvassa a UI és a Web, és ezt frissítik a periféria / háló / audio modulok.

typedef struct RuntimeAudioState {
  bool     headphone_inserted;
  bool     running;
  bool     paused;
  uint8_t  dac_output;          // pl. 20 = OUT1 (headphone)
  float    base_gain;           // 0..1
  uint8_t  vol_l_percent;       // 0..100
  uint8_t  vol_r_percent;       // 0..100
} RuntimeAudioState;

typedef struct RuntimeMqttState {
  bool     enabled;             // logika szerint kell-e MQTT-t használni
  bool     connected;
  bool     allow_cmds;
  int32_t  last_disconnect_reason;
  uint32_t last_change_ms;
} RuntimeMqttState;

typedef struct RuntimeUiState {
  bool     booting;             // boot képernyő aktív-e
  uint32_t boot_start_ms;
  uint32_t last_full_redraw_ms;
} RuntimeUiState;

typedef struct RuntimeState {
  WifiStatus        wifi;
  RuntimeMqttState  mqtt;
  RuntimeAudioState audio;
  RuntimeUiState    ui;
} RuntimeState;

// Globális állapot
extern RuntimeState g_rt;

// Init + getters/setters (thread-safe, olcsó)
void rt_init();
void rt_set_wifi(const WifiStatus* ws);
void rt_get_wifi(WifiStatus* out);

void rt_set_mqtt(bool enabled, bool connected, int32_t reason);
void rt_set_allow_cmds(bool allow_cmds);
void rt_get_mqtt(RuntimeMqttState* out);

void rt_set_audio_headphone(bool inserted);
void rt_set_audio_playback(bool running, bool paused, uint8_t dac_output, float base_gain);
void rt_set_audio_volume(uint8_t l_percent, uint8_t r_percent);
void rt_get_audio(RuntimeAudioState* out);

void rt_set_booting(bool booting);
bool rt_is_booting();

#ifdef __cplusplus
}
#endif
