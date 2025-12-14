#pragma once
#include <Arduino.h>
#include <time.h>

// Indítás + TZ beállítás
void timeMgr_begin();

// Hívjad a fő loop-ból; ha WiFi felállt, NTP-t kér és ha van idő, egyszer beállítja az RTC-t.
// Nem blokkol.
void timeMgr_loop(bool wifiConnected);

// RTC -> tm (helyi idő szerint)
bool timeMgr_readRtc(struct tm& out);

// Formázott stringek a kijelzéshez
void timeMgr_formatNow(String& hhmm, String& ymd);
