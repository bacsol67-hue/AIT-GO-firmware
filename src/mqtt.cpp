// mqtt.cpp
#include "mqtt.h"
#include <WiFi.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <time.h>

static AsyncMqttClient* g_client          = nullptr;
static DeviceConfig     g_cfg;
static bool             g_enabled         = false;
static TimerHandle_t    g_reconnect_timer = nullptr;

// Heartbeat időzítés
static unsigned long    g_lastHeartbeatMs = 0;
static const unsigned long HEARTBEAT_MS   = 300000UL; // 5 perc

// Parancs engedélyezés / aktivitás követés
static bool             g_allow_cmds      = false;
static unsigned long    g_lastActivityMs  = 0;        // bármilyen RX/TX MQTT aktivitás

// előre deklarációk
static void mqtt_connect();
static void mqtt_timer_cb(TimerHandle_t xTimer);
static void onMqttConnect(bool sessionPresent);
static void onMqttDisconnect(AsyncMqttClientDisconnectReason reason);
static void onMqttMessage(char* topic, char* payload,
                          AsyncMqttClientMessageProperties properties,
                          size_t len, size_t index, size_t total);
static void publish_json(const String& topic, const String& payload);
static String buildHeartbeatJson();

static void touch_activity() {
    g_lastActivityMs = millis();
}

static void mqtt_connect() {
    if (!g_enabled)                return;
    if (!g_client)                 return;
    if (!WiFi.isConnected())       return;
    if (g_client->connected())     return;

    Serial.println("[MQTT] connectToMqtt()");
    g_client->connect();
}

static void mqtt_timer_cb(TimerHandle_t xTimer) {
    (void)xTimer;
    mqtt_connect();
}

static void onMqttConnect(bool sessionPresent) {
    Serial.printf("[MQTT] Connected. sessionPresent=%d\n", sessionPresent ? 1 : 0);

    // Feliratkozás a parancs csatornára
    String cmdTopic = g_cfg.mqtt_base + "/cmd/#";
    g_client->subscribe(cmdTopic.c_str(), 0);

    // Azonnali heartbeat a következő loop-ban
    g_lastHeartbeatMs = 0;
    touch_activity();
}

static void onMqttDisconnect(AsyncMqttClientDisconnectReason reason) {
    Serial.printf("[MQTT] Disconnected reason=%d\n", (int)reason);

    if (g_enabled && WiFi.isConnected()) {
        // próbálkozzunk újra 2 mp múlva
        if (g_reconnect_timer) {
            xTimerChangePeriod(g_reconnect_timer, pdMS_TO_TICKS(2000), 0);
            xTimerStart(g_reconnect_timer, 0);
        }
    }
}

static void onMqttMessage(char* topic, char* payload,
                          AsyncMqttClientMessageProperties properties,
                          size_t len, size_t index, size_t total) {
    (void)properties;
    (void)index;
    (void)total;

    touch_activity();

    Serial.printf("[MQTT] Message topic=%s len=%u\n", topic, (unsigned)len);

    if (!g_allow_cmds) {
        Serial.println("[MQTT] Bejövő parancs elutasítva (allow_cmds=FALSE).");
        return;
    }

    String body;
    body.reserve(len+1);
    for (size_t i = 0; i < len; ++i) body += (char)payload[i];
    Serial.printf("[MQTT] Payload: %s\n", body.c_str());

    // TODO: JSON parse + parancs dispatch (set_volume / toggle_notch / stb.)
}

static void publish_json(const String& topic, const String& payload) {
    if (!g_client) return;
    if (!g_client->connected()) return;
    g_client->publish(topic.c_str(), 0, true, payload.c_str());
    touch_activity();
}

// nagyon minimál heartbeat – időbélyeg
static String buildHeartbeatJson() {
    DynamicJsonDocument doc(256);
    doc["ts"] = (uint32_t)time(nullptr);
    String out;
    serializeJson(doc, out);
    return out;
}

// PUBLIC API
void mqtt_begin(AsyncMqttClient* client, const DeviceConfig& cfg) {
    g_client = client;
    g_cfg    = cfg;

    if (!g_client) {
        Serial.println("[MQTT] mqtt_begin() null pointer!");
        return;
    }

    // broker cím/port/user/pass beállítása
    g_client->setServer(cfg.mqtt_host.c_str(),
                        cfg.mqtt_port ? cfg.mqtt_port : 1883);

    if (cfg.mqtt_user.length()) {
        g_client->setCredentials(cfg.mqtt_user.c_str(),
                                 cfg.mqtt_pass.c_str());
    }

    // callbackek
    g_client->onConnect(onMqttConnect);
    g_client->onDisconnect(onMqttDisconnect);
    g_client->onMessage(onMqttMessage);

    // reconnect timer
    if (!g_reconnect_timer) {
        g_reconnect_timer = xTimerCreate(
            "mqtt_recon",
            pdMS_TO_TICKS(2000),
            pdFALSE,
            nullptr,
            mqtt_timer_cb
        );
    }

    Serial.println("[MQTT] mqtt_begin() kész.");
}

void mqtt_enable(bool enabled) {
    g_enabled = enabled;

    if (!g_client) return;

    if (enabled) {
        mqtt_connect();
    } else {
        if (g_client->connected()) {
            g_client->disconnect();
        }
    }
}

void mqtt_loop() {
    if (!g_enabled)             return;
    if (!g_client)              return;
    if (!g_client->connected()) return;

    unsigned long now = millis();
    if (now - g_lastHeartbeatMs > HEARTBEAT_MS) {
        g_lastHeartbeatMs = now;

        String topic   = g_cfg.mqtt_base + "/status/heartbeat";
        String payload = buildHeartbeatJson();
        publish_json(topic, payload);
    }
}

// publikus eseményküldés (pl. blokk_start, blokk_end)
void mqtt_publish_event(const String& eventJson) {
    if (!g_client)              return;
    if (!g_client->connected()) return;

    String topic = g_cfg.mqtt_base + "/event";
    publish_json(topic, eventJson);
}

// ===== KIEGÉSZÍTŐ FUNKCIÓK (linker hibák miatt) =====

void mqtt_set_allow_cmds(bool allow_cmds) {
    g_allow_cmds = allow_cmds;
    Serial.printf("[MQTT] allow_cmds=%s\n", g_allow_cmds ? "TRUE" : "FALSE");
}

bool mqtt_is_connected() {
    return (g_client && g_client->connected());
}

bool mqtt_had_recent_activity(unsigned int window_ms) {
    if (window_ms == 0) return false;
    const unsigned long now = millis();
    // millis() túlcsordulás-biztos összehasonlítás
    return (now - g_lastActivityMs) <= (unsigned long)window_ms;
}
