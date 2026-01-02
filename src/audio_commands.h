#pragma once

#include <Arduino.h>

// -----------------------------------------------------------------------------
// Audio command queue (core0 audioTask)
// -----------------------------------------------------------------------------

// Wired I2S vs BT A2DP (most of this project uses wired/I2S).
enum AudioOutputType : uint8_t {
  OUTPUT_I2S  = 0,
  OUTPUT_A2DP = 1,
};

enum AudioCommandType : uint8_t {
  CMD_NONE = 0,
  CMD_PLAY,
  CMD_STOP,
  CMD_PAUSE,
  CMD_RESUME,

  CMD_SET_OUTPUT,         // output_type
  CMD_SET_DAC_OUTPUT,     // dac_mask
  CMD_SET_VOLUME_PERCENT, // volume_percent
  CMD_SET_NOTCH_FILTERS,  // reserved
  CMD_RELEASE_OUTPUT,     // release I2S output object when idle
};

// Max path length for SD/LittleFS items.
static constexpr size_t AUDIO_CMD_PATH_MAX = 128;

struct AudioCommand {
  AudioCommandType type = CMD_NONE;
  char             path[AUDIO_CMD_PATH_MAX] = {0};
  uint8_t          output_type = OUTPUT_I2S;
  uint8_t          dac_mask = 0;
  uint8_t          volume_percent = 0;
  uint8_t          reserved[8] = {0};
};
