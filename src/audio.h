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

// Fejhallgató jack detektálás (I2C Wire1 olvasás, 600ms cache)
bool audio_headphone_inserted();
// Cache-elt érték I2C nélkül – loop()/protocol_loop() használja, hogy ne versenyzzen az audioTask-kal
bool audio_headphone_cached();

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
void audio_beep(uint16_t freq_hz = 1000, uint16_t dur_ms = 1500, uint8_t channel = 0);
void audio_release_output();

// Hangerő százalék (0..100)
void audio_set_volume_percent(uint8_t percent, bool force = false);
// Hangerő csatornánként (0..100) – bal/jobb
void audio_set_volume_lr_percent(uint8_t left_percent, uint8_t right_percent);

// Notch filter beállítás (DSP később; jelenleg csak állapotot tárolunk)
void audio_set_notch_filters(const bool filters[7]);
void audio_get_notch_filters(bool filters_out[7]);

// Berard LP/HP alternáló szűrő be/ki (weboldalról vezérelhető)
void audio_set_alt_filter_enabled(bool enabled);
bool audio_get_alt_filter_enabled();

// Codec / erősítő segédek
void audio_set_speaker_amp(bool on);
void audio_set_codec_mute(bool mute);
void audio_codec_shutdown();    // szoftveres mute tréning után
void audio_module_power_down(); // ES8388 + AXP192 EXTEN ki: idle/szünet energiatakarékos mód
void audio_module_power_up();   // ES8388 + AXP192 EXTEN be: prompt/tréning előtt
void audio_invalidate_dac_cache(); // DAC cache törlés power-up után
bool audio_codec_ready();

// Fejhallgató detektáló task (CORE0)
