// mqtt.cpp - STUB implementáció
// AsyncMqttClient eltávolítva (AsyncTCP ütközés).
// MQTT funkció később visszaépíthető.
#include "mqtt.h"
#include "runtime_state.h"

static bool g_allow_cmds = false;

void mqtt_begin(const DeviceConfig& cfg) {
    (void)cfg;
    Serial.println("[MQTT] STUB - MQTT kikapcsolva.");
}

void mqtt_enable(bool enabled) {
    (void)enabled;
}

void mqtt_loop() {
    // no-op
}

void mqtt_publish_event(const String& eventJson) {
    (void)eventJson;
}

void mqtt_set_allow_cmds(bool allow_cmds) {
    g_allow_cmds = allow_cmds;
}

bool mqtt_is_connected() {
    return false;
}

bool mqtt_had_recent_activity(unsigned int window_ms) {
    (void)window_ms;
    return false;
}
