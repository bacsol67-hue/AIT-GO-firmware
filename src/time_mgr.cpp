// src/time_mgr.cpp
#include <M5Unified.h>
#include "time_mgr.h"

#include "ui.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <time.h>
#include <sys/time.h>

// Budapest időzóna (CET + nyári időszámítás)
static const char* TZ_BUDAPEST = "CET-1CEST,M3.5.0/2,M10.5.0/3";

// NTP szerver
static const char* NTP_SERVER = "pool.ntp.org";

static WiFiUDP g_ntpUdp;
static bool    g_ntp_synced_this_boot = false;
static uint32_t g_last_ntp_attempt_ms = 0;
static int      g_ntp_attempts        = 0;

// ---- Segédfüggvények ----

// m5::rtc_datetime_t -> struct tm
static bool rtc_to_tm(const m5::rtc_datetime_t& dt, struct tm& out) {
  memset(&out, 0, sizeof(out));
  out.tm_year = dt.date.year - 1900;
  out.tm_mon  = dt.date.month - 1;
  out.tm_mday = dt.date.date;
  out.tm_hour = dt.time.hours;
  out.tm_min  = dt.time.minutes;
  out.tm_sec  = dt.time.seconds;
  return true;
}

static void dump_tm(const char* tag, const struct tm& t) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
           t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
           t.tm_hour, t.tm_min, t.tm_sec);
  Serial.printf("%s%s\n", tag, buf);
}

static void set_system_time_epoch_utc(time_t epoch_utc) {
  struct timeval tv;
  tv.tv_sec  = epoch_utc;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
}

// NTP lekérdezés: nyers UTC epoch (1970-től) visszaadása
static bool ntp_get_epoch_utc(time_t& epochOut) {
  // UDP port megnyitása (egyszerűen 0-ás lokális porttal)
  if (!g_ntpUdp.begin(0)) {
    Serial.println("[TIME] NTP: UDP begin failed");
    return false;
  }

  IPAddress serverIP;
  if (WiFi.hostByName(NTP_SERVER, serverIP) != 1) {
    Serial.println("[TIME] NTP: hostByName failed");
    return false;
  }

  const int NTP_PACKET_SIZE = 48;
  uint8_t packetBuffer[NTP_PACKET_SIZE];
  memset(packetBuffer, 0, NTP_PACKET_SIZE);

  // NTP kérés felépítése
  packetBuffer[0] = 0b11100011; // LI, Version, Mode
  packetBuffer[1] = 0;          // stratum
  packetBuffer[2] = 6;          // polling interval
  packetBuffer[3] = 0xEC;       // precision
  packetBuffer[12] = 49;
  packetBuffer[13] = 0x4E;
  packetBuffer[14] = 49;
  packetBuffer[15] = 52;

  g_ntpUdp.beginPacket(serverIP, 123);
  g_ntpUdp.write(packetBuffer, NTP_PACKET_SIZE);
  g_ntpUdp.endPacket();

  uint32_t start = millis();
  while (millis() - start < 1500) { // max ~1.5s várakozás
    int size = g_ntpUdp.parsePacket();
    if (size >= NTP_PACKET_SIZE) {
      g_ntpUdp.read(packetBuffer, NTP_PACKET_SIZE);

      uint32_t secsSince1900 =
          ((uint32_t)packetBuffer[40] << 24) |
          ((uint32_t)packetBuffer[41] << 16) |
          ((uint32_t)packetBuffer[42] << 8)  |
          (uint32_t)packetBuffer[43];

      const uint32_t seventyYears = 2208988800UL; // 1900->1970
      uint32_t epoch = secsSince1900 - seventyYears;
      epochOut = (time_t)epoch;

      Serial.printf("[TIME] NTP epoch (UTC) = %lu\n", (unsigned long)epoch);
      return true;
    }
    delay(10);
  }

  Serial.println("[TIME] NTP: timeout");
  return false;
}

// UTC epoch -> Budapest helyi idő alapján RTC beállítása
static void set_rtc_from_utc_epoch(time_t epoch_utc) {
  // TZ alapján Budapest helyi időt számolunk
  struct tm local_tm;
  localtime_r(&epoch_utc, &local_tm);  // TZ_BUDAPEST alapján

  m5::rtc_datetime_t dt;
  dt.date.year  = local_tm.tm_year + 1900;
  dt.date.month = local_tm.tm_mon + 1;
  dt.date.date  = local_tm.tm_mday;

  dt.time.hours   = local_tm.tm_hour;
  dt.time.minutes = local_tm.tm_min;
  dt.time.seconds = local_tm.tm_sec;

  M5.Rtc.setDateTime(&dt);

  dump_tm("[RTC] NTP sync -> RTC: ", local_tm);
}

// ---- PUBLIC ----

void timeMgr_begin() {
  // Budapest időzóna beállítása (csak a konverzióhoz használjuk)
  setenv("TZ", TZ_BUDAPEST, 1);
  tzset();

  // Bootkor kiírjuk, mit lát az RTC + ebből seedeljük a system time-ot.
  struct tm t;
  m5::rtc_datetime_t dt;
  if (M5.Rtc.getDateTime(&dt) && rtc_to_tm(dt, t)) {
    ui_set_rtc_ready(true);
    dump_tm("[RTC] boot RTC = ", t);

    // struct tm -> UTC epoch (mktime: local -> epoch UTC, TZ alapján)
    time_t epoch = mktime(&t);
    if (epoch > 1609459200 && epoch < 4102444800) { // kb. 2021..2100
      set_system_time_epoch_utc(epoch);
      Serial.printf("[TIME] System time seeded from RTC: %lu\n", (unsigned long)epoch);
    } else {
      Serial.println("[TIME] RTC epoch irreális, nem seedeljük a system time-ot.");
    }
  } else {
    ui_set_rtc_ready(false);
    Serial.println("[RTC] boot: M5.Rtc.getDateTime() FAIL");
  }

  g_ntp_synced_this_boot = false;
  g_ntp_attempts         = 0;
  g_last_ntp_attempt_ms  = 0;
}

void timeMgr_loop(bool wifiConnected) {
  // Ha nincs WiFi, nincs mit tenni
  if (!wifiConnected) return;

  // Ha már ezen a booton szinkronizáltunk, nem kell többször
  if (g_ntp_synced_this_boot) return;

  uint32_t nowMs = millis();
  // 30 másodpercenként próbálkozunk, max. 3x bootonként
  if (g_ntp_attempts > 0 && (nowMs - g_last_ntp_attempt_ms) < 30000) {
    return;
  }

  g_last_ntp_attempt_ms = nowMs;
  g_ntp_attempts++;

  Serial.println("[TIME] NTP próbálkozás...");

  time_t epoch_utc;
  if (ntp_get_epoch_utc(epoch_utc)) {
    // Ha az epoch nagyon irreális lenne, inkább nem írjuk felül az RTC-t
    if (epoch_utc > 1609459200 && epoch_utc < 4102444800) { // kb. 2021..2100
      set_system_time_epoch_utc(epoch_utc);
      Serial.printf("[TIME] System time set from NTP: %lu\n", (unsigned long)epoch_utc);
      set_rtc_from_utc_epoch(epoch_utc);
      g_ntp_synced_this_boot = true;
    } else {
      Serial.println("[TIME] NTP: irreális epoch, nem állítjuk az RTC-t.");
    }
  }
}

bool timeMgr_readRtc(struct tm& out) {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt)) return false;
  return rtc_to_tm(dt, out);
}

// Kijelzés: a rendszeridőből (settimeofday), hogy ne terheljük az I2C-t.
void timeMgr_formatNow(String& hhmm, String& ymd) {
  time_t now = time(nullptr);
  struct tm t;
  if (now < 1609459200) {
    // rendszeridő még nincs valid állapotban -> egyszeri RTC fallback
    if (!timeMgr_readRtc(t)) {
      hhmm = "--:--";
      ymd  = "----.--.--";
      return;
    }
  } else {
    localtime_r(&now, &t);
  }

  char buf1[8];
  snprintf(buf1, sizeof(buf1), "%02d:%02d", t.tm_hour, t.tm_min);
  hhmm = String(buf1);

  char buf2[16];
  snprintf(buf2, sizeof(buf2), "%04d.%02d.%02d",
           t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  ymd = String(buf2);
}
