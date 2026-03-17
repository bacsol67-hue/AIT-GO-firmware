#pragma once

#include <Arduino.h>
#include <AsyncMqttClient.h>

#include "state.h"

struct DeviceConfig;

void mqtt_begin(AsyncMqttClient* client, const DeviceConfig& cfg);
void mqtt_enable(bool enabled);
void mqtt_loop();

void mqtt_publish_event(const String& eventJson);
void mqtt_set_allow_cmds(bool allow_cmds);

bool mqtt_is_connected();
bool mqtt_had_recent_activity(unsigned int window_ms);
