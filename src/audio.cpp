#include "audio.h"
#include "audio_commands.h"
#include "runtime_state.h"
#include "i2c_bus.h"


// --- Anti-clipping soft limiter ---
static inline float softclip_approx(float x) {
  const float a = fabsf(x);
  return (a < 1e-6f) ? x : (x / (1.0f + a));
}

#include <Arduino.h>
#include <math.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>

#include <esp_system.h>

// ESP8266Audio (ESP32-n is használható)
#include <AudioFileSourceSD.h>
#include <AudioGeneratorWAV.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

// ES8388 (Module-Audio / Core2 jellegű felépítés)
#include "es8388.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// A queue-t a main.cpp hozza létre.
extern QueueHandle_t audioCommandQueue;

// AUDIO busz: Wire1, port 1
static constexpr int SYS_I2C_SDA_PIN = 32;  // Wire1 SDA
static constexpr int SYS_I2C_SCL_PIN = 33;  // Wire1 SCL

// I2S pinout ES8388-alapú jack modulhoz (pl. M5Stack Module Audio):
// BCK=19, LRCK=27, DOUT=2, DIN=34, MCLK=0.
// Megjegyzés: az ESP8266Audio AudioOutputI2S csak a BCK/LRCK/DOUT-ot állítja.
// Forrás: M5Stack m5-docs Module Audio Arduino Tutorial.
static constexpr int SYS_I2S_BCK_PIN  = 19;
static constexpr int SYS_I2S_LRCK_PIN = 27;
static constexpr int SYS_I2S_DOUT_PIN = 2;

// Core2 beépített hangszóró I2S pinout (fix: speaker=12/0/2)
static constexpr int SPK_I2S_BCK_PIN  = 12;
static constexpr int SPK_I2S_LRCK_PIN = 0;
static constexpr int SPK_I2S_DOUT_PIN = 2;

// -----------------------------------------------------------------------------
// I2C védelem + jack státusz cache
//  - több taskból érkező Wire hívások ütközése (Error 263) ellen
//  - ha az I2C olvasás elhasal, a legutóbbi ismert jack státuszt tartjuk meg
// -----------------------------------------------------------------------------
static bool g_hp_cached = false;
static uint32_t g_hp_cached_ms = 0;
static volatile bool g_need_codec_reroute = false;  // bus recovery után ES8388 újrakonfigurálás
static constexpr uint32_t HP_CACHE_MS_IDLE    = 1000;  // 1s poll idle közben
static constexpr uint32_t HP_CACHE_MS_PLAYING = 4500;  // 5s poll lejátszás közben (kevesebb Wire1 hiba)

// AXP192 speaker amp engedélyezés (Core2 beépített hangszóró)
static bool g_spk_amp_on = false;
static bool g_spk_amp_known = false; // csak akkor igaz, ha az utolsó AXP írás biztosan sikerült
static constexpr uint8_t AXP_ADDR = 0x34;
static constexpr uint8_t AXP_REG_SPK  = 0x94; // bit2 = speaker enable (Core2)
static constexpr uint8_t AXP_SPK_BIT  = 0x04;
static constexpr uint8_t AXP_REG_EXTEN = 0x90; // bit2 = BUS 5V / Module-Audio tápfeszültség
static constexpr uint8_t AXP_EXTEN_BIT = 0x04;

// AXP192 regiszter elérés M5Unified In_I2C API-n keresztül.
// M5Unified saját ESP-IDF I2C driverét használja (nem Arduino Wire),
// ezért Wire.begin() NEM szükséges és nem is szabad hívni mellé.
// Az i2c_lock mutex védi a hozzáférést a loop()/audioTask konkurencia ellen.
static bool axp_read_u8(uint8_t reg, uint8_t &val) {
  if (!i2c_lock(80)) return false;
  // readRegister8(addr, reg, freq) -> returns value directly (not via pointer)
  val = M5.In_I2C.readRegister8(AXP_ADDR, reg, 400000);
  i2c_unlock();
  return true;
}

static bool axp_write_u8(uint8_t reg, uint8_t val) {
  if (!i2c_lock(80)) return false;
  bool ok = M5.In_I2C.writeRegister8(AXP_ADDR, reg, val, 400000);
  i2c_unlock();
  return ok;
}

// FONTOS: ne legyen globális ES8388 példány, mert egyes driverek a konstruktorban
// I2C-t inicializálnak (0,0 pin esetén ez hibát okozhat már a setup() előtt).
static ES8388* g_es8388 = nullptr;

// --- Codec / kimenet állapot ---
static bool    g_codec_ready = false;
static uint8_t g_dac_mask    = AUDIO_DAC_OUT_NONE;

// Lejátszás állapotjelzők. Ezeket több alrész használja (pl. alternáló szűrő tick),
// ezért a definíciójuknak a hivatkozások előtt kell szerepelnie.
static volatile bool g_running = false;
static volatile bool g_paused  = false;

// I2S pinout nyilvántartás: HEADPHONE (Audio Module) vs SPEAKER (Core2 beépített)
static uint8_t g_i2s_pinout_mask = AUDIO_DAC_OUT_NONE;


// -----------------------------------------------------------------------------
// AudioOutputI2S kiegészítés: csatornánkénti (bal/jobb) szorzó a mintákra.
// A globális gain-t a base AudioOutputI2S (SetGain) kezeli, erre jön rá a per-channel szorzó.
// -----------------------------------------------------------------------------
// Kalibrációs/tréning segéd: fehérzaj esetén erőltetett szimmetria (dual-mono)
static volatile bool g_force_dual_mono = false;

// -----------------------------------------------------------------------------
// Alternating 2 kHz LP/HP filtering (music playback)
// -----------------------------------------------------------------------------
// Requirement:
//   - cutoff = 2000 Hz
//   - switch between low-pass and high-pass randomly every 0.25..2.00 s
// Notes:
//   - All music files are 44.1 kHz. We assume fs=44100 for coefficients.
//   - To avoid clicks at switching, we crossfade between LP and HP outputs
//     over a short window.

static bool g_alt_filter_enabled = true;

struct BiquadLR {
  // y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2]
  float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
  float a1 = 0.0f, a2 = 0.0f;
  // DF-II transposed state per channel
  float z1L = 0.0f, z2L = 0.0f;
  float z1R = 0.0f, z2R = 0.0f;

  inline void reset() {
    z1L = z2L = z1R = z2R = 0.0f;
  }

  inline float processL(float x) {
    float y = b0 * x + z1L;
    z1L = b1 * x - a1 * y + z2L;
    z2L = b2 * x - a2 * y;
    return y;
  }

  inline float processR(float x) {
    float y = b0 * x + z1R;
    z1R = b1 * x - a1 * y + z2R;
    z2R = b2 * x - a2 * y;
    return y;
  }
};

static BiquadLR g_bq_lpf;
static BiquadLR g_bq_hpf;

// Crossfade mixer: mix_lp=1 => pure LP, mix_lp=0 => pure HP
static volatile float g_fmix_lp = 1.0f;
static volatile float g_fmix_target = 1.0f;
static volatile float g_fmix_step = 0.0f;
static uint32_t g_next_filter_switch_ms = 0;
static constexpr uint32_t k_filter_min_ms = 250;
static constexpr uint32_t k_filter_max_ms = 2000;
static constexpr int k_filter_xfade_samples = 441;  // 10 ms @ 44.1 kHz

static bool g_alt_filter_ready = false;

static inline uint32_t rand_range_u32(uint32_t a, uint32_t b_inclusive) {
  // Arduino random(min, max) is [min, max), so +1 for inclusive.
  if (b_inclusive <= a) return a;
  return (uint32_t)random((long)a, (long)(b_inclusive + 1));
}

static void alt_filter_init_coeffs_44100_2k() {
  // RBJ Audio EQ Cookbook coefficients for f0=2000 Hz, Q=0.7071, fs=44100 Hz
  // Precomputed (normalized by a0).
  // LPF:
  g_bq_lpf.b0 = 0.01681915f;
  g_bq_lpf.b1 = 0.03363830f;
  g_bq_lpf.b2 = 0.01681915f;
  g_bq_lpf.a1 = -1.60109240f;
  g_bq_lpf.a2 = 0.66836894f;

  // HPF:
  g_bq_hpf.b0 = 0.81736500f;
  g_bq_hpf.b1 = -1.63473010f;
  g_bq_hpf.b2 = 0.81736500f;
  g_bq_hpf.a1 = -1.60109240f;
  g_bq_hpf.a2 = 0.66836894f;
}

static inline void alt_filter_reset_states() {
  g_bq_lpf.reset();
  g_bq_hpf.reset();
}

static inline void alt_filter_schedule_first(uint32_t now_ms) {
  // Random initial mode (LP or HP)
  bool start_lp = (rand_range_u32(0, 1) == 1);
  g_fmix_lp = start_lp ? 1.0f : 0.0f;
  g_fmix_target = g_fmix_lp;
  g_fmix_step = 0.0f;
  g_next_filter_switch_ms = now_ms + rand_range_u32(k_filter_min_ms, k_filter_max_ms);
}

static inline void alt_filter_trigger_switch(uint32_t now_ms) {
  // Toggle target and crossfade
  g_fmix_target = (g_fmix_target >= 0.5f) ? 0.0f : 1.0f;
  g_fmix_step = (g_fmix_target - g_fmix_lp) / (float)k_filter_xfade_samples;
  g_next_filter_switch_ms = now_ms + rand_range_u32(k_filter_min_ms, k_filter_max_ms);
}

static inline void alt_filter_on_play_start(uint32_t now_ms) {
  if (!g_alt_filter_enabled || !g_alt_filter_ready) return;
  alt_filter_reset_states();
  alt_filter_schedule_first(now_ms);
}

static inline void alt_filter_on_play_stop() {
  // Keep last mix value; just stop switching.
  g_fmix_step = 0.0f;
  g_next_filter_switch_ms = 0;
}

static inline void alt_filter_tick(uint32_t now_ms) {
  if (!g_alt_filter_enabled || !g_alt_filter_ready) return;
  // Only switch while music is running and not paused.
  if (!g_running || g_paused) return;
  if (g_next_filter_switch_ms == 0) {
    alt_filter_schedule_first(now_ms);
    return;
  }
  if ((int32_t)(now_ms - g_next_filter_switch_ms) >= 0) {
    alt_filter_trigger_switch(now_ms);
  }
}

// -----------------------------------------------------------------------------



// Notch filter állapot (DSP későbbi lépés)
static bool g_notch_filters[7] = {false, false, false, false, false, false, false};

// --- Notch (lyuk) biquad implementáció (Q=4) ---
struct NotchBiquad {
  float b0=1.0f, b1=0.0f, b2=0.0f, a1=0.0f, a2=0.0f;
  // Két csatorna külön állapottal (L/R)
  float z1L=0.0f, z2L=0.0f;
  float z1R=0.0f, z2R=0.0f;

  inline void reset() { z1L=z2L=z1R=z2R=0.0f; }

  inline float processL(float x) {
    // Direct Form II Transposed
    float y = b0*x + z1L;
    z1L = b1*x - a1*y + z2L;
    z2L = b2*x - a2*y;
    return y;
  }
  inline float processR(float x) {
    float y = b0*x + z1R;
    z1R = b1*x - a1*y + z2R;
    z2R = b2*x - a2*y;
    return y;
  }
};

static bool       g_notch_enabled = false;
static NotchBiquad g_bq_notch1;
static NotchBiquad g_bq_notch2;

static inline float notch_freq_for_index(int idx) {
  // Index sorrend kompatibilitás miatt:
  // 0:1k, 1:1.5k, 2:2k, 3:3k, 4:4k, 5:8k, 6:750
  switch (idx) {
    case 0: return 1000.0f;
    case 1: return 1500.0f;
    case 2: return 2000.0f;
    case 3: return 3000.0f;
    case 4: return 4000.0f;
    case 5: return 8000.0f;
    case 6: return  750.0f;
    default: return 0.0f;
  }
}

static inline void biquad_design_notch(NotchBiquad& bq, float f0, float Q, float fs) {
  if (!(f0 > 0.0f) || !(fs > 0.0f) || f0 >= (fs * 0.49f)) {
    // bypass
    bq.b0 = 1.0f; bq.b1 = 0.0f; bq.b2 = 0.0f; bq.a1 = 0.0f; bq.a2 = 0.0f;
    bq.reset();
    return;
  }

  const float w0 = 2.0f * 3.14159265358979323846f * (f0 / fs);
  const float cw = cosf(w0);
  const float sw = sinf(w0);
  const float alpha = sw / (2.0f * Q);

  // RBJ notch
  float b0 = 1.0f;
  float b1 = -2.0f * cw;
  float b2 = 1.0f;
  float a0 = 1.0f + alpha;
  float a1 = -2.0f * cw;
  float a2 = 1.0f - alpha;

  // normalize
  bq.b0 = b0 / a0;
  bq.b1 = b1 / a0;
  bq.b2 = b2 / a0;
  bq.a1 = a1 / a0;
  bq.a2 = a2 / a0;
  bq.reset();
}


class AudioOutputI2S_LR : public AudioOutputI2S {
 public:
  using AudioOutputI2S::AudioOutputI2S;

  void SetLRMul(float l, float r) {
    _mulL = l; _mulR = r;
    if (_mulL < 0) _mulL = 0;
    if (_mulR < 0) _mulR = 0;
  }

  virtual bool ConsumeSample(int16_t sample[2]) override {
    // Kalibrációs fehérzaj esetén erőltetett szimmetria (dual-mono).
    // A cél: a zaj ne "húzzon" balra/jobbra sem mono WAV, sem L/R gain eltérés miatt.
    if (g_force_dual_mono) {
      const float m = (_mulL + _mulR) * 0.5f;
      int32_t mono = (int32_t)lrintf((float)sample[0] * m);
      if (mono > 32767) mono = 32767;
      if (mono < -32768) mono = -32768;
      int16_t s2[2] = { (int16_t)mono, (int16_t)mono };
      return AudioOutputI2S::ConsumeSample(s2);
    }

    // Apply per-channel gain first.
    float lf = (float)sample[0] * _mulL;
    float rf = (float)sample[1] * _mulR;

    // Optional Berard-style alternating filtering (LP/HP @2kHz) for music.
    if (g_alt_filter_enabled && g_alt_filter_ready) {
      // Smooth crossfade when switching modes to avoid clicks.
      if (g_fmix_step != 0.0f) {
        g_fmix_lp += g_fmix_step;
        if ((g_fmix_step > 0.0f && g_fmix_lp >= g_fmix_target) ||
            (g_fmix_step < 0.0f && g_fmix_lp <= g_fmix_target)) {
          g_fmix_lp = g_fmix_target;
          g_fmix_step = 0.0f;
        }
      }

      const float mixLP = g_fmix_lp;
      const float mixHP = 1.0f - mixLP;
      const float lpL = g_bq_lpf.processL(lf);
      const float hpL = g_bq_hpf.processL(lf);
      const float lpR = g_bq_lpf.processR(rf);
      const float hpR = g_bq_hpf.processR(rf);
      lf = lpL * mixLP + hpL * mixHP;
      rf = lpR * mixLP + hpR * mixHP;
    }



// Notch (lyuk) szűrés: legfeljebb két notch egymás után, Q=4
if (g_notch_enabled) {
  lf = g_bq_notch1.processL(lf);
  rf = g_bq_notch1.processR(rf);
  lf = g_bq_notch2.processL(lf);
  rf = g_bq_notch2.processR(rf);
}

    // Headroom + soft limit to reduce crackle on loud peaks (clipping).
    constexpr float HEADROOM = 0.85f;  // keep some digital headroom
    lf *= HEADROOM;
    rf *= HEADROOM;
    lf = softclip_approx(lf / 32768.0f) * 32768.0f;
    rf = softclip_approx(rf / 32768.0f) * 32768.0f;

    int32_t l = (int32_t)lrintf(lf);
    int32_t r = (int32_t)lrintf(rf);
    if (l > 32767) l = 32767; if (l < -32768) l = -32768;
    if (r > 32767) r = 32767; if (r < -32768) r = -32768;
    int16_t s2[2] = { (int16_t)l, (int16_t)r };
    return AudioOutputI2S::ConsumeSample(s2);
  }

 private:
  float _mulL = 1.0f;
  float _mulR = 1.0f;
};

static AudioOutputI2S_LR* g_i2s = nullptr;  // must be declared before pinout switching
static void i2s_set_pinout_for_mask(uint8_t mask) {
  if (!g_i2s) return;

  // Csak akkor kell váltani, ha tényleg változott.
  if (g_i2s_pinout_mask == mask) return;

  // SPEAKER -> Core2 belső I2S pinout; minden más -> Audio Module (HEADPHONE)
  if (mask == AUDIO_DAC_OUT_SPEAKER) {
    Serial.printf("[AUDIO] I2S pinout -> SPEAKER (%d/%d/%d)\n", SPK_I2S_BCK_PIN, SPK_I2S_LRCK_PIN, SPK_I2S_DOUT_PIN);
    g_i2s->SetPinout(SPK_I2S_BCK_PIN, SPK_I2S_LRCK_PIN, SPK_I2S_DOUT_PIN);
  } else {
    Serial.printf("[AUDIO] I2S pinout -> HEADPHONE (%d/%d/%d)\n", SYS_I2S_BCK_PIN, SYS_I2S_LRCK_PIN, SYS_I2S_DOUT_PIN);
    g_i2s->SetPinout(SYS_I2S_BCK_PIN, SYS_I2S_LRCK_PIN, SYS_I2S_DOUT_PIN);
  }

  g_i2s_pinout_mask = mask;
  delay(2);
}

static AudioFileSourceSD* g_file = nullptr;
static AudioGenerator*    g_dec  = nullptr;


static AudioOutputType g_output_type = OUTPUT_I2S;

// Hangerő (log alapján): 20%->0.0158; 48%->0.0676; 90%->0.5957
static float g_gain = 0.0676f; // default ~48%
static float g_lr_mul_l = 1.0f;
static float g_lr_mul_r = 1.0f;

static inline float percent_to_gain(uint8_t p) {
  float x = (float)p / 100.0f;
  return powf(10.0f, -2.251f * (1.0f - x));
}


// Track-ended flag
static volatile bool g_track_ended = false;
static char g_now_path[AUDIO_CMD_PATH_MAX] = {0};

// If the SD read / decoder fails mid-track, we must NOT raise a normal "track ended"
// event because that makes the protocol advance to the next track (appears as a track jump).
// Instead: retry the SAME track a couple of times.
static bool     g_retry_pending = false;
static uint8_t  g_retry_count  = 0;
static uint32_t g_retry_due_ms = 0;

// SD kártya (Core2)
// -----------------------------------------------------------------------------
// A régi stabil firmware explicit SD.begin()-t használt. A V3 stabilizálásban
// ez kimaradt, ezért a /musics nem volt elérhető.
// Core2 tipikus pinout: SCK=18, MISO=38, MOSI=23, CS=4.
static bool g_sd_ok = false;
static unsigned long g_sd_last_fail_ms = 0;
static constexpr unsigned long SD_RETRY_COOLDOWN_MS = 10000UL; // 10s között próbálkozunk újra

bool audio_sd_is_mounted() {
  if (!g_sd_ok) return false;
  return (SD.cardType() != CARD_NONE);
}

bool audio_sd_begin() {
  if (audio_sd_is_mounted()) return true;

  // Cooldown: ne próbálkozzunk 10mp-nél sűrűbben (blokkoló SPI init elkerülése)
  unsigned long now = millis();
  if (g_sd_last_fail_ms > 0 && (now - g_sd_last_fail_ms) < SD_RETRY_COOLDOWN_MS) {
    return false;
  }

  constexpr int SD_SCK  = 18;
  constexpr int SD_MISO = 38;
  constexpr int SD_MOSI = 23;
  constexpr int SD_CS   = 4;

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  // Első próba: 4 MHz (lassú de megbízható minden kártyával)
  if (!SD.begin(SD_CS, SPI, 4000000)) {
    // Második próba: 25 MHz (gyorsabb kártyákhoz)
    SD.end();
    delay(50);
    if (!SD.begin(SD_CS, SPI, 25000000)) {
      Serial.println("[AUDIO] SD.begin FAIL");
      g_sd_ok = false;
      g_sd_last_fail_ms = millis();
      return false;
    }
  }

  if (SD.cardType() == CARD_NONE) {
    Serial.println("[AUDIO] SD nincs behelyezve / nem olvasható");
    g_sd_ok = false;
    g_sd_last_fail_ms = millis();
    return false;
  }

  g_sd_ok = true;
  Serial.printf("[AUDIO] SD OK (%.0f MB)\n", (float)SD.totalBytes() / 1048576.0f);
  return true;
}

// -----------------------------------------------------------------------------
// AXP192 (hangszóró erősítő EN - GPIO2)
// Core2: AXP192 addr: 0x34, GPIO2 output control: 0x94, bit2
// -----------------------------------------------------------------------------
static void axp192_speaker_en(bool enable)
{
  // Core2: AXP192 reg 0x94 bit2 (0x04) -> speaker amp enable.
  // E nélkül a beépített hangszóró jellemzően néma.
  // Fontos: az I2C (AXP) tranzakció időnként elhasalhat (pl. Error 263).
  // Ilyenkor nem szabad "elhinni", hogy átállt az állapot, mert később
  // nem próbáljuk újra, és a hangszóró erősítő beragadhat ON állapotban
  // -> sistergés a fejhallgatós lejátszás közben.
  if (g_spk_amp_known && (enable == g_spk_amp_on)) return;

  uint8_t v = 0;
  if (!axp_read_u8(AXP_REG_SPK, v)) {
    // ha nem tudjuk olvasni, akkor próbáljuk vakon írni a kívánt állapotot
    uint8_t nv = enable ? AXP_SPK_BIT : 0;
    if (axp_write_u8(AXP_REG_SPK, nv)) {
      g_spk_amp_on = enable;
      g_spk_amp_known = true;
      delay(3);
      return;
    }
    // sikertelen írás -> maradjon "ismeretlen", hogy újra próbálkozhassunk
    g_spk_amp_known = false;
    delay(3);
    return;
  }

  uint8_t nv = enable ? (uint8_t)(v | AXP_SPK_BIT) : (uint8_t)(v & ~AXP_SPK_BIT);
  if (axp_write_u8(AXP_REG_SPK, nv)) {
    g_spk_amp_on = enable;
    g_spk_amp_known = true;
    // kis késleltetés a pattogás csökkentéséhez
    delay(3);
    return;
  }

  // sikertelen írás -> maradjon "ismeretlen", hogy következő váltásnál újra próbáljuk
  g_spk_amp_known = false;
  delay(3);
}


// -----------------------------------------------------------------------------
// ES8388 DAC kimenet
// -----------------------------------------------------------------------------
// Megjegyzés: a M5Core2-ben a fejhallgató tipikusan az ES8388 OUT1-en lóg,
// a beépített hangszóró pedig OUT2-n (AXP192 amp engedélyezéssel).
// A használt ES8388 driverben nincs DAC_OUTPUT_NONE, ezért a "NONE"-t úgy
// valósítjuk meg, hogy az OUT2-t választjuk, de az erősítőt kikapcsoljuk.
static uint8_t g_dac_route = AUDIO_DAC_OUT_NONE;
static bool    g_dac_cache_invalid = false;  // ha true: apply_dac_output_hw teljes újraírást végez
static bool    g_module_powered    = true;   // AXP192 EXTEN + ES8388 tápállapot
static bool    g_codec_muted = false;

static void apply_dac_output_hw(uint8_t mask)
{
  if (!g_codec_ready || !g_es8388) return;

  // IMPORTANT:
  // ES8388 is configured over I2C. Runtime I2C glitches (we have seen Wire
  // Error 263) can leave L/R related registers out-of-sync (e.g. only one
  // channel volume updated, or output route partially applied). This is the
  // root cause of the "one side much louder" instability.
  //
  // Strategy here:
  //  1) Serialize ALL ES8388 writes with the global I2C mutex.
  //  2) Minimize repeated writes (only apply when a value actually changes).
  //  3) When we must write, retry a few times.
  static uint8_t s_last_mask_for_codec  = 0xFF;
  static uint8_t s_last_mask_for_pinout = 0xFF;
  static uint8_t s_last_dacVol          = 0xFF;

  // Gain staging / max headroom:
  // - Fejhallgató (OUT1): engedjük a codec DAC-ját közel maximumra, hogy a 85 dB SPL
  //   kalibráció elérhető legyen.
  // - Hangszóró (OUT2): maradjon konzervatívabb.
  // Megjegyzés: a setDACVolume() a használt ES8388 driverben 0..100 skálát vár.
  uint8_t dacVol = 60;
    // DEMO SAFE: ha nem változott sem a route mask, sem a cél DAC vol, akkor ne írjunk I2C-t.
  // UI/menu váltások közben ez rengeteget csökkenti az I2C terhelést.
  if (!g_dac_cache_invalid && mask == s_last_mask_for_codec && dacVol == s_last_dacVol) {
    // pinout-ot se piszkáljuk feleslegesen
    return;
  }
  g_dac_cache_invalid = false;  // egy teljes újraírás után töröljük a flaget
  if (mask == AUDIO_DAC_OUT_HEADPHONE) dacVol = 80;  // reduced to avoid analog clipping at loud peaks
  else if (mask == AUDIO_DAC_OUT_SPEAKER) dacVol = 60;
  else if (mask == AUDIO_DAC_OUT_ALL) dacVol = 80;
  else dacVol = 60; // NONE

  // A DAC útvonalváltás önmagában kevés: a fizikai I2S pinout-ot is
  // át kell kapcsolni a megfelelő csatlakozóra.
  // FONTOS: ezt csak akkor tegyük meg, ha tényleg változott a mask,
  // különben minden hangerő lépésnél újra kiírjuk / átkapcsoljuk, ami
  // sercenést és felesleges terhelést okozhat.
  if (mask != s_last_mask_for_pinout) {
    i2s_set_pinout_for_mask(mask);
    s_last_mask_for_pinout = mask;
  }

  // ALAPELV: egyszerre csak az egyik legyen aktív
  // - HEADPHONE -> OUT1
  // - SPEAKER   -> OUT2
  // - NONE      -> NONE
  // - ALL       -> ALL (debug)
  // ES8388 writes under I2C mutex + retry.
  // AUDIO busz mutex (Wire1) - csak audioTask/CORE1 hívja, soha nem ütközik a rendszer busszal
  const bool locked = i2c_audio_lock(200);
if (!locked) {
  Serial.println("[I2C-AUDIO] ERROR: lock timeout in apply_dac_output_hw() - skipping codec writes");
  if (g_i2s && g_running && !g_paused) {
    g_i2s->SetGain(g_gain);
  }
  return;
}

  // Apply DAC volume only if needed (avoids unnecessary I2C writes).
  if (dacVol != s_last_dacVol) {
    for (int attempt = 0; attempt < 3; attempt++) {
      if (g_es8388->setDACVolume(dacVol)) {
        s_last_dacVol = dacVol;
        break;
      }
      delay(2);
    }
  }

  // Apply output route only if mask changed.
  if (mask != s_last_mask_for_codec) {
    es_dac_output_t out = DAC_OUTPUT_OUT1;
    bool speaker_en = false;
    if (mask == AUDIO_DAC_OUT_HEADPHONE) {
      out = DAC_OUTPUT_OUT1;
      speaker_en = false;
    } else if (mask == AUDIO_DAC_OUT_SPEAKER) {
      out = DAC_OUTPUT_OUT2;
      speaker_en = true;
    } else if (mask == AUDIO_DAC_OUT_ALL) {
      out = DAC_OUTPUT_ALL;
      speaker_en = true;
    } else {
      // NONE: emulate DAC_OUTPUT_NONE by selecting OUT2 (headphone is on OUT1)
      // and keep the speaker amplifier OFF.
      out = DAC_OUTPUT_OUT2;
      speaker_en = false;
    }
    // Speaker amp enable is not I2C, but keep it consistent with route.
    axp192_speaker_en(speaker_en);

    for (int attempt = 0; attempt < 3; attempt++) {
      if (g_es8388->setDACOutput(out)) {
        s_last_mask_for_codec = mask;
        break;
      }
      delay(2);
    }
  }

  i2c_audio_unlock();
}

// Bus recovery után: NONE -> mask sorrendben hívja apply_dac_output_hw-t,
// hogy a cached route-ot invalidálja és biztosan kiírja az ES8388 regisztereket.
static void apply_dac_output_hw_force(uint8_t mask)
{
  apply_dac_output_hw(AUDIO_DAC_OUT_NONE);  // cache invalidate
  apply_dac_output_hw(mask);                // tényleges route
}

static void apply_dac_output(uint8_t mask)
{
  // Ez a publikus "route" – mute esetén megőrizzük, és csak hardveresen némítunk.
  g_dac_route = mask;
  g_dac_mask  = mask;
  apply_dac_output_hw(g_codec_muted ? AUDIO_DAC_OUT_NONE : mask);
}

// ---- segéd: kiterjesztés ----
static bool ends_with_ci(const char* s, const char* suf)
{
  if (!s || !suf) return false;
  size_t ls = strlen(s), lf = strlen(suf);
  if (lf > ls) return false;
  s += (ls - lf);
  for (size_t i = 0; i < lf; i++) {
    char a = tolower((unsigned char)s[i]);
    char b = tolower((unsigned char)suf[i]);
    if (a != b) return false;
  }
  return true;
}

static bool path_is_prompts(const char* path)
{
  return (path && strncmp(path, "/prompts/", 9) == 0);
}

static bool path_is_testnoise(const char* path)
{
  // Calibration/test noise should ALWAYS be forced to dual-mono so that
  // a mono file (or an imbalanced stereo file) cannot produce L/R mismatch.
  if (!path) return false;
  return (strncmp(path, "/whitenoise/", 11) == 0) || (strncmp(path, "/pinknoise/", 10) == 0);
}

static void cleanup_decoder()
{
  if (g_dec) {
    g_dec->stop();
    delete g_dec;
    g_dec = nullptr;
  }
  if (g_file) {
    delete g_file;
    g_file = nullptr;
  }
  g_running = false;
  g_paused  = false;

  // Stop filter transitions when playback stops.
  g_fmix_step = 0.0f;
}

// Compatibility helper used by earlier patches.
// cleanup_decoder() already stops and deletes decoder/file safely.
static inline void stop_and_cleanup_decoder() { cleanup_decoder(); }

static void ensure_i2s_output()
{
  if (!g_i2s) {
    // ESP8266Audio: a 2. paraméter ESP32-n belső DAC módot is jelölhet.
    // Külső I2S (ES8388) esetén hagyjuk az alapértelmezett módot.
    // Eredeti, működő konstruktor: port=0, alapértelmezett mód.
    // A SetPinout() hívás UTÁN állítjuk a pineket (19/27/2 headphone, 12/0/2 speaker).
    // FONTOS: explicit EXTERNAL_I2S mód + dma_buf_count paraméter megadása
    // ütközik a SetPinout() hívással és sercegést okoz – ezért csak port=0 kell.
    // FONTOS: csak port=0 (single arg) – ez EXTERNAL_I2S módot és default 8 DMA buffert ad.
    // INTERNAL_DAC mód + SetPinout() kombináció I2S driver konfliktust okoz -> néma kimenet.
    // A DMA headroom növelést az SPI mutex timeout prioritásával oldjuk meg (audio=500ms, ui=8ms).
    // 3 argumentum: port=0, output_mode=0 (EXTERNAL_I2S), dma_buf_count=16.
    // A 4. paramétert (bits_per_sample) NEM adjuk meg -> marad az alapértelmezett 16.
    // 16 DMA buffer x 512 byte ≈ 46ms headroom @ 44.1kHz –
    // fedezi a training képernyő első teljes újrarajzolásának idejét.
    // 16 DMA buffer x 512 byte = 8KB, ~46ms @ 44.1kHz
    // A Wire1 poll már külön CORE0 taskban van -> nem blokkolja az audioTask-ot -> 16 elég.
    g_i2s = new AudioOutputI2S_LR(0, 0, 20);  // 20 buf x 512B = 10KB DMA, ~57ms headroom
    g_i2s->SetLRMul(1.0f, 1.0f);
    g_i2s->SetGain(0.0f);              // induláskor némítunk, majd fade-in
  }

  // A pinoutot mindig az aktuális DAC útvonal szerint állítjuk.
  // (A route váltáskor külön is meghívjuk, de initnél is legyen rendben.)
  i2s_set_pinout_for_mask(g_dac_mask);
}

static void start_playback_internal(const char* path)
{
  // Make sure internal speaker amp is off to avoid hiss during headphone playback
  M5.Speaker.end();
  // debug: mentsük el, mi az aktuális track (logoláshoz)
  strncpy(g_now_path, path, sizeof(g_now_path) - 1);
  g_now_path[sizeof(g_now_path) - 1] = 0;
  cleanup_decoder();
  // Heap diagnosztika: DMA malloc előtt logoljuk a szabad heap-et
  Serial.printf("[AUDIO] Free heap before I2S init: %u bytes\n", ESP.getFreeHeap());

  ensure_i2s_output();

  // SD kártya mount – különben SD.exists / AudioFileSourceSD elhasal.
  audio_sd_begin();

  // V3: a zene csak vezetékes fejhallgatón menjen.
  // Fejhallgató ellenőrzés: CACHE-t használunk, nem közvetlen Wire1 olvasást!
  // audio_headphone_inserted() Wire1.requestFrom() hívása közvetlenül a track start
  // közepén (g_running=false) előidézi a Wire1 bus recovery-t -> ESP-IDF mutex deadlock.
  // A cache 2s-enként frissül a hp poll által -> teljesen megbízható arra, hogy
  // a track indítás pillanatában be van-e dugva a fejhallgató.
  if (!path_is_prompts(path) && !audio_headphone_cached()) {
    Serial.println("[AUDIO] Nincs vezetékes fejhallgató (cache) -> zene tiltva");
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  // Kalibrációs fehérzaj: legyen garantáltan szimmetrikus (dual-mono),
  // hogy mono WAV, rosszul exportált stereo, vagy maradék L/R gain különbség se húzza el.
  g_force_dual_mono = path_is_testnoise(path);

  // prompts -> hangszóró (OUT2), minden más -> fejhallgató (OUT1)
  if (path_is_prompts(path)) {
    apply_dac_output(AUDIO_DAC_OUT_SPEAKER);
  } else {
    apply_dac_output(AUDIO_DAC_OUT_HEADPHONE);
  }

  if (!SD.exists(path)) {
    Serial.printf("[AUDIO] Nem találom: %s\n", path);
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  g_file = new AudioFileSourceSD(path);

  // Közvetlen SD olvasás (AudioFileSourceBuffer nélkül).
  // Az AudioFileSourceBuffer az ESP32-n belső FreeRTOS taszkot indít az aszinkron feltöltéshez.
  // Ez prioritás inverzió deadlockot okoz: az audioTask (pri 5) vár a BufferTask (pri 1)
  // szemafórjára, de a BufferTask soha nem kap CPU-t -> teljes fagy ~5s után.
  // A közvetlen SD olvasás biztonságos: az I2S DMA és az audioTask vTaskDelay(5ms)
  // elegendő időt ad az SD SPI hozzáféréshez a display renderelések között.
  AudioFileSource* src = g_file;

  if (ends_with_ci(path, ".wav")) {
    g_dec = new AudioGeneratorWAV();
  } else if (ends_with_ci(path, ".mp3")) {
    g_dec = new AudioGeneratorMP3();
  } else {
    Serial.printf("[AUDIO] Ismeretlen kiterjesztés: %s\n", path);
    cleanup_decoder();
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  // fade-in: először 0 gain, majd pár lépésben fel
  g_i2s->SetGain(0.0f);

  if (!g_dec->begin(src, g_i2s)) {
    Serial.printf("[AUDIO] Decoder begin FAIL: %s\n", path);
    cleanup_decoder();
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  g_running = true;
  g_paused  = false;
  g_track_ended = false;

  // Start alternating LP/HP filtering only for music (not for prompts).
  if (!path_is_prompts(path) && g_alt_filter_enabled && g_alt_filter_ready) {
    alt_filter_reset_states();
    alt_filter_schedule_first(millis());
  }

  // nagyon gyors fade-in (pop/pukkanás ellen)
  const int steps = 10;
  for (int i = 1; i <= steps; i++) {
    float gg = g_gain * (float)i / (float)steps;
    g_i2s->SetGain(gg);
    delay(8);
  }

  Serial.printf("[AUDIO] Lejátszás ELINDULT: %s (gain=%.4f, dac_route=%u)\n",
                path, g_gain, (unsigned)g_dac_route);
  const char* rn = (g_dac_route == AUDIO_DAC_OUT_SPEAKER) ? "SPEAKER (OUT2)" :
                   (g_dac_route == AUDIO_DAC_OUT_HEADPHONE) ? "HEADPHONE (OUT1)" :
                   "MUTE";
  Serial.printf("[AUDIO] Route=%s, gain=%.4f\n", rn, g_gain);
}

static void pause_internal()
{
  if (!g_running) return;
  // Rövid fade-out: elkerüli az abrupt muting click-et
  if (g_i2s) {
    const float step = g_gain / 8.0f;
    for (int i = 7; i >= 0; i--) {
      g_i2s->SetGain(step * i);
      vTaskDelay(pdMS_TO_TICKS(3));
    }
    g_i2s->SetGain(0.0f);
  }
  g_paused = true;
}

static void resume_internal()
{
  if (!g_running) return;
  g_paused = false;
  // Rövid fade-in: elkerüli az abrupt resume click-et
  if (g_i2s) {
    const float step = g_gain / 8.0f;
    for (int i = 1; i <= 8; i++) {
      g_i2s->SetGain(step * i);
      vTaskDelay(pdMS_TO_TICKS(3));
    }
    g_i2s->SetGain(g_gain);
  }
}

static void stop_internal()
{
  cleanup_decoder();
  if (g_i2s) g_i2s->SetGain(0.0f);
  apply_dac_output(AUDIO_DAC_OUT_NONE);
  g_track_ended = false;
}

void audio_setup()
{
  // Ensure internal speaker is OFF; prompts use M5.Speaker separately.
  M5.Speaker.end();
  Serial.println("[AUDIO] audio_setup()");
  i2c_bus_init();        // rendszer busz (Wire, port 0)
  i2c_audio_bus_init();  // audio busz (Wire1, port 1)
  // SD mount korán: a /musics listázás és a lejátszás is ezt használja.
  // Ha nincs SD, a protokoll majd jelez.
  audio_sd_begin();

  // FIX #2: Az ES8388 allokálást és init-et egyetlen mutex-en belül végezzük.
  // Korábban a new ES8388() hívás a mutex megszerzése ELŐTT is megtörtént,
  // ami védetlen Wire forgalmat okozhatott boot közben.
  if (!i2c_audio_lock(200)) {
    Serial.println("[I2C-AUDIO] ERROR: can't lock bus for ES8388 init");
    g_codec_ready = false;
    return;
  }

  if (!g_es8388) {
    g_es8388 = new ES8388(&Wire1, SYS_I2C_SDA_PIN, SYS_I2C_SCL_PIN);
  }
  if (!g_es8388) {
    Serial.println("[AUDIO] ES8388 alloc FAIL");
    g_codec_ready = false;
    i2c_audio_unlock();
    return;
  }

  g_codec_ready = g_es8388->init();
  if (!g_codec_ready) {
    Serial.println("[AUDIO] ES8388 init FAIL");
    i2c_audio_unlock();
    return;
  }

  g_module_powered = true;
  Serial.println("[AUDIO] ES8388 init OK");

  // Boot-kor explicit EXTEN bekapcsolás: az AXP192 regiszter egy korábbi power_down()
  // után kikapcsolt állapotban maradhat (pl. normál tréning végén). Biztosítjuk hogy
  // az analóg kimenet tápja valóban be legyen kapcsolva.
  {
    uint8_t exten_val = 0;
    if (axp_read_u8(AXP_REG_EXTEN, exten_val)) {
      if (!(exten_val & AXP_EXTEN_BIT)) {
        axp_write_u8(AXP_REG_EXTEN, exten_val | AXP_EXTEN_BIT);
        delay(50); // stabilizálódás
        Serial.println("[AUDIO] AXP192 EXTEN was OFF -> turned ON at boot");
      } else {
        Serial.println("[AUDIO] AXP192 EXTEN already ON");
      }
    }
  }

  // Fejhallgató státusz egyszer leolvasva boot után.
  // Nincs szükség periodikus pollra – csak power_up() híváskor kell újra.
  i2c_audio_unlock();  // unlock before HP read (uses same Wire1 lock internally)
  audio_headphone_inserted();
  Serial.printf("[AUDIO] HP state at boot: %s\n", g_hp_cached ? "HEADPHONE" : "SPEAKER");
  // Re-lock for remaining setup (caller expects it locked)
  i2c_audio_lock(200);
  g_es8388->setDACVolume(60);
  g_es8388->setADCVolume(100);
  g_es8388->setBitsSample(ES_MODULE_DAC, BIT_LENGTH_16BITS);
  g_es8388->setSampleRate(SAMPLE_RATE_44K);

  i2c_audio_unlock();

  // induláskor legyen teljes csend
  apply_dac_output(AUDIO_DAC_OUT_NONE);

  // Prepare alternating LP/HP filter coefficients (44.1 kHz, 2 kHz cutoff)
  // and seed RNG for random switching intervals.
  alt_filter_init_coeffs_44100_2k();
  g_alt_filter_ready = true;
  randomSeed(esp_random());
}

void audioTask(void* pv)
{
  (void)pv;
  Serial.printf("[AUDIO] task indul core=%d, stack=%u\n",
               xPortGetCoreID(), uxTaskGetStackHighWaterMark(NULL) * 4);

  AudioCommand cmd;
  uint32_t g_last_decoder_ok_ms = 0;  // audio watchdog: utolsó sikeres decoder loop() időbélyeg

  for (;;) {
    // parancsok
    while (audioCommandQueue && xQueueReceive(audioCommandQueue, &cmd, 0) == pdTRUE) {
      switch (cmd.type) {
        case CMD_PLAY:
          // new track => reset retry state
          g_retry_pending = false;
          g_retry_count = 0;
          start_playback_internal(cmd.path);
          rt_set_audio_playback(true, false, g_dac_route, g_gain);
          break;

        case CMD_STOP:
          stop_internal();
          rt_set_audio_playback(false, false, g_dac_route, g_gain);
          break;

        case CMD_PAUSE:
          pause_internal();
          rt_set_audio_playback(true, true, g_dac_route, g_gain);
          break;

        case CMD_RESUME:
          resume_internal();
          rt_set_audio_playback(true, false, g_dac_route, g_gain);
          break;

        case CMD_SET_OUTPUT:
          g_output_type = (AudioOutputType)cmd.output_type;
          break;

        case CMD_SET_DAC_OUTPUT:
          apply_dac_output(cmd.dac_mask);
          break;

        case CMD_SET_VOLUME_PERCENT: {
  uint8_t p = cmd.volume_percent;
  if (p > 100) p = 100;

  // DEMO-SAFE GUARD:
  // oldalváltáskor/web UI initnél gyakran "5%" megy ki véletlenül -> ez némulásnak tűnik
  if (g_running && !g_paused && !cmd.force_volume) {
    // ha épp szól a zene és hirtelen nagyon alacsonyra tekerne (<=5%), ignoráljuk
    if (p <= 5) {
      Serial.printf("[AUDIO] IGNORE suspicious volume %u%% during playback (web/page init?)\n", p);
      // biztosítsuk, hogy nem maradunk némán
      if (g_i2s) g_i2s->SetGain(g_gain);
      break;
    }
  }

  g_gain = percent_to_gain(p);
  g_lr_mul_l = 1.0f;
  g_lr_mul_r = 1.0f;
  if (g_i2s) g_i2s->SetLRMul(g_lr_mul_l, g_lr_mul_r);

  Serial.printf("[AUDIO] Requested volume: %u%% -> base_gain=%.4f (LR=1.00/1.00)\n", p, g_gain);
  if (g_i2s && g_running && !g_paused) g_i2s->SetGain(g_gain);
} break;

        
        case CMD_SET_VOLUME_LR_PERCENT: {
          uint8_t pl = cmd.volume_percent_l;
          uint8_t pr = cmd.volume_percent_r;
          if (pl > 100) pl = 100;
          if (pr > 100) pr = 100;

          // ---- DEMO SAFE GUARD ----
  // Ha épp szól a zene és a web hirtelen 5%-ot küld oldalváltáskor,
  // ne engedjük némára rántani.
  if (g_running && !g_paused) {
    if (pl <= 5 && pr <= 5) {
      Serial.printf("[AUDIO] IGNORE suspicious LR volume L=%u%% R=%u%% during playback\n", pl, pr);
      if (g_i2s) g_i2s->SetGain(g_gain);
      break;
    }
  }
  // --------------------------

          float gl = percent_to_gain(pl);
          float gr = percent_to_gain(pr);
          float base = (gl > gr) ? gl : gr;

          g_gain = base;
          if (base <= 0.000001f) {
            g_lr_mul_l = 0.0f;
            g_lr_mul_r = 0.0f;
          } else {
            g_lr_mul_l = gl / base;
            g_lr_mul_r = gr / base;
          }

          if (g_i2s) {
            g_i2s->SetLRMul(g_lr_mul_l, g_lr_mul_r);
          }

          Serial.printf("[AUDIO] Requested volume LR: L=%u%% R=%u%% -> base_gain=%.4f (LR=%.3f/%.3f)\n",
                        pl, pr, g_gain, g_lr_mul_l, g_lr_mul_r);

          if (g_i2s && g_running && !g_paused) g_i2s->SetGain(g_gain);
        } break;

        case CMD_SET_ALT_FILTER_ENABLED:
          g_alt_filter_enabled = cmd.alt_filter_enabled;
          Serial.printf("[AUDIO] Berard LP/HP filter: %s\n", g_alt_filter_enabled ? "ON" : "OFF");
          // Ha bekapcsoltuk és éppen szól a zene, indítsuk el az ütemezőt
          if (g_alt_filter_enabled && g_alt_filter_ready && g_running && !g_paused) {
            alt_filter_reset_states();
            alt_filter_schedule_first(millis());
          }
          break;

        case CMD_SET_NOTCH_FILTERS: {
          for (int i = 0; i < 7; ++i) g_notch_filters[i] = cmd.notch_filters[i];

          // Kiválasztjuk az első két aktív notch frekit
          int sel[2] = {-1, -1};
          int nsel = 0;
          for (int i = 0; i < 7 && nsel < 2; ++i) {
            if (g_notch_filters[i]) sel[nsel++] = i;
          }

          constexpr float FS = 44100.0f;
          constexpr float Q  = 4.0f;
          const float f1 = (sel[0] >= 0) ? notch_freq_for_index(sel[0]) : 0.0f;
          const float f2 = (sel[1] >= 0) ? notch_freq_for_index(sel[1]) : 0.0f;

          g_notch_enabled = (f1 > 0.0f) || (f2 > 0.0f);
          biquad_design_notch(g_bq_notch1, f1, Q, FS);
          biquad_design_notch(g_bq_notch2, f2, Q, FS);
        } break;

        case CMD_RELEASE_OUTPUT:
          // decoder már leállítva? akkor az I2S outputot is elengedjük
          if (!g_running && g_i2s) {
            delete g_i2s;
            g_i2s = nullptr;
          }
          break;

        case CMD_BEEP: {
          // Szinuszos beep – saját generátor, közvetlen I2S írás
          // FONTOS: taskYIELD() minden 256 mintánként – ne blokkoljuk az async_tcp taskot!
          // channel: 0=mindkettő, 1=csak bal, 2=csak jobb
          cleanup_decoder();
          ensure_i2s_output();
          apply_dac_output(AUDIO_DAC_OUT_HEADPHONE);
          g_i2s->SetGain(g_gain);

          const uint32_t SAMPLE_RATE   = 44100;
          const uint32_t freq          = cmd.beep_freq_hz ? cmd.beep_freq_hz : 1000;
          const uint32_t dur_ms        = cmd.beep_dur_ms  ? cmd.beep_dur_ms  : 800;
          const uint32_t total_samples = SAMPLE_RATE * dur_ms / 1000;
          const float    amplitude     = 20000.0f;
          const uint32_t FADE_SAMPLES  = SAMPLE_RATE * 8 / 1000;  // 8ms fade

          for (uint32_t i = 0; i < total_samples; i++) {
            float angle  = 2.0f * (float)M_PI * (float)freq * (float)i / (float)SAMPLE_RATE;
            float sample = sinf(angle) * amplitude;

            if (i < FADE_SAMPLES)
              sample *= (float)i / (float)FADE_SAMPLES;
            else if (i > total_samples - FADE_SAMPLES)
              sample *= (float)(total_samples - i) / (float)FADE_SAMPLES;

            int16_t s     = (int16_t)sample;
            int16_t left  = (cmd.beep_channel == 2) ? 0 : s;
            int16_t right = (cmd.beep_channel == 1) ? 0 : s;
            int16_t stereo[2] = { left, right };
            g_i2s->ConsumeSample(stereo);

            // Watchdog: engedjük a többi taskot levegőhöz jutni
            if ((i & 0xFF) == 0) taskYIELD();
          }

          apply_dac_output(AUDIO_DAC_OUT_NONE);
          Serial.printf("[AUDIO] BEEP %uHz %ums ch=%u kész\n",
                        cmd.beep_freq_hz, cmd.beep_dur_ms, cmd.beep_channel);
          break;
        }

        default:
          break;
      }
    }

    // lejátszás loop
    if (g_running && g_dec) {
      if (!g_paused) {
        if (g_dec->isRunning()) {
          // SPI arbiter: decoder->loop() SD.read()-et hív (Arduino SPIClass, VSPI).
          // A display írás (M5GFX, ESP-IDF SPI) szintén VSPI-t használ.
          // Hosszú timeout (500ms): a decoder frame-et NEM szabad kihagyni (DMA éhezés).
          // Az ui_loop() rövid timeouttal hívja a spi_bus_lock-ot -> az fog engedni,
          // nem az audio. Ha az ui_loop timeout-ol, csak kihagyja azt a render-ciklust
          // (150ms múlva újra próbál), az audio folyamatos marad.
          bool dec_ok = false;
          if (spi_bus_lock(500)) {
            dec_ok = g_dec->loop();
            spi_bus_unlock();
          } else {
            // 500ms után sem sikerült: rendkívüli eset, tartsuk életben a watchdogot
            dec_ok = true;
            Serial.println("[AUDIO] WARN: SPI lock 500ms timeout - display blocked too long?");
          }
          if (dec_ok) {
            g_last_decoder_ok_ms = millis();  // watchdog reset: decoder előrehalad
          } else {
            // Decoder loop returned FALSE: treat as end-of-track (or recoverable glitch).
            // Stop cleanly and let protocol advance to the next track.
            Serial.printf("[AUDIO] Decoder loop() FALSE -> stop and advance (%s) stack_free=%u\n",
                          g_now_path, uxTaskGetStackHighWaterMark(NULL) * 4);
            g_dec->stop();
            stop_and_cleanup_decoder();
            apply_dac_output(AUDIO_DAC_OUT_NONE);
            g_track_ended = true;
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
          }
        } else {
          // natural end
          Serial.printf("[AUDIO] Track vége (%s)\n", g_now_path);
          g_retry_count = 0;
          cleanup_decoder();
          apply_dac_output(AUDIO_DAC_OUT_NONE);
          g_track_ended = true;
          // Fejhallgató státusz frissítése dalváltáskor (decoder nem fut, Wire1 biztonságos)
          audio_headphone_inserted();
        }
      }
    }

    // retry scheduler (same track)
    if (!g_running && g_retry_pending && (int32_t)(millis() - g_retry_due_ms) >= 0) {
      g_retry_pending = false;
      Serial.printf("[AUDIO] Retry start (%u) (%s)\n", (unsigned)g_retry_count, g_now_path);
      // start with current gain & routing
      audio_start_playback(g_now_path);
    }

    // Random LP/HP switching scheduler (software filter)
    alt_filter_tick(millis());

    // Fejhallgató detektálás: csak audio_module_power_up() híváskor történik egyszer.
    // Idle és lejátszás közben nincs Wire1 poll -> nincsenek Error 263 burst-ök.

    // Bus recovery után az ES8388 általában megtartja a regiszter tartalmát
    // (a Wire1 timeout nem érinti a codec belső állapotát, csak az I2C kommunikációt).
    // Az apply_dac_output_hw_force() Wire1 írásai post-error állapotban lefagyhatnak.
    // Ezért: csak a flaget töröljük, nem írunk Wire1-et.
    if (g_need_codec_reroute) {
      g_need_codec_reroute = false;
      Serial.println("[AUDIO] Bus recovery flag törölve (ES8388 re-route kihagyva – stabilabb)");
    }

    // Periodikus diagnosztika (30s): stack watermark + audio watchdog
    {
      static uint32_t s_diag_ms = 0;
      const uint32_t now_d = millis();
      if (now_d - s_diag_ms >= 30000) {
        s_diag_ms = now_d;
        Serial.printf("[AUDIO] diag: stack_free=%u running=%d paused=%d\n",
                      uxTaskGetStackHighWaterMark(NULL) * 4, g_running, g_paused);

        // Berard LP/HP szűrő állapot
        Serial.printf("[AUDIO] Berard LP/HP filter: %s | mix_lp=%.2f\n",
                      g_alt_filter_enabled ? "ON" : "OFF", g_fmix_lp);

        // Notch szűrők állapot
        const float notch_freqs[7] = {1000,1500,2000,3000,4000,8000,750};
        bool any_notch = false;
        char notch_buf[64] = {0};
        int nb = 0;
        for (int i = 0; i < 7; ++i) {
          if (g_notch_filters[i]) {
            nb += snprintf(notch_buf + nb, sizeof(notch_buf) - nb,
                           "%.0fHz ", notch_freqs[i]);
            any_notch = true;
          }
        }
        Serial.printf("[AUDIO] Notch filters: %s\n",
                      any_notch ? notch_buf : "(none)");
      }

      // Audio watchdog: ha g_running=true de a decoder nem halad 10 másodperce,
      // valami befagyott (SD SPI holtpont, buffer hiba) -> restart track.
      if (g_running && !g_paused && g_dec && g_dec->isRunning()) {
        if (g_last_decoder_ok_ms == 0) g_last_decoder_ok_ms = now_d;
        if (now_d - g_last_decoder_ok_ms > 10000) {
          Serial.printf("[AUDIO] WATCHDOG: decoder nem haladott 10s-a -> track restart (%s)\n", g_now_path);
          g_last_decoder_ok_ms = now_d;
          // Restart: stop + re-queue same track
          char restart_path[256];
          strncpy(restart_path, g_now_path, sizeof(restart_path)-1);
          restart_path[sizeof(restart_path)-1] = 0;
          cleanup_decoder();
          apply_dac_output(AUDIO_DAC_OUT_NONE);
          g_track_ended = true;  // protocol majd következő számot indít
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(5));  // 5ms: decoder egy frame ~0.5ms, 5ms yield elegendő a loop()-nak
  }
}

bool audio_start_playback(const char* path)
{
  if (!audioCommandQueue || !path || !*path) return false;

  AudioCommand c;
  c.type = CMD_PLAY;
  strncpy(c.path, path, AUDIO_CMD_PATH_MAX - 1);
  c.path[AUDIO_CMD_PATH_MAX - 1] = 0;

  return (xQueueSend(audioCommandQueue, &c, 0) == pdTRUE);
}

void audio_stop_playback()
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_STOP;
  xQueueSend(audioCommandQueue, &c, 0);
}

void audio_pause_playback()
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_PAUSE;
  xQueueSend(audioCommandQueue, &c, 0);
}

void audio_resume_playback()
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_RESUME;
  xQueueSend(audioCommandQueue, &c, 0);
}

// -----------------------------------------------------------------------------
// Module-Audio (ES8388) tápfeszültség vezérlés
// Lekapcsol: ES8388 power-down + AXP192 EXTEN off (BUS 5V ki)
// Bekapcsol: AXP192 EXTEN on + ES8388 újrainicializálás
// Hívás: protocol.cpp – nyitó prompt előtt ON, záró prompt után OFF.
// Az axp_write_u8() már tartalmazza az i2c_lock-ot, így thread-safe.
// -----------------------------------------------------------------------------
void audio_module_power_down()
{
  if (!g_module_powered) return;

  Serial.println("[AUDIO] Module-Audio: power DOWN");

  // 1. Szoftveres mute (ha még fut valami)
  apply_dac_output(AUDIO_DAC_OUT_NONE);
  delay(30);

  // 2. ES8388 CHIPPOWER = 0xFF: minden analóg blokk le
  if (i2c_audio_lock(200)) {
    Wire1.beginTransmission(0x10);
    Wire1.write(0x04);   // CHIPPOWER register
    Wire1.write(0xFF);   // all power down
    Wire1.endTransmission(true);
    i2c_audio_unlock();
    delay(20);
  }

  // 3. AXP192 EXTEN bit törlése: BUS 5V ki → Module-Audio áramtalan
  uint8_t exten_val = 0;
  if (axp_read_u8(AXP_REG_EXTEN, exten_val)) {
    axp_write_u8(AXP_REG_EXTEN, exten_val & ~AXP_EXTEN_BIT);
    Serial.println("[AUDIO] AXP192 EXTEN off: Module-Audio powered down");
  }

  g_module_powered = false;
  g_codec_ready    = false;
}

void audio_module_power_up()
{
  if (g_module_powered) return;

  Serial.println("[AUDIO] Module-Audio: power UP");

  // 1. AXP192 EXTEN bit beállítása: BUS 5V be
  uint8_t exten_val = 0;
  axp_read_u8(AXP_REG_EXTEN, exten_val);
  axp_write_u8(AXP_REG_EXTEN, exten_val | AXP_EXTEN_BIT);
  delay(100);  // ES8388 stabilizálódás: tápfeszültség felfutás + POR

  // 2. ES8388 újrainicializálás (chip reset után minden regiszter törlődött)
  if (!i2c_audio_lock(500)) {
    Serial.println("[AUDIO] Module power-up: I2C lock failed");
    return;
  }
  bool ok = g_es8388->init();
  if (ok) {
    g_es8388->setDACVolume(60);
    g_es8388->setADCVolume(100);
    g_es8388->setBitsSample(ES_MODULE_DAC, BIT_LENGTH_16BITS);
    g_es8388->setSampleRate(SAMPLE_RATE_44K);
  }
  i2c_audio_unlock();

  if (ok) {
    Serial.println("[AUDIO] ES8388 re-init OK after power-up");
    g_codec_ready    = true;
    g_module_powered = true;
    // DAC route és volume cache törlése: a chip új állapotban van
    audio_invalidate_dac_cache();

    // Fejhallgató státusz egyszer leolvasva power-up után.
    // Ez az egyetlen Wire1 poll – onnantól a cache érvényes az egész tréningre.
    // Error 263 esetén: cache marad az előző értéken (inserted=YES az alapértelmezett).
    audio_headphone_inserted();
    Serial.printf("[AUDIO] HP state after power-up: %s\n",
                  g_hp_cached ? "HEADPHONE" : "SPEAKER");
  } else {
    Serial.println("[AUDIO] ES8388 re-init FAILED after power-up");
  }
}

void audio_invalidate_dac_cache()
{
  g_dac_cache_invalid = true;
}

void audio_beep(uint16_t freq_hz, uint16_t dur_ms, uint8_t channel)
{
  if (!audioCommandQueue) return;
  AudioCommand c;
  c.type         = CMD_BEEP;
  c.beep_freq_hz = freq_hz;
  c.beep_dur_ms  = dur_ms;
  c.beep_channel = channel;
  xQueueSend(audioCommandQueue, &c, pdMS_TO_TICKS(10));
}

void audio_release_output()
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_RELEASE_OUTPUT;
  xQueueSend(audioCommandQueue, &c, 0);
}

// ES8388 teljes leállítás: DAC hangerő 0 + chip power-down regiszter
// Hívandó: tréning vége, power-off előtt
// A fejhallgatóban maradó zaj megszüntetésére.
void audio_codec_shutdown()
{
  if (!g_es8388 || !g_codec_ready) return;

  Serial.println("[AUDIO] Codec shutdown: DAC mute");

  // DAC kimenet NONE + volume 0: fejhallgató csendben marad tréning után.
  // Szoftveres mute elegendő - nincs szükség chip power-down-ra, mert:
  // 1. A CHIPPOWER=0xFF írás után g_codec_ready=false -> következő tréningnél néma lesz
  // 2. Az AXP192 EXTEN kikapcsolás Wire mutex problémát okoz
  apply_dac_output(AUDIO_DAC_OUT_NONE);
  delay(50);
  if (i2c_audio_lock(200)) {
    g_es8388->setDACVolume(0);
    i2c_audio_unlock();
  }
  // g_codec_ready marad true -> következő tréning újrainicializálás nélkül indul
}

void audio_set_output_type(AudioOutputType type)
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_SET_OUTPUT; c.output_type = (uint8_t)type;
  xQueueSend(audioCommandQueue, &c, 0);
}

AudioOutputType audio_get_output_type()
{
  return g_output_type;
}

void audio_set_dac_output(uint8_t mask)
{
  if (!audioCommandQueue) {
    apply_dac_output(mask);
    return;
  }
  AudioCommand c; c.type = CMD_SET_DAC_OUTPUT; c.dac_mask = mask;
  xQueueSend(audioCommandQueue, &c, 0);
}

uint8_t audio_get_dac_output()
{
  return g_dac_mask;
}

void audio_set_volume_percent(uint8_t percent, bool force)
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_SET_VOLUME_PERCENT;
  c.volume_percent = percent;
  c.force_volume   = force;
  xQueueSend(audioCommandQueue, &c, 0);
}

void audio_set_volume_lr_percent(uint8_t left_percent, uint8_t right_percent)
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_SET_VOLUME_LR_PERCENT;
  c.volume_percent_l = left_percent;
  c.volume_percent_r = right_percent;
  xQueueSend(audioCommandQueue, &c, 0);
}

void audio_set_notch_filters(const bool filters[7])
{
  if (!audioCommandQueue || !filters) return;
  AudioCommand c; c.type = CMD_SET_NOTCH_FILTERS;
  for (int i = 0; i < 7; ++i) c.notch_filters[i] = filters[i];
  xQueueSend(audioCommandQueue, &c, 0);
}

void audio_get_notch_filters(bool filters_out[7])
{
  for (int i = 0; i < 7; ++i) filters_out[i] = g_notch_filters[i];
}

void audio_set_alt_filter_enabled(bool enabled)
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_SET_ALT_FILTER_ENABLED; c.alt_filter_enabled = enabled;
  xQueueSend(audioCommandQueue, &c, 0);
}

bool audio_get_alt_filter_enabled()
{
  return g_alt_filter_enabled;
}

bool audio_is_running() { return g_running; }
bool audio_is_paused()  { return g_paused; }
bool audio_is_playing() { return g_running && !g_paused; }

bool audio_take_track_ended_event()
{
  if (g_track_ended) {
    g_track_ended = false;
    return true;
  }
  return false;
}

// Fejhallgató jack detektálás a Module Audio STM32 (I2C 0x33) vezérlőn.
// M5Stack M144 I2C protokoll szerint a 0x20 regiszter 0/1 értéket ad:
//  0 = not inserted
//  1 = inserted
// (Régi/eltérő FW esetén előfordulhat bitmező is, ezért van fallback.)
bool audio_headphone_inserted()
{
  // Cache + hibatűrés: ha I2C hiba van, a legutóbbi ismert állapotot tartjuk.
  uint32_t now = millis();
  const uint32_t HP_CACHE_MS = g_running ? HP_CACHE_MS_PLAYING : HP_CACHE_MS_IDLE;
  if (now - g_hp_cached_ms < HP_CACHE_MS) return g_hp_cached;

  const uint8_t DEV = 0x33;
  const uint8_t REG = 0x20;

  bool ok = false;
  uint8_t v = 0xFF;

  // STM32 fejhallgató detektor (0x33) az AUDIO buszon van (Wire1).
  // EGY kísérlet: nincs retry loop. Ha a chip nem válaszol:
  //   - i2c_audio_recover_bus() futtatása (Wire1 reset)
  //   - ES8388 re-route flag beállítása
  //   - visszatérés a cache-elt értékkel
  // A következő poll (2s múlva) elvégzi az újabb kísérletet.
  // Ezzel a blocking idő max ~20ms / poll (nem 3x200ms = ~480ms).
  bool just_recovered = false;
  {
    if (!i2c_audio_lock(10)) return g_hp_cached;  // busz foglalt

    Wire1.beginTransmission(DEV);
    Wire1.write(REG);
    const uint8_t tx_err = Wire1.endTransmission(false);
    if (tx_err == 0) {
      int got = Wire1.requestFrom((int)DEV, 1);
      if (got == 1) {
        v = Wire1.read();
        ok = true;
      } else {
        // requestFrom timeout (Error 263): átmeneti, a driver állapota helyes marad.
        // Következő poll 5s/15s múlva (backoff). Nincs bus recovery szükséges.
        just_recovered = true;
      }
    } else {
      // endTransmission hiba: ritka, valószínűleg a busz stuck állapota.
      just_recovered = true;
    }
    i2c_audio_unlock();
  }

  if (ok) {
    // CSAK 0x00 (not inserted) és 0x01 (inserted) érvényes az M144 STM32 protokoll szerint.
    // Bármilyen más érték (0x81, 0xBF, 0xC0, 0x7F stb.) I2C vonalzaj / korrupt olvasat.
    // Ilyenkor NE frissítsük a cache-t – marad a legutóbbi ismert helyes érték.
    const bool valid_read = (v == 0x00 || v == 0x01);

    static int s_last_raw = -1;
    if ((int)v != s_last_raw) {
      s_last_raw = (int)v;
      Serial.printf("[AUDIO] HP DET: reg0x20=0x%02X -> %s%s\n",
                    v,
                    valid_read ? (v == 0x01 ? "inserted=YES" : "inserted=NO")
                               : "CORRUPT (cache kept)",
                    just_recovered ? " [post-recovery]" : "");
    }

    if (valid_read && !just_recovered) {
      const bool inserted = (v == 0x01);

      // Megerősítési szűrő: inserted=NO-t csak akkor fogadunk el, ha
      // KÉT EGYMÁST KÖVETŐ érvényes poll is NO-t jelez.
      // Az STM32 hp-detect chip a Wire1 busz zavar után átmenetileg 0x00-t küld
      // (egy poll ciklus erejéig), még akkor is ha a fejhallgató tényleg be van dugva.
      // Egyetlen 0x00 olvasat -> "unconfirmed NO" -> cache nem változik.
      // Két egymást követő 0x00 -> "confirmed NO" -> valódi kihúzás.
      static uint8_t s_no_confirm = 0;
      if (!inserted) {
        s_no_confirm++;
        if (s_no_confirm >= 2) {
          // Megerősített kihúzás
          rt_set_audio_headphone(false);
          g_hp_cached    = false;
          g_hp_cached_ms = now;
        } else {
          // Első NO: még nem fogadjuk el, de timestamp sem frissül
          // -> a következő poll hamarabb jön (cache nem frissül = expired)
        }
      } else {
        s_no_confirm = 0;  // YES olvasat -> reset
        rt_set_audio_headphone(true);
        g_hp_cached    = true;
        g_hp_cached_ms = now;
      }
    } else {
      // Korrupt vagy post-recovery olvasat: timestamp sem frissül,
      // így a következő poll hamar újra próbálkozik.
    }
  }
  return g_hp_cached;
}

// Cache-elt fejhallgató állapot I2C olvasás nélkül.
// A loop()/protocol_loop() ezt használja, hogy ne versenyzzen az audioTask Wire1 hozzáférésével.
bool audio_headphone_cached() {
  return g_hp_cached;
}

// -----------------------------------------------------------------------------
// Extra segédfüggvények (speaker amp / mute)
// -----------------------------------------------------------------------------

bool audio_codec_ready() { return g_codec_ready; }

void audio_set_codec_mute(bool mute)
{
  if (!g_codec_ready || !g_es8388) return;
  g_codec_muted = mute;
  apply_dac_output_hw(mute ? AUDIO_DAC_OUT_NONE : g_dac_route);
}

void audio_set_speaker_amp(bool on)
{
  // Ha külön kell erőltetni, itt tudjuk.
  axp192_speaker_en(on);
}