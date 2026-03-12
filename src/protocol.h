/**
 * @file protocol.h
 * @brief A terápiás protokoll állapotgépének definíciói.
 * Ez a modul a "rendszer agya".
 */
#pragma once
#include <stdint.h>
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
// True while a block is running or paused (i.e., session exists).
bool protocol_is_session_active();
void protocol_handle_next_client(); // Kliensváltás gomb
void protocol_update_state(); // Kényszerített állapotfrissítés (pl. webes beállítás után)

// --- Hangerő (UI) ---
// Régi API (dB offset), megtartva kompatibilitásból.
// (±0.1 dB egységekben, itt ±10 = ±1.0 dB)
void protocol_adjust_volume_offset(int dB_delta_x10);

// Új API: "master" hangerő állítás 1..40 skálán.
// Értelmezés: 1 => 46 dB, 40 => 85 dB (1 lépés = 1 dB).
// A beállítás a blokk vl/vr terv közti különbséget megőrzi: közös eltolást számol,
// úgy, hogy a nagyobbik csatorna (max(vl,vr)) a cél dB-re kerüljön.
void protocol_set_master_volume_40(uint8_t v40);
void protocol_adjust_master_volume_40(int delta);

// --- Volume UI helpers ---
// Returns false if no valid volume was computed yet (e.g. before first session start).
bool protocol_get_current_volume_percent_lr(uint8_t* outL, uint8_t* outR);
// Returns the current max(L,R) volume mapped to 1..40 scale (0 if unavailable).
uint8_t protocol_get_current_volume_40();
// A master volume (dB offset) állítás log mentése.
// - force=false: debounce (csak ha már 3s óta nem változott)
// - force=true : azonnal ment (pl. overlay eltűnésekor)
void protocol_commit_pending_volume(bool force = false);

