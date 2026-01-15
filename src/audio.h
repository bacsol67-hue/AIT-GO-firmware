#pragma once
#include <Arduino.h>

// -----------------------------------------------------------------------------
// AIT-GO Core2 audio API (vezetékes-only alap)
// - Core0: audioTask() fut, Core1: UI/protocol/web parancsol queue-n keresztül
// -----------------------------------------------------------------------------

enum AudioOutputType : uint8_t {
  OUTPUT_I2S  = 0,   // ES8388 / I2S (vezetékes fejhallgató)
  OUTPUT_A2DP = 1,   // (V3-ban nem használt) kompatibilitás miatt bent hagyva
};

// Core0 init
void audio_setup();
void audioTask(void* pv);

// Lejátszás
bool audio_start_playback(const char* path);
void audio_stop_playback();
void audio_pause_playback();
void audio_resume_playback();

bool audio_is_running();
bool audio_is_paused();
bool audio_is_playing();

// Track ended esemény (1x igaz, utána törlődik)
bool audio_take_track_ended_event();

// --- SD kártya ---
// A Core2-n a /musics és /whitenoise fájlok az SD kártyán vannak.
// A firmware több helyről is hívhatja, ezért idempotens.
bool audio_sd_begin();
bool audio_sd_is_mounted();

// Fejhallgató jack detektálás
bool audio_headphone_inserted();

// Output type (kompatibilitás)
void          audio_set_output_type(AudioOutputType type);
AudioOutputType audio_get_output_type();

// DAC routing (codec OUT1/OUT2)
#define AUDIO_DAC_OUT_NONE      0x00
#define AUDIO_DAC_OUT_HEADPHONE 0x14   // OUT1
#define AUDIO_DAC_OUT_SPEAKER   0x28   // OUT2
#define AUDIO_DAC_OUT_ALL       0x3C   // debug
#define AUDIO_DAC_OUT_BOTH      AUDIO_DAC_OUT_ALL

uint8_t audio_get_dac_output();
void    audio_set_dac_output(uint8_t mask);

// I2S output felszabadítás (RAM)
void audio_release_output();

// Hangerő százalék (0..100)
void audio_set_volume_percent(uint8_t percent);
// Hangerő csatornánként (0..100) – bal/jobb
void audio_set_volume_lr_percent(uint8_t left_percent, uint8_t right_percent);

// Notch filter beállítás (DSP később; jelenleg csak állapotot tárolunk)
void audio_set_notch_filters(const bool filters[6]);

// Codec / erősítő segédek
void audio_set_speaker_amp(bool on);
void audio_set_codec_mute(bool mute);
bool audio_codec_ready();
