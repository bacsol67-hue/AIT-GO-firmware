#pragma once

#include <Arduino.h>
#include <time.h>

// Initialize timezone handling and prepare RTC/NTP time services.
void timeMgr_begin();

// Non-blocking time maintenance. When Wi-Fi is available, the module may try
// to synchronize from NTP and update the RTC once per boot.
void timeMgr_loop(bool wifiConnected);

// Read local time from the RTC into a struct tm.
bool timeMgr_readRtc(struct tm& out);

// Format current local time for UI display.
void timeMgr_formatNow(String& hhmm, String& ymd);

// Seed local/system time from browser-provided UTC epoch and update RTC.
bool timeMgr_seed_from_browser_epoch(time_t epoch_utc);
