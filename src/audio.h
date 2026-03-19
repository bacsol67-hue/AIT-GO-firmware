#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <stdbool.h>

/*
 * Audio module public interface.
 *
 * Keeps the current firmware API compatible while removing the abandoned
 * A2DP path from the public model.
 */

// -----------------------------------------------------------------------------
// Output type
// -----------------------------------------------------------------------------

enum AudioOutputType {
  OUTPUT_I2S = 0
};

// -----------------------------------------------------------------------------
// DAC output routing masks
// -----------------------------------------------------------------------------

static constexpr uint8_t AUDIO_DAC_OUT_NONE      = 0x00;
static constexpr uint8_t AUDIO_DAC_OUT_HEADPHONE = 0x01;
static constexpr uint8_t AUDIO_DAC_OUT_SPEAKER   = 0x02;
static constexpr uint8_t AUDIO_DAC_OUT_ALL       = AUDIO_DAC_OUT_HEADPHONE | AUDIO_DAC_OUT_SPEAKER;

// -----------------------------------------------------------------------------
// Setup / task
// -----------------------------------------------------------------------------

void audio_setup();
void audioTask(void* pv);

// -----------------------------------------------------------------------------
// Storage / playback
// -----------------------------------------------------------------------------

bool audio_sd_begin();

// -----------------------------------------------------------------------------
// Playback start mode
// -----------------------------------------------------------------------------

enum class AudioStartMode : uint8_t {
  Training = 0,
  Preview,
  Calibration
};

bool audio_start_playback_ex(const char* path, AudioStartMode mode);

bool audio_start_playback(const String& path);
bool audio_start_playback(const char* path);

void audio_stop_playback();
void audio_pause_playback();
void audio_resume_playback();

// -----------------------------------------------------------------------------
// Playback state
// -----------------------------------------------------------------------------

bool audio_is_running();
bool audio_is_playing();
bool audio_is_paused();
bool audio_is_active();

bool audio_take_track_ended_event();

// -----------------------------------------------------------------------------
// Output / routing / mute
// -----------------------------------------------------------------------------

void audio_set_output_type(AudioOutputType type);
AudioOutputType audio_get_output_type();

void audio_set_dac_output(uint8_t mask);
uint8_t audio_get_dac_output();

void audio_release_output();

void audio_set_codec_mute(bool mute);
bool audio_get_codec_mute();

// -----------------------------------------------------------------------------
// Volume / DSP control
// -----------------------------------------------------------------------------

void audio_set_volume_percent(uint8_t percent);
void audio_set_volume_lr_percent(uint8_t left_percent, uint8_t right_percent);

void audio_set_notch_filters(const bool filters[6]);

// -----------------------------------------------------------------------------
// Headphone detect
// -----------------------------------------------------------------------------

bool audio_headphone_inserted();