// audio_commands.h
#pragma once
#include "audio.h"  // AudioOutputType

// A Core1 -> Core0 üzenetek típusai
enum AudioCommandType {
    CMD_PLAY,
    CMD_STOP,
    CMD_PAUSE,
    CMD_RESUME,
    CMD_RELEASE_OUTPUT,    // I2S erőforrás felszabadítása (promptokhoz)
    CMD_SET_OUTPUT,        // kimenet váltása (I2S/A2DP)
    CMD_SET_NOTCH_FILTERS, // lyukszűrők
    CMD_SET_VOLUME         // opcionális hangerő (I2S)
};

// A postafiókban (Queue) továbbított parancs
struct AudioCommand {
    AudioCommandType type;

    // CMD_PLAY
    char filename[256];

    // CMD_SET_OUTPUT
    AudioOutputType output_mode;

    // CMD_SET_NOTCH_FILTERS
    bool notch_filters[6];

    // CMD_SET_VOLUME
    float volume; // 0.0f..1.0f
};
