#pragma once

#include <Arduino.h>
#include <WiFi.h>

#include "state.h"

// TRAINER: clinic Wi-Fi, full web UI, MQTT disabled.
// CLIENT: home Wi-Fi, MQTT enabled, admin web disabled.
// OFFLINE: no active network services.
enum NetworkRole {
  NETWORK_ROLE_OFFLINE = 0,
  NETWORK_ROLE_TRAINER,
  NETWORK_ROLE_CLIENT,
};

// Shared Wi-Fi status used by UI, web, and MQTT layers.
struct WifiStatus {
  NetworkRole role;
  bool        trainer_visible;
  bool        client_visible;
  bool        connected;
  String      ssid;
  String      ip;
  int32_t     rssi_dbm;
};

void wifi_begin(const DeviceConfig& cfg);
void wifi_loop(const DeviceConfig& cfg);

// Hard-disable or re-enable Wi-Fi management, including scans and radio state.
void wifi_set_enabled(bool enabled, const DeviceConfig& cfg);
bool wifi_is_enabled();

WifiStatus wifi_get_status();
