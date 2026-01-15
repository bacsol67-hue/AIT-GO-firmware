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

// --- Tréning indíthatóság (A szabályokhoz) ---
// A UI is ezt használja az ikon (PLAY / homokóra / figyelmeztetés) döntéséhez.
enum ProtoStartGate {
  PROTO_GATE_OK = 0,
  PROTO_GATE_NO_CLIENT,
  PROTO_GATE_DONE,
  PROTO_GATE_NO_HEADPHONE,
  PROTO_GATE_WAIT_3H,
  PROTO_GATE_DAILY_LIMIT,
  PROTO_GATE_TIME_NOT_READY,
};

// Kiszámolja, indítható-e MOST a következő blokk.
// - out_wait_sec: ha PROTO_GATE_WAIT_3H, mennyi másodpercet kell még várni.
// - out_next_block: a következő indítandó blokk sorszáma (1..20).
ProtoStartGate protocol_check_start_gate(int* out_wait_sec, int* out_next_block);

// UI helper: true when a training session exists but is currently paused.
// (Used for play/pause icon and touch logic.)
bool protocol_is_session_paused();
void protocol_handle_next_client(); // Kliensváltás gomb
void protocol_update_state(); // Kényszerített állapotfrissítés (pl. webes beállítás után)
// Hangerő finomhangolás (±0.1 dB egységekben, itt ±10 = ±1.0 dB)
void protocol_adjust_volume_offset(int dB_delta_x10);