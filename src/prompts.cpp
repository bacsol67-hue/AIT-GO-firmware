#include "prompts.h"
#include "audio.h"

#include <Arduino.h>

// We intentionally do NOT use M5.Speaker here.
// M5.Speaker allocates I2S0 during M5.begin() and conflicts with the
// ESP8266Audio (AudioOutputI2S) pipeline used for music+prompts.

static bool play_prompt_blocking_by_name(const char* filename, uint32_t max_ms) {
  if (!filename || !filename[0]) return false;
  if (audio_is_running()) return false; // don't interrupt music

  char path[128];
  snprintf(path, sizeof(path), "/prompts/%s", filename);

  // Route prompts to speaker only
  audio_set_dac_output(AUDIO_DAC_OUT_SPEAKER);

  if (!audio_start_playback(path)) {
    audio_set_dac_output(AUDIO_DAC_OUT_NONE);
    return false;
  }

  const uint32_t t0 = millis();
  while ((millis() - t0) < max_ms) {
    if (audio_take_track_ended_event()) break;
    // If playback never started or got stopped, don't block forever.
    if (!audio_is_running() && (millis() - t0) > 400) break;
    delay(10);
  }

  audio_stop_playback();
  audio_set_dac_output(AUDIO_DAC_OUT_NONE);
  return true;
}

void prompts_beep(uint16_t /*freq_hz*/, uint16_t duration_ms, uint8_t volume) {
  // Beep should not mess with headphone music. If music is running, skip beep.
  if (audio_is_running()) return;

  // Map old 0..255 "volume" to our percent-based volume.
  uint8_t old_vol = audio_get_volume();
  uint8_t pct = (uint8_t)((uint16_t)volume * 100u / 255u);
  if (pct < 5) pct = 5;
  audio_set_volume(pct);

  // Pick a short bundled beep.
  const char* file = (duration_ms <= 90) ? "beep_short.wav" : "beep_toggle.wav";
  play_prompt_blocking_by_name(file, 1500);

  audio_set_volume(old_vol);
}

bool prompts_play_file_blocking(const char* filename_in_prompts_dir) {
  return play_prompt_blocking_by_name(filename_in_prompts_dir, 25000);
}

void prompts_play_training_start() {
  (void)prompts_play_file_blocking("training_start_hu.wav");
}

void prompts_play_first_hearing_done() {
  (void)prompts_play_file_blocking("first_hearing_done_hu.wav");
}

void prompts_play_today_done() {
  (void)prompts_play_file_blocking("today_done_hu.wav");
}

void prompts_play_training_completed() {
  (void)prompts_play_file_blocking("training_completed_hu.wav");
}
