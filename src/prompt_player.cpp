#include "prompt_player.h"
#include <M5Unified.h>
#include <SD.h>
#include <Arduino.h>
#include "i2c_bus.h"

static bool play_from_sd(const char* path) {
  File f = SD.open(path, FILE_READ);
  if (!f) {
    Serial.printf("[PROMPT] open failed: %s\n", path);
    return false;
  }
  size_t len = f.size();
  if (len < 44) { // too small to be a wav
    f.close();
    Serial.printf("[PROMPT] invalid wav size: %s (%u)\n", path, (unsigned)len);
    return false;
  }
  uint8_t* buf = (uint8_t*)malloc(len);
  if (!buf) {
    f.close();
    Serial.println("[PROMPT] malloc failed");
    return false;
  }
  size_t rd = f.read(buf, len);
  f.close();
  if (rd != len) {
    free(buf);
    Serial.printf("[PROMPT] read mismatch: %u/%u\n", (unsigned)rd, (unsigned)len);
    return false;
  }

  // M5.Speaker az AXP192-n (rendszer busz, Wire port 0) keresztül vezérli a speaker ampot.
  // i2c_lock() a rendszer buszt védi – az audio busz (Wire1) nem érintett itt.
  if (!i2c_lock(500)) {
    Serial.println("[PROMPT] I2C lock timeout during Speaker.begin - skipping prompt");
    free(buf);
    return false;
  }
  M5.Speaker.begin();
  M5.Speaker.setVolume(160);
  // playWav aszinkron: az I2S DMA-t elindítja, utána unlock biztonságos.
  M5.Speaker.playWav(buf, len, 1, -1, true);
  i2c_unlock();

  // Wait until finished (poll) - nincs I2C szükség a poll során
  uint32_t t0 = millis();
  while (M5.Speaker.isPlaying()) {
    delay(5);
    // safety timeout: 15s
    if (millis() - t0 > 15000) break;
  }

  // Leállítás és cleanup I2C alatt
  if (i2c_lock(200)) {
    M5.Speaker.stop();
    M5.Speaker.end();
    M5.Speaker.setVolume(0);
    i2c_unlock();
  } else {
    // best-effort: ne hagyjuk bekapcsolva az ampot
    M5.Speaker.stop();
    M5.Speaker.end();
    M5.Speaker.setVolume(0);
  }

  free(buf);
  return true;
}

void prompt_setup() {
  // M5.begin already initializes speaker; just force a known state
  M5.Speaker.stop();
  M5.Speaker.end();
  M5.Speaker.setVolume(0);
  M5.Speaker.end();
}

bool prompt_play_wav_from_sd(const char* fullPath) {
  Serial.printf("[PROMPT] Lejátszás (M5.Speaker): %s\n", fullPath);
  return play_from_sd(fullPath);
}

bool prompt_play_beep() {
  return prompt_play_wav_from_sd("/prompts/beep.wav");
}
