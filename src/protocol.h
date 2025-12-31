/**
 * @file protocol.h
 * @brief A terápiás protokoll állapotgépének definíciói.
 * Ez a modul a "rendszer agya".
 */
#pragma once
#define STATE_IDLE    0
#define STATE_READY   1
#define STATE_PLAYING 2
#define STATE_PAUSED  3

// --- Életciklus ---
void protocol_begin(); // Inicializálás
void protocol_loop();  // Fő állapotgép, a main loop()-ból hívva

// --- Eseménykezelők (UI-tól és más moduloktól érkező események) ---
void protocol_handle_play();
void protocol_handle_pause();

// UI helper: true when a training session exists but is currently paused.
// (Used for play/pause icon and touch logic.)
bool protocol_is_session_paused();
void protocol_handle_next_client(); // Kliensváltás gomb
void protocol_update_state(); // Kényszerített állapotfrissítés (pl. webes beállítás után)
// Hangerő finomhangolás (±0.1 dB egységekben, itt ±10 = ±1.0 dB)
void protocol_adjust_volume_offset(int dB_delta_x10);