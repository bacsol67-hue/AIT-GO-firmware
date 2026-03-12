#include <Arduino.h>

#include "runtime_state.h"
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

RuntimeState g_rt;

static portMUX_TYPE s_rt_mux = portMUX_INITIALIZER_UNLOCKED;

static inline void lock()   { portENTER_CRITICAL(&s_rt_mux); }
static inline void unlock() { portEXIT_CRITICAL(&s_rt_mux);  }

void rt_init() {
  lock();
  memset(&g_rt, 0, sizeof(g_rt));
  g_rt.wifi.connected = false;
  g_rt.wifi.rssi_dbm = -127;
  g_rt.mqtt.enabled = false;
  g_rt.mqtt.connected = false;
  g_rt.mqtt.allow_cmds = false;
  g_rt.mqtt.last_disconnect_reason = 0;
  g_rt.mqtt.last_change_ms = 0;
  g_rt.audio.headphone_inserted = false;
  g_rt.audio.running = false;
  g_rt.audio.paused = false;
  g_rt.audio.dac_output = 0;
  g_rt.audio.base_gain = 0.0f;
  g_rt.audio.vol_l_percent = 0;
  g_rt.audio.vol_r_percent = 0;
  g_rt.ui.booting = true;
  g_rt.ui.boot_start_ms = millis();
  g_rt.ui.last_full_redraw_ms = 0;
  unlock();
}

void rt_set_wifi(const WifiStatus* ws) {
  if (!ws) return;
  lock();
  g_rt.wifi = *ws;
  unlock();
}

void rt_get_wifi(WifiStatus* out) {
  if (!out) return;
  lock();
  *out = g_rt.wifi;
  unlock();
}

void rt_set_mqtt(bool enabled, bool connected, int32_t reason) {
  lock();
  g_rt.mqtt.enabled = enabled;
  if (g_rt.mqtt.connected != connected) {
    g_rt.mqtt.connected = connected;
    g_rt.mqtt.last_change_ms = millis();
  }
  g_rt.mqtt.last_disconnect_reason = reason;
  unlock();
}

void rt_set_allow_cmds(bool allow_cmds) {
  lock();
  g_rt.mqtt.allow_cmds = allow_cmds;
  unlock();
}


void rt_get_mqtt(RuntimeMqttState* out) {
  if (!out) return;
  lock();
  *out = g_rt.mqtt;
  unlock();
}

void rt_set_audio_headphone(bool inserted) {
  lock();
  g_rt.audio.headphone_inserted = inserted;
  unlock();
}

void rt_set_audio_playback(bool running, bool paused, uint8_t dac_output, float base_gain) {
  lock();
  g_rt.audio.running = running;
  g_rt.audio.paused = paused;
  g_rt.audio.dac_output = dac_output;
  g_rt.audio.base_gain = base_gain;
  unlock();
}

void rt_set_audio_volume(uint8_t l_percent, uint8_t r_percent) {
  lock();
  g_rt.audio.vol_l_percent = l_percent;
  g_rt.audio.vol_r_percent = r_percent;
  unlock();
}

void rt_get_audio(RuntimeAudioState* out) {
  if (!out) return;
  lock();
  *out = g_rt.audio;
  unlock();
}

void rt_set_booting(bool booting) {
  lock();
  g_rt.ui.booting = booting;
  if (booting) g_rt.ui.boot_start_ms = millis();
  unlock();
}

bool rt_is_booting() {
  bool v;
  lock();
  v = g_rt.ui.booting;
  unlock();
  return v;
}