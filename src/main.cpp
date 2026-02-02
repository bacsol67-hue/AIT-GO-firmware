#include <Arduino.h>
#include <M5Unified.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <AsyncMqttClient.h>
#include <time.h>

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

// Shown on the boot screen. Override via build_flags:
//   -DAITGO_FIRMWARE_VERSION=\"v3.2-...\"
#ifndef AITGO_FIRMWARE_VERSION
#define AITGO_FIRMWARE_VERSION "v0.0.0"
#endif

AsyncWebServer   g_server(80);
AsyncMqttClient  g_mqttClient;

QueueHandle_t    audioCommandQueue = nullptr;
TaskHandle_t     audioTaskHandle   = nullptr;

static void init_filesystem_and_ui() {
  bool fs_ok = LittleFS.begin(true);
  Serial.println(fs_ok ? "[FS] LittleFS mounted" : "[FS] LittleFS mount FAILED");
  ui_set_firmware_version(String(AITGO_FIRMWARE_VERSION));
  ui_begin();
  ui_set_fs_ready(fs_ok);
  ui_set_state(UI_BOOTING);
}

void setup() {
  // KIVETTÜK: Serial.begin(115200);  <-- Ezt töröld vagy kommenteld ki!
  // Helyette bízzuk az M5-re, és adjunk neki időt.

  auto cfg = M5.config();
  cfg.serial_baudrate = 115200; // Biztosítjuk, hogy 115200 legyen
  // cfg.sync_system_time = false; // Ezt már tudjuk, hogy nem kell/nem jó ide
  
  M5.begin(cfg);

  // Adjunk 2 másodpercet, hogy a Soros Monitor "elkapja" a fonalat
  delay(2000); 
  Serial.println("\n[BOOT] AIT-GO-Core2 indul... (Serial OK)");

  // Rendszeridő nullázása (a trükk, amit megbeszéltünk)
  struct timeval tv;
  tv.tv_sec  = 0;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  Serial.println("[BOOT] Rendszeridő nullázva, NTP válaszra várunk.");

  init_filesystem_and_ui();

  state_begin();
  const DeviceConfig& devCfg = state_get_config();

   audio_setup();
  // Prompt lejátszó (M5.Speaker + speaker amp vezérlés)
  prompt_setup();
  audioCommandQueue = xQueueCreate(8, sizeof(AudioCommand));
  if (!audioCommandQueue) {
    Serial.println("[AUDIO] Hiba: audioCommandQueue nem jött létre!");
  }

  // *** FONTOS VÁLTOZÁS ***
  // AudioTask → CORE0, közepes prioritással (4), hogy az async_tcp (CPU1) ne éhezzen ki.
  // A nagy SD puffer miatt az audio így is stabil marad.
  BaseType_t ok = xTaskCreatePinnedToCore(
      audioTask,
      "AudioTask",
      12288,
      (void*)audioCommandQueue,
      4,              // audio prioritás (stabil, de ne éheztesse a hálózati taskokat)
      &audioTaskHandle,
      0               // CORE0
  );
  if (ok != pdPASS) {
    Serial.println("[AUDIO] Hiba: AudioTask indítás sikertelen!");
  }


 wifi_begin(devCfg);
  web_begin(&g_server);
  mqtt_begin(&g_mqttClient, devCfg);

  timeMgr_begin();

  // Protokoll állapotgép + UI állapot inicializálása (→ UI_IDLE)
  protocol_begin();

  // Kezdeti szerep → MQTT: TRAINER-en is kapcsolódunk (narancs ikon),
  // de parancsok csak CLIENT módban (read-only TRAINER-ben)
  WifiStatus ws = wifi_get_status();
  web_set_role(ws.role);
  mqtt_enable(ws.role != NETWORK_ROLE_OFFLINE);
  mqtt_set_allow_cmds(ws.role == NETWORK_ROLE_CLIENT);

  Serial.println("[BOOT] setup() kész.");
}

void loop() {
  M5.update();

  // Touch activity must be detected even if UI is in a state where it ignores taps.
  // Otherwise power-save can dim the display even though the user touched the screen.
  bool touched_raw = (M5.Touch.getCount() > 0);
  bool touched_ui  = ui_main_touch_poll();
  bool touched     = touched_raw || touched_ui;

  // --- JAVÍTÁS: Létrehozzuk a 'now'-t rögtön az elején! ---
  uint32_t now = millis();
  // -------------------------------------------------------

  const DeviceConfig& cfg = state_get_config();

  // ---------------------------------------------------------------------------
  // Power save (V3.0): háttérvilágítás + WiFi rádió automatikus takarék
  // - tréning közben: normál fényerő, WiFi változatlan
  // - várakozás/idle: idővel dim -> off, és WiFi lekapcsolás (scan megspórolása)
  // ---------------------------------------------------------------------------
  static uint32_t last_user_ms = 0;
  if (last_user_ms == 0) last_user_ms = now;
  if (touched) last_user_ms = now;

  const bool training_active = protocol_is_session_active();

  // NOTE: protocol_check_start_gate() can touch I2C (headphone detect + codec),
  // so NEVER call it while music is playing (it can cause audible crackle).
  static uint32_t       last_gate_check_ms = 0;
  static int            gate_wait_sec      = 0;
  static int            gate_next_blk      = 0;
  static ProtoStartGate gate               = PROTO_GATE_TIME_NOT_READY;

  if (!training_active && (now - last_gate_check_ms >= 1000UL)) { // 1 Hz is enough when idle
    last_gate_check_ms = now;
    gate = protocol_check_start_gate(&gate_wait_sec, &gate_next_blk);
  }

  const bool waiting_mode = (!training_active) &&
      (gate == PROTO_GATE_WAIT_3H || gate == PROTO_GATE_DAILY_LIMIT || gate == PROTO_GATE_TIME_NOT_READY);

  const uint32_t idle_ms = (now >= last_user_ms) ? (now - last_user_ms) : 0;

  // Brightness levels (0..255). Never turn fully off; dim to ~25% instead.
  const uint8_t BRIGHT_NORMAL = 120;
  const uint8_t BRIGHT_DIM    = 30;

  uint8_t target_bright = BRIGHT_NORMAL;
  if (!training_active) {
    if (idle_ms > (waiting_mode ? 15000UL : 60000UL)) target_bright = BRIGHT_DIM;
  }

  static uint8_t last_bright = 255;
  if (target_bright != last_bright) {
    M5.Display.setBrightness(target_bright);
    last_bright = target_bright;
    Serial.printf("[PWR] Brightness -> %u\n", (unsigned)target_bright);
  }

  // WiFi stays enabled (web UI must remain reachable even in power-save).
  wifi_set_enabled(true, cfg);


  protocol_loop();
  wifi_loop(cfg);
  web_loop();
  mqtt_loop();

  // --- Hálózat → UI: változásra / érdemi RSSI-re frissítünk ---
  static bool   lastConnected = false;
  static String lastIp;
  static int    lastRssi = -9999;

  WifiStatus ws = wifi_get_status();
  bool rssi_changed = (lastRssi == -9999) || (abs(ws.rssi_dbm - lastRssi) >= 4);
  if (ws.connected != lastConnected || ws.ip != lastIp || rssi_changed) {
    ui_update_network(ws.connected, ws.ip, ws.rssi_dbm);
    lastConnected = ws.connected; lastIp = ws.ip; lastRssi = ws.rssi_dbm;
  }

  // Cél SSID láthatóság (scan eredmény) → csak így rajzoljuk a WiFi ikont, ha tényleg elérhető.
  static bool lastVisible = false;
  bool visible = ws.trainer_visible || ws.client_visible;
  if (visible != lastVisible) {
    ui_update_wifi_visibility(visible);
    lastVisible = visible;
  }


  // Szerep változás → web + MQTT mód
  static NetworkRole lastRole = NETWORK_ROLE_OFFLINE;
  if (ws.role != lastRole) {
    lastRole = ws.role;
    web_set_role(ws.role);
    mqtt_enable(ws.role != NETWORK_ROLE_OFFLINE);
    mqtt_set_allow_cmds(ws.role == NETWORK_ROLE_CLIENT);
  }

  // --- Időkezelés: RTC + NTP, kijelzés Budapesti idő szerint ---
  timeMgr_loop(ws.connected);

  // --- AKKUMULÁTOR KEZELÉS ---
  static uint32_t last_batt_check = 0;
  // Itt már működni fog, mert a 'now' fent deklarálva van:
  if (now - last_batt_check >= 1000) { // 1 másodpercenként frissítünk
    last_batt_check = now;
    
    // M5Unified beépített függvényei:
    int level = M5.Power.getBatteryLevel();
    bool isCharging = M5.Power.isCharging();
    
    // Frissítjük az UI-t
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

  // --- Fejhallgató ikon (V3: csak vezetékes jack) ---
  static bool   lastHp   = false;
  static int    lastBatt = -1000;
  static String lastName;

  // Headphone detect reads codec over I2C. Avoid polling while training is active (can cause crackle).
  bool hp = lastHp;
  if (!training_active) {
    hp = audio_headphone_inserted();
  }
  int    batt = -1;
  String name = hp ? "wired" : "";

  if (hp != lastHp || batt != lastBatt || name != lastName) {
    ui_update_bt(hp, name, batt);
    lastHp = hp; lastBatt = batt; lastName = name;
  }

  // --- MQTT ikon: fehér (off), narancs (connected), zöld (friss aktivitás) ---
  static bool lastMqttConn = false;
  static bool lastMqttAct  = false;

  bool mqttConn = mqtt_is_connected();
  bool mqttAct  = mqtt_had_recent_activity(30000); // 30s

  if (mqttConn != lastMqttConn || mqttAct != lastMqttAct) {
    ui_update_mqtt(mqttConn, mqttAct);
    lastMqttConn = mqttConn; lastMqttAct = mqttAct;
  }

  // UI loop (topbar sprite miatt sima)
  static uint32_t last_ui = 0;
  // Itt töröltem a 'uint32_t now = millis();' sort, mert már fent van!
  if (now - last_ui >= 120) {  // ~8 Hz
    ui_loop();
    last_ui = now;
  }

  // If the screen is off, we can sleep a bit more without hurting UX (touch wakes next tick).
  delay((!training_active && last_bright <= 30) ? 10 : 1);
}
