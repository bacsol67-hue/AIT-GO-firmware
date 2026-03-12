#pragma once

#include <Arduino.h>
// AsyncMqttClient ELTÁVOLÍTVA - stub implementáció, MQTT késöbbi fejlesztés
#include "state.h"

struct DeviceConfig; // forward decl

// Init + enable/disable
void mqtt_begin(const DeviceConfig& cfg);
void mqtt_enable(bool enabled);
void mqtt_loop();

// Publish helpers
void mqtt_publish_event(const String& eventJson);

// Trainer parancsok engedélyezése/tiltása
void mqtt_set_allow_cmds(bool allow_cmds);

// UI / logic helper függvények
bool mqtt_is_connected();
bool mqtt_had_recent_activity(unsigned int window_ms);
