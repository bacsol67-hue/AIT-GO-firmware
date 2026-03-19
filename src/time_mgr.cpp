#include <M5Unified.h>
#include "time_mgr.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <sys/time.h>
#include <time.h>

namespace {

// Budapest timezone with daylight saving rules.
constexpr const char* kTimeZoneBudapest = "CET-1CEST,M3.5.0/2,M10.5.0/3";
constexpr const char* kNtpServer = "pool.ntp.org";

WiFiUDP  g_ntpUdp;
bool     g_ntpSyncedThisBoot = false;
uint32_t g_lastNtpAttemptMs = 0;
int      g_ntpAttempts = 0;

bool ntp_allowed_in_current_network_mode(bool wifiConnected) {
  if (!wifiConnected) {
    return false;
  }

  const wifi_mode_t mode = WiFi.getMode();

  // AP-only fallback has no upstream DNS/internet, so NTP would just flood logs.
  if (mode == WIFI_AP) {
    return false;
  }

  // STA or AP+STA can use NTP if the station side is actually connected.
  return (WiFi.status() == WL_CONNECTED);
}


bool rtc_to_tm(const m5::rtc_datetime_t& dt, struct tm& out) {
  memset(&out, 0, sizeof(out));
  out.tm_year = dt.date.year - 1900;
  out.tm_mon  = dt.date.month - 1;
  out.tm_mday = dt.date.date;
  out.tm_hour = dt.time.hours;
  out.tm_min  = dt.time.minutes;
  out.tm_sec  = dt.time.seconds;
  return true;
}

void dump_tm(const char* tag, const struct tm& t) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
           t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
           t.tm_hour, t.tm_min, t.tm_sec);
  Serial.printf("%s%s\n", tag, buf);
}

void set_system_time_epoch_utc(time_t epoch_utc) {
  timeval tv{};
  tv.tv_sec = epoch_utc;
  settimeofday(&tv, nullptr);
}

bool ntp_get_epoch_utc(time_t& epochOut) {
  if (!g_ntpUdp.begin(0)) {
    Serial.println("[TIME] NTP: UDP begin failed");
    return false;
  }

  IPAddress serverIP;
  if (WiFi.hostByName(kNtpServer, serverIP) != 1) {
    Serial.println("[TIME] NTP: hostByName failed");
    return false;
  }

  constexpr int kNtpPacketSize = 48;
  uint8_t packetBuffer[kNtpPacketSize] = {0};

  packetBuffer[0]  = 0b11100011;
  packetBuffer[1]  = 0;
  packetBuffer[2]  = 6;
  packetBuffer[3]  = 0xEC;
  packetBuffer[12] = 49;
  packetBuffer[13] = 0x4E;
  packetBuffer[14] = 49;
  packetBuffer[15] = 52;

  g_ntpUdp.beginPacket(serverIP, 123);
  g_ntpUdp.write(packetBuffer, kNtpPacketSize);
  g_ntpUdp.endPacket();

  const uint32_t start = millis();
  while (millis() - start < 1500) {
    const int size = g_ntpUdp.parsePacket();
    if (size >= kNtpPacketSize) {
      g_ntpUdp.read(packetBuffer, kNtpPacketSize);

      const uint32_t secsSince1900 =
          ((uint32_t)packetBuffer[40] << 24) |
          ((uint32_t)packetBuffer[41] << 16) |
          ((uint32_t)packetBuffer[42] << 8)  |
          (uint32_t)packetBuffer[43];

      constexpr uint32_t kEpoch1900To1970 = 2208988800UL;
      epochOut = (time_t)(secsSince1900 - kEpoch1900To1970);

      Serial.printf("[TIME] NTP epoch (UTC) = %lu\n", (unsigned long)epochOut);
      return true;
    }
    delay(10);
  }

  Serial.println("[TIME] NTP: timeout");
  return false;
}

void set_rtc_from_utc_epoch(time_t epoch_utc) {
  struct tm local_tm {};
  localtime_r(&epoch_utc, &local_tm);

  m5::rtc_datetime_t dt;
  dt.date.year    = local_tm.tm_year + 1900;
  dt.date.month   = local_tm.tm_mon + 1;
  dt.date.date    = local_tm.tm_mday;
  dt.time.hours   = local_tm.tm_hour;
  dt.time.minutes = local_tm.tm_min;
  dt.time.seconds = local_tm.tm_sec;

  M5.Rtc.setDateTime(dt);
  Serial.println("[RTC] NTP sync -> RTC updated");
}

}  // namespace

void timeMgr_begin() {
  setenv("TZ", kTimeZoneBudapest, 1);
  tzset();

  m5::rtc_datetime_t dt;
  if (M5.Rtc.getDateTime(&dt)) {
    struct tm t {};
    rtc_to_tm(dt, t);
    dump_tm("[RTC] boot RTC = ", t);

    time_t rtc_epoch = mktime(&t);
    if (rtc_epoch > 0) {
      set_system_time_epoch_utc(rtc_epoch);
      Serial.printf("[TIME] System time seeded from RTC: %lu\n", (unsigned long)rtc_epoch);
    }
  }
}

void timeMgr_loop(bool wifiConnected) {
  if (g_ntpSyncedThisBoot) {
    return;
  }

  if (!ntp_allowed_in_current_network_mode(wifiConnected)) {
    return;
  }

  const uint32_t now = millis();
  if (now - g_lastNtpAttemptMs < 5000) {
    return;
  }
  g_lastNtpAttemptMs = now;
  ++g_ntpAttempts;

  Serial.println("[TIME] NTP attempt...");
  time_t epoch_utc = 0;
  if (!ntp_get_epoch_utc(epoch_utc)) {
    Serial.printf("[TIME] NTP attempt failed (%d)\n", g_ntpAttempts);
    return;
  }

  set_system_time_epoch_utc(epoch_utc);
  Serial.printf("[TIME] System time set from NTP: %lu\n", (unsigned long)epoch_utc);
  set_rtc_from_utc_epoch(epoch_utc);
  g_ntpSyncedThisBoot = true;
}

bool timeMgr_readRtc(struct tm& out) {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt)) {
    return false;
  }
  return rtc_to_tm(dt, out);
}

void timeMgr_formatNow(String& hhmm, String& ymd) {
  time_t now = time(nullptr);
  struct tm t {};
  localtime_r(&now, &t);

  char buf1[8];
  char buf2[16];
  snprintf(buf1, sizeof(buf1), "%02d:%02d", t.tm_hour, t.tm_min);
  snprintf(buf2, sizeof(buf2), "%04d.%02d.%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);

  hhmm = buf1;
  ymd  = buf2;
}


bool timeMgr_seed_from_browser_epoch(time_t epoch_utc) {
  if (epoch_utc <= 0) {
    Serial.println("[TIME] Browser seed rejected: invalid epoch");
    return false;
  }

  set_system_time_epoch_utc(epoch_utc);
  Serial.printf("[TIME] System time seeded from browser: %lu\n", (unsigned long)epoch_utc);
  set_rtc_from_utc_epoch(epoch_utc);
  return true;
}
