#include "prompt_player.h"
#include <M5Unified.h>
#include <SD.h>
#include <Arduino.h>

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

  // Ensure speaker path is active only for prompt duration
  M5.Speaker.begin();
  M5.Speaker.setVolume(160);
  M5.Speaker.playWav(buf, len, 1, -1, true);

  // Wait until finished (poll)
  uint32_t t0 = millis();
  while (M5.Speaker.isPlaying()) {
    delay(5);
    // safety timeout: 15s
    if (millis() - t0 > 15000) break;
  }
  M5.Speaker.stop();
  M5.Speaker.end();
  M5.Speaker.setVolume(0);
  M5.Speaker.end();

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
