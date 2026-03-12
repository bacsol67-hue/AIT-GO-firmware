#include <Arduino.h>
#include <M5Unified.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
// AsyncMqttClient ELTÁVOLÍTVA - AsyncTCP ütközés, MQTT késöbbi fejlesztés
#include <time.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

#include "ui.h"
#include "web.h"
#include "wifi_manager.h"
#include "protocol.h"
#include "audio.h"
#include "prompt_player.h"
#include "mqtt.h"
#include "state.h"
#include "audio_commands.h"
#include "time_mgr.h"
#include "i2c_bus.h"
#include "runtime_state.h"

AsyncWebServer   g_server(80);
// AsyncMqttClient g_mqttClient; -- ELTÁVOLÍTVA

QueueHandle_t    audioCommandQueue = nullptr;
TaskHandle_t     audioTaskHandle   = nullptr;

static void init_filesystem_and_ui() {
  bool fs_ok = LittleFS.begin(true);
  Serial.println(fs_ok ? "[FS] LittleFS mounted" : "[FS] LittleFS mount FAILED");
  ui_begin();
  ui_set_fs_ready(fs_ok);
  ui_set_state(UI_BOOTING);
}

void setup() {
  // WDT letiltása az IDLE taskok számára - az async_tcp monopolizálná a CPU-t
  // és az IDLE task nem tudná resetelni a WDT-t
  esp_task_wdt_deinit();

  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);

  delay(2000);
  Serial.println("\n[BOOT] AIT-GO-Core2 indul... (Serial OK)");
  Serial.printf("[BOOT] FW=%s  BUILD=%s %s\n",
                AITGO_FIRMWARE_VERSION, __DATE__, __TIME__);
  Serial.printf("[BOOT] Free heap at boot: %u bytes\n", ESP.getFreeHeap());

  esp_reset_reason_t rr = esp_reset_reason();
  Serial.printf("[BOOT] reset_reason=%d\n", (int)rr);

  rt_init();

  struct timeval tv;
  tv.tv_sec  = 0;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  Serial.println("[BOOT] RendszeridÅ' nullázva, NTP válaszra várunk.");

  init_filesystem_and_ui();

  state_begin();
  const DeviceConfig& devCfg = state_get_config();

  i2c_bus_init();
  spi_bus_lock_init();

  audio_setup();
  prompt_setup();
  audioCommandQueue = xQueueCreate(8, sizeof(AudioCommand));
  if (!audioCommandQueue) {
    Serial.println("[AUDIO] Hiba: audioCommandQueue nem jött létre!");
  }

  BaseType_t ok = xTaskCreatePinnedToCore(
      audioTask,
      "AudioTask",
      20480,
      (void*)audioCommandQueue,
      1,
      &audioTaskHandle,
      1
  );
  if (ok != pdPASS) {
    Serial.println("[AUDIO] Hiba: AudioTask indítás sikertelen!");
  }

  wifi_begin(devCfg);

  g_server.on("/ping", HTTP_GET, [](AsyncWebServerRequest* request){
    Serial.println("[WEB] GET /ping");
    request->send(200, "text/plain", "pong");
  });

  g_server.onNotFound([](AsyncWebServerRequest* request){
    Serial.printf("[WEB] 404 %s\n", request->url().c_str());
    request->send(404, "text/plain", "Not found");
  });

  web_begin(&g_server);
  mqtt_begin(devCfg);  // stub - nem csinál semmit

  timeMgr_begin();
  protocol_begin();

  WifiStatus ws = wifi_get_status();
  web_set_role(ws.role);
  mqtt_enable(ws.role == NETWORK_ROLE_CLIENT);
  mqtt_set_allow_cmds(ws.role == NETWORK_ROLE_CLIENT);

  Serial.println("[BOOT] setup() kész.");
}

void loop() {
  // WDT újrainicializálódik az Arduino framework setup() után - loop()-ban tiltjuk le végleg
  static bool wdt_disabled = false;
  if (!wdt_disabled) {
    esp_task_wdt_deinit();
    wdt_disabled = true;
    Serial.println("[BOOT] WDT letiltva (loop).");
  }

  const uint32_t now = millis();

  static uint32_t last_m5_update_ms = 0;
  static uint8_t  last_bright = 255;
  bool touched_raw = false;

  uint32_t update_interval;
  if (last_bright <= 30)                       update_interval = 50;
  else if (protocol_is_session_active())       update_interval = 100;
  else                                         update_interval = 80;

  if (now - last_m5_update_ms >= update_interval) {
    if (i2c_lock(5)) {
      M5.update();
      touched_raw = (M5.Touch.getCount() > 0);
      i2c_unlock();
    }
    last_m5_update_ms = now;
  }
  bool touched_ui  = ui_main_touch_poll();
  bool touched     = touched_raw || touched_ui;

  const DeviceConfig& cfg = state_get_config();

  static uint32_t last_user_ms = 0;
  if (last_user_ms == 0) last_user_ms = now;
  if (touched) last_user_ms = now;

  const bool training_active = protocol_is_session_active();

  static uint32_t       last_gate_check_ms = 0;
  static int            gate_wait_sec      = 0;
  static int            gate_next_blk      = 0;
  static ProtoStartGate gate               = PROTO_GATE_TIME_NOT_READY;

  if (!training_active && (now - last_gate_check_ms >= 1000UL)) {
    last_gate_check_ms = now;
    gate = protocol_check_start_gate(&gate_wait_sec, &gate_next_blk);
  }

  const bool waiting_mode = (!training_active) &&
      (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT || gate == PROTO_GATE_TIME_NOT_READY);

  const uint32_t idle_ms = (now >= last_user_ms) ? (now - last_user_ms) : 0;

  const uint8_t BRIGHT_NORMAL = 120;
  const uint8_t BRIGHT_DIM    = 30;

  uint8_t target_bright = BRIGHT_NORMAL;
  if (!training_active) {
    if (idle_ms > (waiting_mode ? 15000UL : 60000UL)) target_bright = BRIGHT_DIM;
  }
  if (audio_is_playing()) target_bright = BRIGHT_NORMAL;

  if (target_bright != last_bright) {
    if (i2c_lock(5)) { M5.Display.setBrightness(target_bright); i2c_unlock(); }
    last_bright = target_bright;
    Serial.printf("[PWR] Brightness -> %u\n", (unsigned)target_bright);
  }

  wifi_set_enabled(true, cfg);

  protocol_loop();
  wifi_loop(cfg);
  web_loop();
  mqtt_loop();

  static bool   lastConnected = false;
  static String lastIp;
  static int    lastRssi = -9999;

  WifiStatus ws = wifi_get_status();
  bool rssi_changed = (lastRssi == -9999) || (abs(ws.rssi_dbm - lastRssi) >= 4);
  if (ws.connected != lastConnected || ws.ip != lastIp || rssi_changed) {
    ui_update_network(ws.connected, ws.ip, ws.rssi_dbm);
    lastConnected = ws.connected; lastIp = ws.ip; lastRssi = ws.rssi_dbm;
  }

  static bool lastVisible = false;
  bool visible = ws.trainer_visible || ws.client_visible;
  if (visible != lastVisible) {
    ui_update_wifi_visibility(visible);
    lastVisible = visible;
  }

  static NetworkRole lastRole = NETWORK_ROLE_OFFLINE;
  if (ws.role != lastRole) {
    lastRole = ws.role;
    web_set_role(ws.role);
    mqtt_enable(ws.role == NETWORK_ROLE_CLIENT);
    mqtt_set_allow_cmds(ws.role == NETWORK_ROLE_CLIENT);
  }

  timeMgr_loop(ws.connected);

  static uint32_t last_batt_check = 0;
  const uint32_t batt_interval = protocol_is_session_active() ? 5000 : 2000;
  if (now - last_batt_check >= batt_interval) {
    last_batt_check = now;
    int level = -1; bool isCharging = false;
    if (i2c_lock(10)) {
      level = M5.Power.getBatteryLevel();
      isCharging = M5.Power.isCharging();
      i2c_unlock();
    }
    ui_update_battery(level, isCharging);
  }

  static String last_hhmm;
  static String last_ymd;
  String hhmm, ymd;
  timeMgr_formatNow(hhmm, ymd);
  if (hhmm != last_hhmm || ymd != last_ymd) {
    last_hhmm = hhmm;
    last_ymd  = ymd;
    ui_update_time(hhmm, ymd);
  }

  static bool   lastHp   = false;
  static int    lastBatt = -1000;
  static String lastName;

  bool hp = lastHp;
  if (!training_active) {
    hp = audio_headphone_cached();
  }
  int    batt = -1;
  String name = hp ? "wired" : "";

  if (hp != lastHp || batt != lastBatt || name != lastName) {
    ui_update_bt(hp, name, batt);
    lastHp = hp; lastBatt = batt; lastName = name;
  }

  static bool lastMqttConn = false;
  static bool lastMqttAct  = false;

  bool mqttConn = mqtt_is_connected();
  bool mqttAct  = mqtt_had_recent_activity(30000);

  if (mqttConn != lastMqttConn || mqttAct != lastMqttAct) {
    ui_update_mqtt(mqttConn, mqttAct);
    lastMqttConn = mqttConn; lastMqttAct = mqttAct;
  }

  static uint32_t last_ui = 0;
  const uint32_t ui_interval = (protocol_is_session_active()) ? 150 : 120;
  if (now - last_ui >= ui_interval) {
    if (spi_bus_lock(8)) {
      ui_loop();
      spi_bus_unlock();
    }
    last_ui = now;
  }

  delay((!training_active && last_bright <= 30) ? 10 : 1);
}
