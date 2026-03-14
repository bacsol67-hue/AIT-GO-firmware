#include "wifi_manager.h"
#include <WiFi.h>

static const char* DEMO_SSID = "Telekom-weQ9hj";
static const char* DEMO_PASS = "";

enum WifiState {
  WIFI_IDLE,
  WIFI_CONNECTING,
  WIFI_CONNECTED,
  WIFI_RETRY_WAIT,
  WIFI_AP_FALLBACK
};

static WifiState state = WIFI_IDLE;

static uint32_t connectStart = 0;
static uint32_t retryStart = 0;
static int retryCount = 0;
static bool s_enabled = true;

void wifi_start_sta()
{
  Serial.println("[WIFI] start STA");

  WiFi.disconnect(true, true);
  delay(300);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  WiFi.begin(DEMO_SSID, DEMO_PASS);

  connectStart = millis();
  state = WIFI_CONNECTING;

  Serial.printf("[WIFI] Connect start SSID='%s'\n", DEMO_SSID);
}

void wifi_start_ap()
{
  Serial.println("[WIFI] AP FALLBACK");

  WiFi.disconnect(true, true);
  delay(200);

  WiFi.mode(WIFI_AP);

  uint64_t mac = ESP.getEfuseMac();
  uint16_t id = (uint16_t)(mac & 0xFFFF);

  char ssid[32];
  snprintf(ssid, sizeof(ssid), "AIT-GO-%04X", id);

  const char* pass = "Trainer2026!";

  bool ok = WiFi.softAP(ssid, pass);

  IPAddress ip = WiFi.softAPIP();

  Serial.printf("[WIFI] AP started: SSID='%s' PASS='%s' OK=%s IP=%s\n",
                ssid,
                pass,
                ok ? "YES" : "NO",
                ip.toString().c_str());

  state = WIFI_AP_FALLBACK;
}

void wifi_begin(const DeviceConfig& cfg)
{
  (void)cfg;
  Serial.println("[WIFI] wifi_begin()");
  retryCount = 0;

  if (!s_enabled) {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    state = WIFI_IDLE;
    return;
  }

  wifi_start_ap();
}

void wifi_loop(const DeviceConfig& cfg)
{
  (void)cfg;

  if (!s_enabled) return;

  switch (state)
  {
    case WIFI_CONNECTING:

      if (WiFi.status() == WL_CONNECTED)
      {
        Serial.printf("[WIFI] Connected: SSID='%s' IP=%s RSSI=%d\n",
          WiFi.SSID().c_str(),
          WiFi.localIP().toString().c_str(),
          WiFi.RSSI());

        state = WIFI_CONNECTED;
        return;
      }

      if (millis() - connectStart > 12000)
      {
        Serial.println("[WIFI] Connect timeout");

        retryCount++;

        if (retryCount >= 3)
        {
          wifi_start_ap();
          return;
        }

        retryStart = millis();
        state = WIFI_RETRY_WAIT;
      }

      break;

    case WIFI_RETRY_WAIT:

      if (millis() - retryStart > 15000)
      {
        Serial.println("[WIFI] Retry connect");
        wifi_start_sta();
      }

      break;

    case WIFI_CONNECTED:
      break;

    case WIFI_AP_FALLBACK:
      break;

    default:
      break;
  }
}

bool wifi_is_enabled()
{
  return s_enabled;
}

void wifi_set_enabled(bool enabled, const DeviceConfig& cfg)
{
  (void)cfg;

  // Ha nincs változás, ne csináljon semmit.
  if (s_enabled == enabled) {
    return;
  }

  s_enabled = enabled;

  if (!s_enabled) {
    Serial.println("[WIFI] disabled");
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    state = WIFI_IDLE;
    return;
  }

  Serial.println("[WIFI] enabled");
  retryCount = 0;
  wifi_start_ap();
}

WifiStatus wifi_get_status()
{
  WifiStatus st{};

  if (state == WIFI_AP_FALLBACK) {
    st.role = NETWORK_ROLE_TRAINER;
    st.trainer_visible = true;
    st.client_visible = false;
    st.connected = true;
    st.ssid = WiFi.softAPSSID();
    st.ip = WiFi.softAPIP().toString();
    st.rssi_dbm = 0;
    return st;
  }

  st.role = NETWORK_ROLE_TRAINER;
  st.trainer_visible = true;
  st.client_visible = false;
  st.connected = (WiFi.status() == WL_CONNECTED);
  st.ssid = st.connected ? WiFi.SSID() : String("");
  st.ip = st.connected ? WiFi.localIP().toString() : String("");
  st.rssi_dbm = st.connected ? WiFi.RSSI() : 0;
  return st;
}
