#include <Arduino.h>
#include <M5Unified.h>
#include <Wire.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <AsyncMqttClient.h>
#include <time.h>

#include "ui.h"
#include "web.h"
#include "wifi_manager.h"
#include "protocol.h"
#include "audio.h"
#include "mqtt.h"
#include "state.h"
#include "audio_commands.h"
#include "time_mgr.h"
#include "storage.h"

AsyncWebServer   g_server(80);
AsyncMqttClient  g_mqttClient;

QueueHandle_t    audioCommandQueue = nullptr;
TaskHandle_t     audioTaskHandle   = nullptr;

static void init_filesystem_and_ui() {
  bool fs_ok = LittleFS.begin(true);
  Serial.println(fs_ok ? "[FS] LittleFS mounted" : "[FS] LittleFS mount FAILED");
  ui_begin();
  ui_set_fs_ready(fs_ok);
  ui_set_state(UI_BOOTING);
}

static void i2c_scan_wire1() {
  Serial.println("[I2C] Wire1 scan:");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; ++addr) {
    Wire1.beginTransmission(addr);
    if (Wire1.endTransmission() == 0) {
      Serial.printf("  - 0x%02X\n", addr);
      ++found;
    }
  }
  if (!found) Serial.println("  (no devices)  <-- I2C bus/pin gond");
}

void setup() {
  // KIVETTÜK: Serial.begin(115200);  <-- Ezt töröld vagy kommenteld ki!
  // Helyette bízzuk az M5-re, és adjunk neki időt.

  auto cfg = M5.config();
  cfg.serial_baudrate = 115200; // Biztosítjuk, hogy 115200 legyen
  // cfg.sync_system_time = false; // Ezt már tudjuk, hogy nem kell/nem jó ide

  // FONTOS: ne indítsuk el az M5.Speaker-t, mert az korán lefoglalja az I2S0-t
  // és ütközik a zene/prompt lejátszáshoz használt ESP8266Audio (AudioOutputI2S)
  // pipeline-nal. A hangszórót (AMP) mi vezéreljük az AXP-on keresztül (audio.cpp).
  cfg.internal_spk = false;
  
  M5.begin(cfg);

  // Adjunk 2 másodpercet, hogy a Soros Monitor "elkapja" a fonalat
  delay(2000); 
  Serial.println("\n[BOOT] AIT-GO-Core2 indul... (Serial OK)");

  // I2C (Core2 belső busz): Core2-n az "internal" perifériák jellemzően Wire1-en
  // lógnak (GPIO21/22). Ha ez nincs inicializálva, a Wire.cpp NULL TX puffer
  // hibákat dob, és az ES8388/AXP/Jack-detekció elhasal.
  bool i2c_ok = Wire1.begin(21, 22, 100000);
  if (i2c_ok) Wire1.setClock(100000);
  Serial.printf("[I2C] Wire1.begin(SDA=21,SCL=22) %s\n", i2c_ok ? "OK" : "FAIL");
  if (i2c_ok) i2c_scan_wire1();

  // M5Unified migrációs doksi alapján: ha a Power chipet/batteryt használjuk,
  // érdemes külön meghívni. (Ez is I2C-t használ.)
  M5.Power.begin();

  // Rendszeridő nullázása (a trükk, amit megbeszéltünk)
  struct timeval tv;
  tv.tv_sec  = 0;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  Serial.println("[BOOT] Rendszeridő nullázva, NTP válaszra várunk.");

  init_filesystem_and_ui();

  state_begin();
  const DeviceConfig& devCfg = state_get_config();

  // SD kártya mount (hogy a /musics elérhető legyen a UI/PROTO számára is)
  storage_sd_begin();

  audio_setup();
  audioCommandQueue = xQueueCreate(8, sizeof(AudioCommand));
  if (!audioCommandQueue) {
    Serial.println("[AUDIO] Hiba: audioCommandQueue nem jött létre!");
  }
  audio_start_core0_task(devCfg);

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
  ui_main_touch_poll();
  
  // --- JAVÍTÁS: Létrehozzuk a 'now'-t rögtön az elején! ---
  uint32_t now = millis();
  // -------------------------------------------------------

  const DeviceConfig& cfg = state_get_config();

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

  // --- Fejhallgató ikon (BT vagy bedugott jack) ---
  static bool   lastHp   = false;
  static int    lastBatt = -1000;
  static String lastName;

  bool bt      = audio_is_bt_connected();
  bool wiredOk = audio_has_wired_output();
  bool hp      = (bt || wiredOk);

  int    batt = audio_get_headphone_battery();
  String name = audio_get_bt_connected_name();
  if (name.isEmpty() && wiredOk) name = "wired";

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

  delay(1);
}