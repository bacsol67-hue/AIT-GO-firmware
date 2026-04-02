#include <Arduino.h>
#include <M5Unified.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <AsyncMqttClient.h>
#include <time.h>

#include "audio.h"
#include "audio_commands.h"
#include "haptics.h"
#include "mqtt.h"
#include "prompt_player.h"
#include "protocol.h"
#include "state.h"
#include "time_mgr.h"
#include "ui.h"
#include "web.h"
#include "wifi_manager.h"

AsyncWebServer  g_server(80);
AsyncMqttClient g_mqttClient;

QueueHandle_t audioCommandQueue = nullptr;
TaskHandle_t  audioTaskHandle   = nullptr;

// Mount LittleFS first so the UI can safely access fonts, icons, and PNG assets.
static void init_filesystem_and_ui() {
  const bool fs_ok = LittleFS.begin(true);
  Serial.println(fs_ok ? "[FS] LittleFS mounted" : "[FS] LittleFS mount FAILED");

  ui_begin();
  ui_set_fs_ready(fs_ok);
  ui_set_state(UI_BOOTING);
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);

  // Give the serial monitor time to attach after reset/upload.
  delay(2000);
  Serial.println("\n[BOOT] AIT-GO-Core2 starting... (Serial OK)");

  // Start from a known invalid system time until RTC/NTP provides a valid value.
  struct timeval tv{};
  settimeofday(&tv, nullptr);
  Serial.println("[BOOT] System time cleared, waiting for RTC/NTP sync.");

  init_filesystem_and_ui();

  state_begin();
  const DeviceConfig& devCfg = state_get_config();

  audio_setup();
  haptics_begin();
  prompt_setup();

  audioCommandQueue = xQueueCreate(8, sizeof(AudioCommand));
  if (!audioCommandQueue) {
    Serial.println("[AUDIO] Error: audioCommandQueue creation failed.");
  }

  // Run the audio task on Core0 to keep the real-time pipeline separated from
  // UI, web, Wi-Fi, and MQTT work on Core1.
  // A2 – AudioTask stack optimalizálás
  // Állapot: DONE (measured stable value)
  // Véglegesített érték: 24576
  // Megjegyzés: 77728 mellett I2S DMA buffer allocation hiba lépett fel, ezért a dokumentált célérték helyett a mért stabil érték került elfogadásra.
  
  BaseType_t ok = xTaskCreatePinnedToCore(
    audioTask,
    "AudioTask",
    24576,
    (void*)audioCommandQueue,
    4,
    &audioTaskHandle,
    0);
if (ok != pdPASS) {
  Serial.println("[AUDIO] Error: AudioTask start failed.");
}

  wifi_begin(devCfg);
  web_begin(&g_server);
  mqtt_begin(&g_mqttClient, devCfg);
  timeMgr_begin();

  // Initialize protocol logic after storage, audio, and UI are ready.
  protocol_begin();

  // Initial role-dependent service state.
  WifiStatus ws = wifi_get_status();
  web_set_role(ws.role);
  mqtt_enable(ws.role != NETWORK_ROLE_OFFLINE);
  mqtt_set_allow_cmds(ws.role == NETWORK_ROLE_CLIENT);

  Serial.println("[BOOT] setup() complete.");
}

void loop() {
  M5.update();

  // Count raw touch activity even if the UI state ignores the gesture.
  // This prevents unnecessary dimming while the user is interacting.
  const bool touched_raw = (M5.Touch.getCount() > 0);
  const bool touched_ui  = ui_main_touch_poll();
  const bool touched     = touched_raw || touched_ui;

  const uint32_t now = millis();
  const DeviceConfig& cfg = state_get_config();

  // ---------------------------------------------------------------------------
  // Power-save handling
  // - During training: keep normal brightness.
  // - While idle or waiting: dim after inactivity.
  // Wi-Fi remains enabled so the trainer web UI stays reachable.
  // ---------------------------------------------------------------------------
  static uint32_t last_user_ms = 0;
  if (last_user_ms == 0) last_user_ms = now;
  if (touched) last_user_ms = now;

  const bool training_active = protocol_is_session_active();
  const bool audio_running   = audio_is_running();

  // protocol_check_start_gate() may touch I2C (codec / headphone detect), so
  // do not poll it while any audio playback is active.
  static uint32_t       last_gate_check_ms = 0;
  static int            gate_wait_sec      = 0;
  static int            gate_next_blk      = 0;
  static ProtoStartGate gate               = PROTO_GATE_TIME_NOT_READY;

  if (!training_active && !audio_running && (now - last_gate_check_ms >= 1000UL)) {
    last_gate_check_ms = now;
    gate = protocol_check_start_gate(&gate_wait_sec, &gate_next_blk);
  }

  const bool waiting_mode = (!training_active) &&
      (gate == PROTO_GATE_WAIT_3H ||
       gate == PROTO_GATE_DAILY_LIMIT ||
       gate == PROTO_GATE_TIME_NOT_READY);

  const uint32_t idle_ms = (now >= last_user_ms) ? (now - last_user_ms) : 0;

  constexpr uint8_t BRIGHT_NORMAL = 120;
  constexpr uint8_t BRIGHT_DIM    = 30;

  uint8_t target_bright = BRIGHT_NORMAL;
  if (!training_active && !audio_running && idle_ms > (waiting_mode ? 15000UL : 60000UL)) {
    target_bright = BRIGHT_DIM;
  }

  static uint8_t last_bright = 255;
  if (target_bright != last_bright) {
    M5.Display.setBrightness(target_bright);
    last_bright = target_bright;
    Serial.printf("[PWR] Brightness -> %u\n", (unsigned)target_bright);
  }

  wifi_set_enabled(true, cfg);

  protocol_loop();
  wifi_loop(cfg);
  web_loop();
  mqtt_loop();

  // Refresh network-related UI state only when something meaningfully changes.
  static bool   lastConnected = false;
  static String lastIp;
  static int    lastRssi = -9999;

  WifiStatus ws = wifi_get_status();
  const bool rssi_changed = (lastRssi == -9999) || (abs(ws.rssi_dbm - lastRssi) >= 4);
  if (ws.connected != lastConnected || ws.ip != lastIp || rssi_changed) {
    ui_update_network(ws.connected, ws.ip, ws.rssi_dbm);
    lastConnected = ws.connected;
    lastIp        = ws.ip;
    lastRssi      = ws.rssi_dbm;
  }

  // Draw the Wi-Fi icon based on actual visibility of the target SSID.
  static bool lastVisible = false;
  const bool visible = ws.trainer_visible || ws.client_visible;
  if (visible != lastVisible) {
    ui_update_wifi_visibility(visible);
    lastVisible = visible;
  }

  // Apply role-dependent service behavior when the effective network role changes.
  static NetworkRole lastRole = NETWORK_ROLE_OFFLINE;
  if (ws.role != lastRole) {
    lastRole = ws.role;
    web_set_role(ws.role);
    mqtt_enable(ws.role != NETWORK_ROLE_OFFLINE);
    mqtt_set_allow_cmds(ws.role == NETWORK_ROLE_CLIENT);
  }

  timeMgr_loop(ws.connected);

  // Battery state is lightweight enough to refresh once per second.
  static uint32_t last_batt_check = 0;
  if (now - last_batt_check >= 1000UL) {
    last_batt_check = now;
    const int  level      = M5.Power.getBatteryLevel();
    const bool isCharging = M5.Power.isCharging();
    ui_update_battery(level, isCharging);
  }

  static String last_hhmm;
  static String last_ymd;
  String hhmm;
  String ymd;
  timeMgr_formatNow(hhmm, ymd);
  if (hhmm != last_hhmm || ymd != last_ymd) {
    last_hhmm = hhmm;
    last_ymd  = ymd;
    ui_update_time(hhmm, ymd);
  }

  // Headphone detect goes through the codec on I2C. Avoid polling it during
  // playback to prevent audible artifacts.
  static bool   lastHp   = false;
  static int    lastBatt = -1000;
  static String lastName;

  bool hp = lastHp;
  if (!training_active && !audio_running) {
    hp = audio_headphone_inserted();
  }
  const int    batt = -1;
  const String name = hp ? "wired" : "";

  if (hp != lastHp || batt != lastBatt || name != lastName) {
    ui_update_bt(hp, name, batt);
    lastHp   = hp;
    lastBatt = batt;
    lastName = name;
  }

  // MQTT icon state:
  // - white: disconnected
  // - orange: connected
  // - green: recent activity
  static bool lastMqttConn = false;
  static bool lastMqttAct  = false;

  const bool mqttConn = mqtt_is_connected();
  const bool mqttAct  = mqtt_had_recent_activity(30000);
  if (mqttConn != lastMqttConn || mqttAct != lastMqttAct) {
    ui_update_mqtt(mqttConn, mqttAct);
    lastMqttConn = mqttConn;
    lastMqttAct  = mqttAct;
  }

  // UI redraw loop. A lower refresh rate is sufficient because the top bar uses
  // cached drawing and the remaining UI is event/timer driven.
  static uint32_t last_ui = 0;
  if (now - last_ui >= 120UL) {
    ui_loop();
    last_ui = now;
  }

  // When dimmed and idle, a slightly longer delay reduces CPU load without
  // noticeably affecting responsiveness.
  delay((!training_active && last_bright <= BRIGHT_DIM) ? 10 : 1);
}
