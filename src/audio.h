#pragma once
#include <Arduino.h>
#include "state.h"

// Audio kimeneti módok
enum AudioOutputType {
    OUTPUT_NONE = 0,
    OUTPUT_I2S,
    OUTPUT_A2DP
};

// Inicializálás és feladat indítása
void audio_setup();
void audio_start_core0_task(const DeviceConfig& cfg);
void audioTask(void *pvParameters);

// Vezérlő API
// true = a lejátszás kérése sikeresen sorba lett állítva
// false = blokkolva / queue full / nincs audio queue
bool audio_start_playback(const char *filename);
void audio_stop_playback();
// Soft pause/resume: a dekódert és a fájlpozíciót megtartja, így RESUME ugyanonnan folytat.
void audio_pause_playback();
void audio_resume_playback();

// I2S erőforrás felszabadítása (dekóder + output), hogy a beépített hangszórón
// (M5.Speaker) le tudjunk játszani promptokat ütközés/zaj nélkül.
void audio_release_output();
void audio_set_output_mode(AudioOutputType mode);
void audio_set_notch_filters(const bool filters[6]);
void audio_set_volume_dbfs(float dbfs);
// ÚJ: kalibráció – 0..100% DAC / kimeneti hangerő
void audio_set_volume_percent(uint8_t percent);

// Visszajelzés / állapot
AudioOutputType audio_get_output_type();
bool   audio_is_running();
bool   audio_is_paused();
// true, ha az előző hívás óta legalább egy track természetes módon lefutott.
// (STOP/PAUSE nem számít ide.)
bool   audio_take_track_ended_event();
bool   audio_is_bt_connected();
int    audio_get_headphone_battery();
String audio_get_bt_connected_name();

// Hardver állapot
bool   audio_headphone_inserted();

// „wired elérhető” = tényleges jack-in
static inline bool audio_has_wired_output() {
    return audio_headphone_inserted();
}
