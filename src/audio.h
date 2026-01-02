#pragma once
#include <Arduino.h>

#include "audio_commands.h"  // AudioOutputType / AudioCommandType

// Forward decl from state.h (main.cpp passes this into audio_start_core0_task)
struct DeviceConfig;

// -----------------------------------------------------------------------------
// Public API (used by UI / protocol / web)
// -----------------------------------------------------------------------------

bool audio_begin();
void audio_loop();

// Core0 audio task + setup helpers (main.cpp uses these)
void audio_setup();
void audioTask(void* pv);
void audio_start_core0_task(const DeviceConfig& cfg);

// Playback
bool audio_start_playback(const char* filename);
void audio_stop_playback();
void audio_pause_playback();
void audio_resume_playback();

bool audio_is_playing();
bool audio_is_paused();
bool audio_is_running();

// Track-ended event (one-shot)
bool audio_take_track_ended_event();

// Output selection (wired/bt)
void            audio_set_output_type(AudioOutputType type);
// Accept numeric values for legacy call sites
inline void     audio_set_output_type(uint8_t type) { audio_set_output_type((AudioOutputType)type); }
AudioOutputType audio_get_output_type();
// Backward-compatible alias used by the web API
inline void audio_set_output_mode(AudioOutputType type) { audio_set_output_type(type); }
inline void audio_set_output_mode(uint8_t type) { audio_set_output_type((AudioOutputType)type); }

// Volume (0..100)
void audio_set_volume(int percent);
int  audio_get_volume();
// Backward-compatible alias used by the web API
inline void audio_set_volume_percent(uint8_t percent) { audio_set_volume((int)percent); }

// Notch filters (currently a no-op, kept for compatibility)
void audio_set_notch_filters(uint8_t nf1, uint8_t nf2, uint8_t nf3, uint8_t nf4, uint8_t nf5, uint8_t nf6);
// Web API passes a bool[6]
inline void audio_set_notch_filters(const bool* filters) {
  if (!filters) {
    audio_set_notch_filters(0, 0, 0, 0, 0, 0);
    return;
  }
  audio_set_notch_filters((uint8_t)filters[0], (uint8_t)filters[1], (uint8_t)filters[2],
                          (uint8_t)filters[3], (uint8_t)filters[4], (uint8_t)filters[5]);
}

// -----------------------------------------------------------------------------
// ES8388 routing: speaker vs headphone
// -----------------------------------------------------------------------------
#define AUDIO_DAC_OUT_NONE      0x00
#define AUDIO_DAC_OUT_HEADPHONE 0x14   // OUT1
#define AUDIO_DAC_OUT_SPEAKER   0x28   // OUT2
#define AUDIO_DAC_OUT_ALL       0x3C   // both
#define AUDIO_DAC_OUT_BOTH      AUDIO_DAC_OUT_ALL

uint8_t audio_get_dac_output();
void    audio_set_dac_output(uint8_t mask);

// Speaker amplifier enable (Core2: AXP192 GPIO)
void audio_set_speaker_amp(bool on);

// Mute helper (best-effort)
void audio_set_codec_mute(bool mute);
bool audio_codec_ready();

// Release I2S output object (to reduce hiss when idle)
void audio_release_output();

// Wired headphone detection (external MCU @0x33)
bool audio_headphone_inserted();

// Status helpers used by main UI; BT parts are stubbed if not implemented.
bool   audio_has_wired_output();
bool   audio_is_bt_connected();
int    audio_get_headphone_battery();
String audio_get_bt_connected_name();
