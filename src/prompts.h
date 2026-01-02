#pragma once
#include <stdint.h>

// rövid UI beep a belső hangszórón
void prompts_beep(uint16_t freq_hz, uint16_t duration_ms, uint8_t volume);

// blokkonkénti promptok
void prompts_play_training_start();
void prompts_play_first_hearing_done();
void prompts_play_today_done();
void prompts_play_training_completed();

// util: fájl lejátszás (blokkoló)
bool prompts_play_file_blocking(const char* filename_in_prompts_dir);
