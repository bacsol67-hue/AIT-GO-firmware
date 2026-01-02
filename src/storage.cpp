#include "storage.h"

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

// M5Stack Core2 TF card wiring (ESP32 VSPI):
// CS=GPIO4, SCK=GPIO18, MOSI=GPIO23, MISO=GPIO38
static constexpr int SD_CS   = 4;
static constexpr int SD_SCK  = 18;
static constexpr int SD_MOSI = 23;
static constexpr int SD_MISO = 38;
static constexpr uint32_t SD_FREQ = 25000000; // 25 MHz

static bool g_sd_ok    = false;
static uint32_t g_last_attempt_ms = 0;

bool storage_sd_begin()
{
  if (g_sd_ok) return true;

  // Throttle retries a bit to avoid spamming.
  uint32_t now = millis();
  if (g_last_attempt_ms != 0 && (now - g_last_attempt_ms) < 1000) {
    return false;
  }
  g_last_attempt_ms = now;

  // Ensure SPI pins are correct for Core2.
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  // Try a couple of times (some cards need a short settle time right after boot).
  for (int i = 0; i < 3 && !g_sd_ok; ++i) {
    g_sd_ok = SD.begin(SD_CS, SPI, SD_FREQ);
    if (!g_sd_ok) delay(50);
  }

  Serial.printf("[SD] SD.begin(CS=%d) %s\n", SD_CS, g_sd_ok ? "OK" : "FAIL");
  if (!g_sd_ok) {
    Serial.println("[SD] Tipp: ellenőrizd az SD kártyát, FAT32 formátumot és a /musics mappát.");
  }

  return g_sd_ok;
}

bool storage_sd_ready() { return g_sd_ok; }
