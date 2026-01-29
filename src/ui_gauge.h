#pragma once
#include <M5Unified.h>

enum class UiGaugeState : uint8_t {
  READY,     // headphone
  RUNNING,   // pause
  PAUSED,    // play
  COOLDOWN,  // hourglass
  DONE       // done check
};

struct UiGaugeLayout {
  int icon_x = 0;
  int icon_y = 0;
  int icon_w = 0;
  int icon_h = 0;
};

// Félkör gauge a kijelző KÖZÉPSŐ sávjában (TOPBAR és alsó kliens sáv között).
// - zöld ív: tréning (RUNNING/PAUSED/READY)
// - narancs ív: cooldown (COOLDOWN)
// - digitális idő: remaining_s alapján (MM:SS vagy HH:MM:SS)
// - középső ikon: state alapján (play/pause/hourglass/done/headphone)
//
// out_layout (opcionális): kitölti a középső ikon hitbox-át (touch-hoz).
// override_time_text (opcionális): ha nem nullptr, ezt írja ki a digitális idő helyett (pl. "--:--").
void ui_gauge_render(M5GFX& gfx,
                     UiGaugeState state,
                     uint32_t remaining_s,
                     uint32_t total_s,
                     UiGaugeLayout* out_layout = nullptr,
                     const char* override_time_text = nullptr,
                     uint16_t override_active_color = 0);

// Eldobja a gauge belső cache-ét. Használd állapotváltáskor
// (pl. fejhallgató be/ki), hogy a következő render garantáltan
// teljes újrarajzolás legyen és ne maradjanak "régi" pixelek.
void ui_gauge_invalidate();
