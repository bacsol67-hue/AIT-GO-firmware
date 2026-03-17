#pragma once

#include <stdint.h>

// Main training states.
#define STATE_IDLE    0
#define STATE_READY   1
#define STATE_PLAYING 2
#define STATE_PAUSED  3

void protocol_begin();
void protocol_loop();

// Event entry points from UI and other modules.
void protocol_handle_play();
void protocol_handle_pause();

// Start gate evaluation used by both protocol and UI.
enum ProtoStartGate {
  PROTO_GATE_OK = 0,
  PROTO_GATE_NO_CLIENT,
  PROTO_GATE_DONE,
  PROTO_GATE_NO_HEADPHONE,
  PROTO_GATE_WAIT_3H,
  PROTO_GATE_DAILY_LIMIT,
  PROTO_GATE_TIME_NOT_READY,
};

// Determine whether the next block may start right now.
// - out_wait_sec: remaining wait time for PROTO_GATE_WAIT_3H.
// - out_next_block: next block index in the range 1..20.
ProtoStartGate protocol_check_start_gate(int* out_wait_sec, int* out_next_block);

bool protocol_is_session_paused();
bool protocol_is_session_active();
void protocol_handle_next_client();
void protocol_update_state();

// Legacy dB-offset API kept for compatibility.
void protocol_adjust_volume_offset(int dB_delta_x10);

// Master volume API using the 1..40 scale.
void protocol_set_master_volume_40(uint8_t v40);
void protocol_adjust_master_volume_40(int delta);

// Volume UI helpers.
bool    protocol_get_current_volume_percent_lr(uint8_t* outL, uint8_t* outR);
uint8_t protocol_get_current_volume_40();
void    protocol_commit_pending_volume();
