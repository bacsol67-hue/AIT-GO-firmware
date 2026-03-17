#include "mqtt.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <time.h>

// Module state
static AsyncMqttClient* g_client = nullptr;
static DeviceConfig g_cfg;
static bool g_enabled = false;
static bool g_allow_cmds = false;
static TimerHandle_t g_reconnect_timer = nullptr;

// Activity and heartbeat tracking
static unsigned long g_last_heartbeat_ms = 0;
static unsigned long g_last_activity_ms = 0;
static constexpr unsigned long HEARTBEAT_MS = 300000UL;  // 5 minutes
static constexpr unsigned long RECONNECT_MS = 2000UL;

// Forward declarations
static void mqtt_connect();
static void mqtt_timer_cb(TimerHandle_t xTimer);
static void on_mqtt_connect(bool sessionPresent);
static void on_mqtt_disconnect(AsyncMqttClientDisconnectReason reason);
static void on_mqtt_message(char* topic,
                            char* payload,
                            AsyncMqttClientMessageProperties properties,
                            size_t len,
                            size_t index,
                            size_t total);
static void publish_json(const String& topic, const String& payload);
static String build_heartbeat_json();
static void touch_activity();

// Internal helpers
static void touch_activity() {
    g_last_activity_ms = millis();
}

static void mqtt_connect() {
    if (!g_enabled) {
        return;
    }
    if (!g_client) {
        return;
    }
    if (!WiFi.isConnected()) {
        return;
    }
    if (g_client->connected()) {
        return;
    }

    Serial.println("[MQTT] connect()");
    g_client->connect();
}

static void mqtt_timer_cb(TimerHandle_t xTimer) {
    (void)xTimer;
    mqtt_connect();
}

static void on_mqtt_connect(bool sessionPresent) {
    Serial.printf("[MQTT] Connected. sessionPresent=%d\n",
                  sessionPresent ? 1 : 0);

    // Subscribe to the command subtree after the connection is up.
    String cmd_topic = g_cfg.mqtt_base + "/cmd/#";
    g_client->subscribe(cmd_topic.c_str(), 0);

    // Force an immediate heartbeat on the next mqtt_loop() call.
    g_last_heartbeat_ms = 0;
    touch_activity();
}

static void on_mqtt_disconnect(AsyncMqttClientDisconnectReason reason) {
    Serial.printf("[MQTT] Disconnected. reason=%d\n", static_cast<int>(reason));

    if (g_enabled && WiFi.isConnected() && g_reconnect_timer) {
        xTimerChangePeriod(g_reconnect_timer, pdMS_TO_TICKS(RECONNECT_MS), 0);
        xTimerStart(g_reconnect_timer, 0);
    }
}

static void on_mqtt_message(char* topic,
                            char* payload,
                            AsyncMqttClientMessageProperties properties,
                            size_t len,
                            size_t index,
                            size_t total) {
    (void)properties;
    (void)index;
    (void)total;

    touch_activity();

    Serial.printf("[MQTT] Message. topic=%s len=%u\n", topic, static_cast<unsigned>(len));

    if (!g_allow_cmds) {
        Serial.println("[MQTT] Incoming command rejected (allow_cmds=FALSE).");
        return;
    }

    String body;
    body.reserve(len + 1);
    for (size_t i = 0; i < len; ++i) {
        body += static_cast<char>(payload[i]);
    }

    Serial.printf("[MQTT] Payload: %s\n", body.c_str());

    // TODO: JSON parse and command dispatch.
}

static void publish_json(const String& topic, const String& payload) {
    if (!g_client) {
        return;
    }
    if (!g_client->connected()) {
        return;
    }

    g_client->publish(topic.c_str(), 0, true, payload.c_str());
    touch_activity();
}

static String build_heartbeat_json() {
    DynamicJsonDocument doc(256);
    doc["ts"] = static_cast<uint32_t>(time(nullptr));

    String out;
    serializeJson(doc, out);
    return out;
}

// Public API
void mqtt_begin(AsyncMqttClient* client, const DeviceConfig& cfg) {
    g_client = client;
    g_cfg = cfg;

    if (!g_client) {
        Serial.println("[MQTT] mqtt_begin() received null client.");
        return;
    }

    g_client->setServer(cfg.mqtt_host.c_str(), cfg.mqtt_port ? cfg.mqtt_port : 1883);

    if (cfg.mqtt_user.length()) {
        g_client->setCredentials(cfg.mqtt_user.c_str(), cfg.mqtt_pass.c_str());
    }

    g_client->onConnect(on_mqtt_connect);
    g_client->onDisconnect(on_mqtt_disconnect);
    g_client->onMessage(on_mqtt_message);

    if (!g_reconnect_timer) {
        g_reconnect_timer = xTimerCreate("mqtt_recon",
                                         pdMS_TO_TICKS(RECONNECT_MS),
                                         pdFALSE,
                                         nullptr,
                                         mqtt_timer_cb);
    }

    Serial.println("[MQTT] mqtt_begin() ready.");
}

void mqtt_enable(bool enabled) {
    g_enabled = enabled;

    if (!g_client) {
        return;
    }

    if (enabled) {
        mqtt_connect();
    } else if (g_client->connected()) {
        g_client->disconnect();
    }
}

void mqtt_loop() {
    if (!g_enabled) {
        return;
    }
    if (!g_client) {
        return;
    }
    if (!g_client->connected()) {
        return;
    }

    const unsigned long now = millis();
    if (now - g_last_heartbeat_ms > HEARTBEAT_MS) {
        g_last_heartbeat_ms = now;

        const String topic = g_cfg.mqtt_base + "/status/heartbeat";
        const String payload = build_heartbeat_json();
        publish_json(topic, payload);
    }
}

void mqtt_publish_event(const String& eventJson) {
    if (!g_client) {
        return;
    }
    if (!g_client->connected()) {
        return;
    }

    const String topic = g_cfg.mqtt_base + "/event";
    publish_json(topic, eventJson);
}

void mqtt_set_allow_cmds(bool allow_cmds) {
    g_allow_cmds = allow_cmds;
    Serial.printf("[MQTT] allow_cmds=%s\n", g_allow_cmds ? "TRUE" : "FALSE");
}

bool mqtt_is_connected() {
    return g_client && g_client->connected();
}

bool mqtt_had_recent_activity(unsigned int window_ms) {
    if (window_ms == 0) {
        return false;
    }

    const unsigned long now = millis();
    return (now - g_last_activity_ms) <= static_cast<unsigned long>(window_ms);
}
