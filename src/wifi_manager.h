// wifi_manager.h
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "state.h"

// TRAINER  = rendelő/terapeuta WiFi -> teljes webfelület, MQTT tiltva
// CLIENT   = kliens otthoni/hotspot WiFi -> MQTT él, web admin tiltva
// OFFLINE  = nincs ismert hálózat -> minden offline, WiFi OFF energiatakarékra
enum NetworkRole {
    NETWORK_ROLE_OFFLINE = 0,
    NETWORK_ROLE_TRAINER,
    NETWORK_ROLE_CLIENT
};

// Az összes infó, amit a UI / web / MQTT használ
struct WifiStatus {
    NetworkRole role;
    bool        trainer_visible;
    bool        client_visible;
    bool        connected;
    String      ssid;
    String      ip;
    int32_t     rssi_dbm;
};

// Inicializálás indításkor
void wifi_begin(const DeviceConfig& cfg);

// Loop: SSID scan, kapcsolat fenntartás,
// tréner hálóra átváltás ha felbukkan, timeout kezelés, energiatakarék
void wifi_loop(const DeviceConfig& cfg);

// Power-save helper: hard disable/enable WiFi manager (stops scans + turns radio off).
// When re-enabled, it will (re)start connection attempts using the provided config.
void wifi_set_enabled(bool enabled, const DeviceConfig& cfg);
void wifi_set_training_mode(bool training);  // tréning közben scan/reconnect szünetel (driver él)
bool wifi_is_enabled();

// Státusz lekérés
WifiStatus wifi_get_status();
