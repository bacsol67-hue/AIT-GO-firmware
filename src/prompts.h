#pragma once
#include <stdint.h>

// Rövid beep a beépített hangszórón (UI visszajelzés)
void prompts_beep(uint16_t freq_hz, uint16_t duration_ms, uint8_t volume = 140);

// blokkonkénti promptok
void prompts_play_training_start();
void prompts_play_first_hearing_done();
void prompts_play_today_done();
void prompts_play_training_completed();

// util: fájl lejátszás (blokkoló)
bool prompts_play_file_blocking(const char* filename_in_prompts_dir);
