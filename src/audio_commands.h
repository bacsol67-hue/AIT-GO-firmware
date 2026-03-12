// audio_commands.h
#pragma once

#include <Arduino.h>

// -----------------------------------------------------------------------------
// Audio parancsok: Core1 -> Core0 (FreeRTOS queue)
// -----------------------------------------------------------------------------

#ifndef AUDIO_CMD_PATH_MAX
#define AUDIO_CMD_PATH_MAX 256
#endif

enum AudioCommandType : uint8_t {
  CMD_PLAY = 0,
  CMD_STOP,
  CMD_PAUSE,
  CMD_RESUME,
  CMD_SET_OUTPUT,
  CMD_SET_DAC_OUTPUT,
  CMD_SET_NOTCH_FILTERS,
  CMD_SET_VOLUME_PERCENT,
  CMD_SET_VOLUME_LR_PERCENT,
  CMD_RELEASE_OUTPUT,
  CMD_BEEP,
  CMD_SET_ALT_FILTER_ENABLED,  // Berard LP/HP szűrő be/ki
};

// A postafiókban (Queue) továbbított parancs
struct AudioCommand {
  AudioCommandType type = CMD_STOP;

  // CMD_PLAY
  char path[AUDIO_CMD_PATH_MAX] = {0};

  // CMD_SET_OUTPUT
  uint8_t output_type = 0;

  // CMD_SET_DAC_OUTPUT
  uint8_t dac_mask = 0;

  // CMD_SET_VOLUME_PERCENT / CMD_SET_VOLUME_LR_PERCENT
  // Ha force_volume=true: az IGNORE suspicious volume blokk kihagyásra kerül
  // (kalibráció és teszt lejátszás során szükséges)
  uint8_t volume_percent = 0;
  bool force_volume = false;

  // CMD_SET_VOLUME_LR_PERCENT
  uint8_t volume_percent_l = 0;
  uint8_t volume_percent_r = 0;

  // CMD_SET_NOTCH_FILTERS
  bool notch_filters[7] = {false, false, false, false, false, false, false};

  // CMD_SET_ALT_FILTER_ENABLED
  bool alt_filter_enabled = true;

  // CMD_BEEP
  uint16_t beep_freq_hz  = 2000;
  uint16_t beep_dur_ms   = 60;
  uint8_t  beep_channel  = 0;  // 0=both, 1=left only, 2=right only
};
