#pragma once

#include <stdint.h>

// WAV prompt lejátszás SD kártyáról a beépített hangszórón (M5.Speaker).
// Visszaadja, hogy sikerült-e elindítani a lejátszást.
bool prompts_play_wav_sd(const char* path, uint8_t volume = 128, bool wait_done = true);

// Rövid visszajelző "beep" a beépített hangszórón.
// Alapértelmezés: halk, rövid, hogy ne zavarjon.
bool prompts_beep(uint16_t freq_hz = 2000, uint16_t duration_ms = 25, uint8_t volume = 60);
