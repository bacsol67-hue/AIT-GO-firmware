#pragma once
#include <stdbool.h>

// Plays WAV prompts on Core2 built-in speaker using M5.Speaker.
// Uses SD file -> RAM buffer -> playWav(buffer,len). Ensures amp OFF after playback.

void prompt_setup();
bool prompt_play_wav_from_sd(const char* fullPath); // e.g. "/prompts/training_start_hu.wav"
bool prompt_play_beep();                            // "/prompts/beep.wav"
