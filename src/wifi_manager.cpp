// wifi_manager.cpp
#include "wifi_manager.h"
#include "runtime_state.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <cstring>

static bool g_mdns_started = false;

static WifiStatus    g_ws;
static bool          g_enabled          = true;
static bool          g_training_mode    = false;  // tréning: scan/reconnect szünetel
static unsigned long g_attemptStartMs   = 0;
static unsigned long g_lastScanMs       = 0;
static bool          g_connecting       = false;
static bool          g_prev_connected = false;
static String        g_prev_ip;

static inline void publish_runtime_wifi() {
  rt_set_wifi(&g_ws);
}

static String        g_target_ssid;
static String        g_target_pass;
static NetworkRole   g_target_role      = NETWORK_ROLE_OFFLINE;

static const unsigned long WIFI_TIMEOUT_MS = 120000UL; // 2 perc
static const unsigned long RESCAN_MS       = 30000UL;  // 30 mp

// Hálózatok szkennelése, cél kiválasztása (TRAINER > CLIENT > OFFLINE)
static void choose_target(const DeviceConfig& cfg) {
    g_ws.trainer_visible = false;
    g_ws.client_visible  = false;

    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true, true);
    delay(100);

    int n = WiFi.scanNetworks(/*async=*/false, /*show_hidden=*/true);
    for (int i = 0; i < n; ++i) {
        String ssid = WiFi.SSID(i);
        if (ssid == cfg.trainer_ssid) {
            g_ws.trainer_visible = true;
        }
        if (ssid == cfg.client_ssid) {
            g_ws.client_visible = true;
        }
    }
    WiFi.scanDelete();

    if (g_ws.trainer_visible && cfg.trainer_ssid.length()) {
        g_target_ssid  = cfg.trainer_ssid;
        g_target_pass  = cfg.trainer_pass;
        g_target_role  = NETWORK_ROLE_TRAINER;
    } else if (g_ws.client_visible && cfg.client_ssid.length()) {
        g_target_ssid  = cfg.client_ssid;
        g_target_pass  = cfg.client_pass;
        g_target_role  = NETWORK_ROLE_CLIENT;
    } else {
        g_target_ssid  = "";
        g_target_pass  = "";
        g_target_role  = NETWORK_ROLE_OFFLINE;
    }

    Serial.printf("[WIFI] Scan -> trainer:%s client:%s -> target:%s role:%d\n",
                  g_ws.trainer_visible ? "yes" : "no",
                  g_ws.client_visible  ? "yes" : "no",
                  g_target_ssid.c_str(),
                  (int)g_target_role);
}

// Elindítjuk a kapcsolódást, vagy lekapcsoljuk a WiFi-t OFFLINE módra
static void begin_connect() {
    if (g_target_role == NETWORK_ROLE_OFFLINE || g_target_ssid.length() == 0) {
        WiFi.disconnect(true, true);
        WiFi.mode(WIFI_OFF);

        g_ws.role         = NETWORK_ROLE_OFFLINE;
        g_ws.connected    = false;
        g_ws.ssid         = "";
        g_ws.ip           = "";
        g_ws.rssi_dbm     = 0;

        publish_runtime_wifi();

        g_connecting      = false;
        Serial.println("[WIFI] Nincs ismert hálózat. WiFi OFF.");
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.begin(g_target_ssid.c_str(), g_target_pass.c_str());

    g_attemptStartMs = millis();
    g_connecting     = true;

    g_ws.role      = g_target_role; // optimista, míg tényleg fel nem jön
    g_ws.connected = false;
    g_ws.ssid      = g_target_ssid;
    g_ws.ip        = "";
    g_ws.rssi_dbm  = 0;

    publish_runtime_wifi();

    Serial.printf("[WIFI] Csatlakozás indult SSID='%s' role=%d ...\n",
                  g_target_ssid.c_str(), (int)g_target_role);
}

// Frissítjük az aktuális WiFi státuszt
static void update_ws_runtime(const DeviceConfig& cfg) {
    if (WiFi.status() == WL_CONNECTED) {
        g_ws.connected = true;
        g_ws.ssid      = WiFi.SSID();
        g_ws.ip        = WiFi.localIP().toString();
        g_ws.rssi_dbm  = WiFi.RSSI();

        
        // Connection established -> stop "connecting" timeout logic
        g_connecting = false;
        g_attemptStartMs = millis();
// Log once on connect / IP change (helps web UI access)
        if (!g_prev_connected || g_prev_ip != g_ws.ip) {
            Serial.printf("[WIFI] Connected: SSID='%s' IP=%s RSSI=%d dBm\n",
                          g_ws.ssid.c_str(), g_ws.ip.c_str(), g_ws.rssi_dbm);
            g_prev_connected = true;
            g_prev_ip = g_ws.ip;
            // mDNS: aitgo.local
            if (!g_mdns_started) {
                // Set hostname before mDNS (safe here: WiFi already connected)
                WiFi.setHostname("aitgo");
                if (MDNS.begin("aitgo")) {
                    MDNS.addService("http", "tcp", 80);
                    Serial.println("[MDNS] aitgo.local OK");
                    g_mdns_started = true;
                } else {
                    Serial.println("[MDNS] MDNS.begin failed");
                }
            }
        }

        if (g_ws.ssid == cfg.trainer_ssid) {
            g_ws.role = NETWORK_ROLE_TRAINER;
        } else if (g_ws.ssid == cfg.client_ssid) {
            g_ws.role = NETWORK_ROLE_CLIENT;
        } else {
            g_ws.role = NETWORK_ROLE_OFFLINE; // fallback
        }
    } else {
        g_ws.connected = false;
        g_ws.ip        = "";
        g_prev_connected = false;
        g_ws.rssi_dbm  = 0;
        // role marad, amíg esetleg OFFLINE-ba nem tesszük timeout után
    }

    // Runtime state snapshot (single source of truth later)
    publish_runtime_wifi();
}

// PUBLIC API
void wifi_begin(const DeviceConfig& cfg) {
    g_enabled            = true;
    g_ws.role            = NETWORK_ROLE_OFFLINE;
    g_ws.trainer_visible = false;
    g_ws.client_visible  = false;
    g_ws.connected       = false;
    g_ws.ssid            = "";
    g_ws.ip              = "";
    g_ws.rssi_dbm        = 0;

    Serial.println("[WIFI] wifi_begin()");

    choose_target(cfg);
    begin_connect();

    g_lastScanMs = millis();
}

void wifi_loop(const DeviceConfig& cfg) {
    if (!g_enabled) {
        return;
    }
    if (g_training_mode) return;  // tréning közben WiFi driver él, scan/reconnect szünetel

    unsigned long now = millis();

    // Futó státusz frissítése (WiFi.status(), IP, RSSI, role, runtime_state publish)
    update_ws_runtime(cfg);

    // --- ÚJ: ha eddig csatlakozva voltunk és most leestünk,
    // indítsunk azonnali újrapróbát (ne várjunk 30 mp-et)
    static bool s_was_connected = false;
    if (g_ws.connected) {
        s_was_connected = true;
        return; // FONTOS: csatlakozva NEM scan-elünk, NEM váltunk
    } else {
        if (s_was_connected) {
            s_was_connected = false;
            g_lastScanMs = 0; // következő blokk azonnal fusson
        }
    }

    // Ha nem vagyunk csatlakozva, de épp próbálkozunk → timeout védelem
    if (g_connecting) {
        if (now - g_attemptStartMs > WIFI_TIMEOUT_MS) {
            // Ne kapcsold ki teljesen a WiFi-t, csak dobd és később újrapróba
            Serial.println("[WIFI] Csatlakozás timeout -> retry (WiFi stays ON).");
            WiFi.disconnect(true, true);

            g_ws.role      = NETWORK_ROLE_OFFLINE;
            g_ws.connected = false;
            g_ws.ssid      = "";
            g_ws.ip        = "";
            g_ws.rssi_dbm  = 0;

            g_connecting = false;
        }
        return;
    }

    // OFFLINE (nincs kapcsolat, nem connecting) → időnként scan + connect
    if (now - g_lastScanMs > RESCAN_MS) {
        g_lastScanMs = now;
        choose_target(cfg);   // TRAINER > CLIENT > OFFLINE
        begin_connect();      // a választott célra csatlakozik
    }
}

void wifi_set_training_mode(bool training) {
    g_training_mode = training;
    Serial.printf("[WIFI] training_mode=%s\n", training ? "ON (scan szünetel)" : "OFF (scan folytatódik)");
}

void wifi_set_enabled(bool enabled, const DeviceConfig& cfg) {
    if (enabled) {
        if (!g_enabled) {
            Serial.println("[WIFI] Enabled by power-save -> reconnect");
            g_enabled = true;
            wifi_begin(cfg);
        }
        return;
    }

    if (g_enabled) {
        g_enabled = false;
        WiFi.disconnect(true, true);
        WiFi.mode(WIFI_OFF);

        g_target_ssid = "";
        g_target_pass = "";
        g_target_role = NETWORK_ROLE_OFFLINE;
        g_connecting  = false;

        g_ws.role         = NETWORK_ROLE_OFFLINE;
        g_ws.connected    = false;
        g_ws.ssid         = "";
        g_ws.ip           = "";
        g_ws.rssi_dbm     = 0;
        g_ws.trainer_visible = false;
        g_ws.client_visible  = false;

        Serial.println("[WIFI] Disabled by power-save -> WiFi OFF.");

        publish_runtime_wifi();
    }
}

bool wifi_is_enabled() {
    return g_enabled;
}

WifiStatus wifi_get_status() {
    return g_ws;
}
