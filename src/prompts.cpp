#include "prompts.h"

// A5: prompts.cpp ideiglenesen teljesen kikapcsolva.
// Minden prompt a prompt_player.cpp-n keresztül megy (M5.Speaker).

void prompts_beep(uint16_t, uint16_t, uint8_t) {}

bool prompts_play_file_blocking(const char*)
{
  return false;
}

void prompts_play_training_start() {}
void prompts_play_first_hearing_done() {}
void prompts_play_today_done() {}
void prompts_play_training_completed() {}