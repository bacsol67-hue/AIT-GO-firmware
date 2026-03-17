
#include "prompts.h"

#include "audio.h"

#include <Arduino.h>
#include <SD.h>

// The temporary UI beep is intentionally disabled because direct speaker tone
// generation can conflict with the ESP8266Audio I2S pipeline. The long-term
// solution is a single prompt path inside the audio subsystem.
void prompts_beep(uint16_t /*freq_hz*/, uint16_t /*duration_ms*/, uint8_t /*volume*/)
{
  // no-op
}

namespace {

void build_path(char* out, size_t out_sz, const char* name)
{
  snprintf(out, out_sz, "/prompts/%s", name);
}

bool resolve_prompt(const char* name, char* out, size_t out_sz)
{
  build_path(out, out_sz, name);
  if (SD.exists(out)) {
    return true;
  }

  char alt[96];
  strncpy(alt, name, sizeof(alt) - 1);
  alt[sizeof(alt) - 1] = 0;
  for (char* p = alt; *p; ++p) {
    if (*p == ':') {
      *p = '_';
    }
  }

  build_path(out, out_sz, alt);
  if (SD.exists(out)) {
    return true;
  }

  return false;
}

}  // namespace

// NOTE (Phase A):
// This helper uses the audio pipeline speaker route, but it is not the ownership path
// for training start/end prompts triggered by protocol.cpp.
// Training prompts currently belong to prompt_player.cpp (M5.Speaker path).

// IMPORTANT:
// This function uses the AUDIO pipeline (I2S / ES8388).
// It MUST NOT be used for training start prompts or UI sounds.
// For training prompts use prompt_player.cpp (M5.Speaker path).

bool prompts_play_file_blocking(const char* filename_in_prompts_dir)
{
  if (!filename_in_prompts_dir) {
    return false;
  }

  // Ensure prompt playback does not overlap with music playback.
  audio_stop_playback();

  uint32_t t0 = millis();
  while (audio_is_running() && (millis() - t0) < 400) {
    delay(10);
  }

  char full[128];
  if (!resolve_prompt(filename_in_prompts_dir, full, sizeof(full))) {
    Serial.printf("[PROMPT] File not found: /prompts/%s\n", filename_in_prompts_dir);
    return false;
  }

  Serial.printf("[PROMPT] Playback (speaker): %s\n", full);

  // Prompts must always play on the built-in speaker path.
  audio_set_dac_output(AUDIO_DAC_OUT_SPEAKER);
  audio_start_playback(full);

  t0 = millis();
  while (true) {
    if (audio_take_track_ended_event()) {
      break;
    }
    if (!audio_is_running()) {
      break;
    }

    // Guard against a stuck playback state.
    if ((millis() - t0) > 10UL * 60UL * 1000UL) {
      Serial.println("[PROMPT] TIMEOUT -> stop");
      audio_stop_playback();
      break;
    }

    delay(10);
  }

  // Force silence after prompt playback finishes.
  audio_set_dac_output(AUDIO_DAC_OUT_NONE);
  audio_release_output();
  return true;
}

void prompts_play_training_start()
{
  prompts_play_file_blocking("training_start_hu.wav");
}

void prompts_play_first_hearing_done()
{
  prompts_play_file_blocking("first_hearing_done_hu.wav");
}

void prompts_play_today_done()
{
  if (!prompts_play_file_blocking("today_done:hu.wav")) {
    prompts_play_file_blocking("today_done_hu.wav");
  }
}

void prompts_play_training_completed()
{
  prompts_play_file_blocking("training_completed_hu.wav");
}
