#pragma once

#include <stdbool.h>

// Prompt playback using M5.Speaker and SD-backed WAV data.
void prompt_setup();
bool prompt_play_wav_from_sd(const char* fullPath);  // Example: /prompts/training_start_hu.wav
bool prompt_play_beep();                             // Example: /prompts/beep.wav
