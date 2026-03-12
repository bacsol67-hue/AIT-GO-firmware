#include "prompts.h"
#include "i2c_bus.h"
#include "audio.h"

#include <Arduino.h>
#include <SD.h>
#include <M5Unified.h>

// -----------------------------------------------------------------------------
// Beep (UI visszajelzés)
// -----------------------------------------------------------------------------
// FONTOS (V3 stabilizáló lépés):
// A M5Unified beépített hangszóró (M5.Speaker.tone) I2S-t foglal, ami ütközhet az
// ESP8266Audio I2S kimenetével (zene helyett zaj / csend).
//
// A stabil alapfunkciókhoz a beepet ideiglenesen kikapcsoljuk.
void prompts_beep(uint16_t freq_hz, uint16_t duration_ms, uint8_t volume)
{
  // Belső hangszóró (M5.Speaker) - csak akkor hívható, ha az audioTask I2S drivere
  // nem aktív (azaz audio_module_power_down() után, idle állapotban).
  // Tréning közben ne hívjuk - ott audio_beep() az I2S pipeline-on játszik.
  if (!i2c_lock(50)) return;
  M5.Speaker.setVolume(volume);
  M5.Speaker.tone(freq_hz, duration_ms);
  delay(duration_ms + 10);
  M5.Speaker.setVolume(0);
  i2c_unlock();
}

static void build_path(char* out, size_t out_sz, const char* name)
{
  snprintf(out, out_sz, "/prompts/%s", name);
}

// ha a user véletlenül ":"-t írt, próbáljuk "_" változattal is
static bool resolve_prompt(const char* name, char* out, size_t out_sz)
{
  build_path(out, out_sz, name);
  if (SD.exists(out)) return true;

  char alt[96];
  strncpy(alt, name, sizeof(alt) - 1);
  alt[sizeof(alt) - 1] = 0;
  for (char* p = alt; *p; ++p) if (*p == ':') *p = '_';

  build_path(out, out_sz, alt);
  if (SD.exists(out)) return true;

  return false;
}

bool prompts_play_file_blocking(const char* filename_in_prompts_dir)
{
  if (!filename_in_prompts_dir) return false;

  // biztosan ne menjen közben zene
  audio_stop_playback();

  // várjunk egy pillanatot, hogy a STOP lecsengjen
  uint32_t t0 = millis();
  while (audio_is_running() && (millis() - t0) < 400) delay(10);

  char full[128];
  if (!resolve_prompt(filename_in_prompts_dir, full, sizeof(full))) {
    Serial.printf("[PROMPT] Nem találom: /prompts/%s\n", filename_in_prompts_dir);
    return false;
  }

  Serial.printf("[PROMPT] Lejátszás (SPEAKER): %s\n", full);

  // Prompt mindig a Core2 beépített hangszóróján szóljon:
  // - DAC: OUT2 (SPEAKER)
  // - I2S pinout: (12/0/2)
  audio_set_dac_output(AUDIO_DAC_OUT_SPEAKER);
  audio_start_playback(full);

  // blokkoló várakozás a track végére
  t0 = millis();
  while (true) {
    if (audio_take_track_ended_event()) break;
    if (!audio_is_running()) break;

    // timeout védelem (10 perc)
    if ((millis() - t0) > 10UL * 60UL * 1000UL) {
      Serial.println("[PROMPT] TIMEOUT -> stop");
      audio_stop_playback();
      break;
    }
    delay(10);
  }

  // prompt után legyen csend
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
