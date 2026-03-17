// Prompt ownership rule (Phase A):
// Training prompts are played exclusively through prompt_player.cpp using M5.Speaker.
// Do not reroute training prompts through audio_start_playback() / audio pipeline here.
// Music playback ownership remains in audio.cpp.

// OWNER: Prompt playback for UI / training start
// OUTPUT: M5.Speaker ONLY
// MUST NOT interact with I2S audio pipeline

#include "prompt_player.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <SD.h>

namespace {

bool play_from_sd(const char* path)
{
  File f = SD.open(path, FILE_READ);
  if (!f) {
    Serial.printf("[PROMPT] open failed: %s\n", path);
    return false;
  }

  size_t len = f.size();
  if (len < 44) {
    f.close();
    Serial.printf("[PROMPT] invalid WAV size: %s (%u)\n", path, (unsigned)len);
    return false;
  }

  uint8_t* buf = static_cast<uint8_t*>(malloc(len));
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

  // Drive the built-in speaker only for the duration of the prompt.
  M5.Speaker.begin();
  M5.Speaker.setVolume(160);
  M5.Speaker.playWav(buf, len, 1, -1, true);

  uint32_t t0 = millis();
  while (M5.Speaker.isPlaying()) {
    delay(5);

    // Safety timeout to avoid a stuck playback state.
    if (millis() - t0 > 15000) {
      break;
    }
  }

  // Explicit handoff cleanup before music route starts.
  M5.Speaker.stop();
  delay(10);
  M5.Speaker.setVolume(0);
  delay(5);
  M5.Speaker.end();
  delay(20);

  free(buf);
  return true;
}

}  // namespace

void prompt_setup()
{
  // Reset speaker state to a known silent baseline.
  M5.Speaker.stop();
  delay(10);
  M5.Speaker.setVolume(0);
  delay(5);
  M5.Speaker.end();
  delay(20);
}

bool prompt_play_wav_from_sd(const char* fullPath)
{
  Serial.printf("[PROMPT] Playback (M5.Speaker): %s\n", fullPath);
  return play_from_sd(fullPath);
}

bool prompt_play_beep()
{
  return prompt_play_wav_from_sd("/prompts/beep.wav");
}
