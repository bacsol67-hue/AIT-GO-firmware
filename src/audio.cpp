#include "audio.h"
#include "audio_commands.h"


// --- Anti-clipping soft limiter ---
static inline float softclip_approx(float x) {
  const float a = fabsf(x);
  return (a < 1e-6f) ? x : (x / (1.0f + a));
}

#include <Arduino.h>
#include <math.h>
#include <M5Unified.h>
#include <Wire.h>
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

static constexpr int SYS_I2C_SDA_PIN = 21;
static constexpr int SYS_I2C_SCL_PIN = 22;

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
static SemaphoreHandle_t g_i2c_mutex = nullptr;

static inline bool i2c_lock(uint32_t timeout_ms = 50) {
  if (!g_i2c_mutex) return true; // ha még nincs, ne álljunk meg
  return xSemaphoreTake(g_i2c_mutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

static inline void i2c_unlock() {
  if (g_i2c_mutex) xSemaphoreGive(g_i2c_mutex);
}

static bool g_hp_cached = false;
static uint32_t g_hp_cached_ms = 0;
static constexpr uint32_t HP_CACHE_MS = 300;

// AXP192 speaker amp engedélyezés (Core2 beépített hangszóró)
static bool g_spk_amp_on = false;
static bool g_spk_amp_known = false; // csak akkor igaz, ha az utolsó AXP írás biztosan sikerült
static constexpr uint8_t AXP_ADDR = 0x34;
static constexpr uint8_t AXP_REG_SPK = 0x94; // bit2 = speaker enable (Core2)
static constexpr uint8_t AXP_SPK_BIT = 0x04;

static bool axp_read_u8(uint8_t reg, uint8_t &val) {
  if (!i2c_lock(80)) return false;
  Wire.beginTransmission(AXP_ADDR);
  Wire.write(reg);
  uint8_t err = Wire.endTransmission(false);
  if (err != 0) { i2c_unlock(); return false; }
  uint8_t n = Wire.requestFrom((int)AXP_ADDR, 1);
  if (n != 1) { i2c_unlock(); return false; }
  val = Wire.read();
  i2c_unlock();
  return true;
}

static bool axp_write_u8(uint8_t reg, uint8_t val) {
  if (!i2c_lock(80)) return false;
  Wire.beginTransmission(AXP_ADDR);
  Wire.write(reg);
  Wire.write(val);
  uint8_t err = Wire.endTransmission(true);
  i2c_unlock();
  return err == 0;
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
static uint32_t g_retry_due_ms  = 0;
static uint8_t  g_retry_count   = 0;

static constexpr uint8_t  AUDIO_DECODE_RETRY_MAX = 2;     // total retries after the initial failure
static constexpr uint32_t AUDIO_DECODE_RETRY_DELAY_MS = 700;

// Notch filter állapot (DSP későbbi lépés)
static bool g_notch_filters[6] = {false, false, false, false, false, false};

// SD kártya (Core2)
// -----------------------------------------------------------------------------
// A régi stabil firmware explicit SD.begin()-t használt. A V3 stabilizálásban
// ez kimaradt, ezért a /musics nem volt elérhető.
// Core2 tipikus pinout: SCK=18, MISO=38, MOSI=23, CS=4.
static bool g_sd_ok = false;

bool audio_sd_is_mounted() {
  if (!g_sd_ok) return false;
  return (SD.cardType() != CARD_NONE);
}

bool audio_sd_begin() {
  if (audio_sd_is_mounted()) return true;

  // SD SPI init (idempotens)
  constexpr int SD_SCK  = 18;
  constexpr int SD_MISO = 38;
  constexpr int SD_MOSI = 23;
  constexpr int SD_CS   = 4;

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  // 25 MHz jó kompromisszum Core2-n
  if (!SD.begin(SD_CS, SPI, 25000000)) {
    Serial.println("[AUDIO] SD.begin FAIL");
    g_sd_ok = false;
    return false;
  }

  if (SD.cardType() == CARD_NONE) {
    Serial.println("[AUDIO] SD nincs behelyezve / nem olvasható");
    g_sd_ok = false;
    return false;
  }

  g_sd_ok = true;
  Serial.println("[AUDIO] SD OK");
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
  static uint8_t s_last_mask_for_codec = 0xFF;
  static uint8_t s_last_dacVol = 0xFF;

  // Gain staging / max headroom:
  // - Fejhallgató (OUT1): engedjük a codec DAC-ját közel maximumra, hogy a 85 dB SPL
  //   kalibráció elérhető legyen.
  // - Hangszóró (OUT2): maradjon konzervatívabb.
  // Megjegyzés: a setDACVolume() a használt ES8388 driverben 0..100 skálát vár.
  uint8_t dacVol = 60;
  if (mask == AUDIO_DAC_OUT_HEADPHONE) dacVol = 80;  // reduced to avoid analog clipping at loud peaks
  else if (mask == AUDIO_DAC_OUT_SPEAKER) dacVol = 60;
  else if (mask == AUDIO_DAC_OUT_ALL) dacVol = 80;
  else dacVol = 60; // NONE

  // A DAC útvonalváltás önmagában kevés: a fizikai I2S pinout-ot is
  // át kell kapcsolni a megfelelő csatlakozóra.
  i2s_set_pinout_for_mask(mask);

  // ALAPELV: egyszerre csak az egyik legyen aktív
  // - HEADPHONE -> OUT1
  // - SPEAKER   -> OUT2
  // - NONE      -> NONE
  // - ALL       -> ALL (debug)
  // ES8388 writes under I2C mutex + retry.
  i2c_lock();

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

  i2c_unlock();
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

static void ensure_i2s_output()
{
  if (!g_i2s) {
    // ESP8266Audio: a 2. paraméter ESP32-n belső DAC módot is jelölhet.
    // Külső I2S (ES8388) esetén hagyjuk az alapértelmezett módot.
    g_i2s = new AudioOutputI2S_LR(0);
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
  ensure_i2s_output();

  // SD kártya mount – különben SD.exists / AudioFileSourceSD elhasal.
  audio_sd_begin();

  // V3: a zene csak vezetékes fejhallgatón menjen.
  if (!path_is_prompts(path) && !audio_headphone_inserted()) {
    Serial.println("[AUDIO] Nincs vezetékes fejhallgató -> zene tiltva");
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

  if (!g_dec->begin(g_file, g_i2s)) {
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
  g_paused = true;
  if (g_i2s) g_i2s->SetGain(0.0f);  // szünetben néma (ne “susogjon”)
}

static void resume_internal()
{
  if (!g_running) return;
  g_paused = false;
  if (g_i2s) g_i2s->SetGain(g_gain);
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

  if (!g_i2c_mutex) {
    g_i2c_mutex = xSemaphoreCreateMutex();
  }

  // SD mount korán: a /musics listázás és a lejátszás is ezt használja.
  // Ha nincs SD, a protokoll majd jelez.
  audio_sd_begin();

  if (!g_es8388) {
    g_es8388 = new ES8388(&Wire, SYS_I2C_SDA_PIN, SYS_I2C_SCL_PIN);
  }
  if (!g_es8388) {
    Serial.println("[AUDIO] ES8388 alloc FAIL");
    g_codec_ready = false;
    return;
  }

  g_codec_ready = g_es8388->init();
  if (!g_codec_ready) {
    Serial.println("[AUDIO] ES8388 init FAIL");
  } else {
    Serial.println("[AUDIO] ES8388 init OK");

    // Biztosítsuk, hogy a codec DAC-ja nincs lenémítva és 16bit/44.1k-hoz illeszkedik.
    // (Több ES8388 driver alapból 0-s DAC volume-mal indul, ettől teljes néma lehet.)
    // A függvénynevek a M5Stack Module-Audio ES8388 driverével kompatibilisek.
    // 0..100 skála (driver függő). 60 elég hangos a debughoz, de még nem "max".
    g_es8388->setDACVolume(60);
    g_es8388->setADCVolume(100);
    g_es8388->setBitsSample(ES_MODULE_DAC, BIT_LENGTH_16BITS);
    g_es8388->setSampleRate(SAMPLE_RATE_44K);
  }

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
  Serial.printf("[AUDIO] task indul core=%d\n", xPortGetCoreID());

  AudioCommand cmd;

  for (;;) {
    // parancsok
    while (audioCommandQueue && xQueueReceive(audioCommandQueue, &cmd, 0) == pdTRUE) {
      switch (cmd.type) {
        case CMD_PLAY:
          // new track => reset retry state
          g_retry_pending = false;
          g_retry_count = 0;
          start_playback_internal(cmd.path);
          break;

        case CMD_STOP:
          stop_internal();
          break;

        case CMD_PAUSE:
          pause_internal();
          break;

        case CMD_RESUME:
          resume_internal();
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

case CMD_SET_NOTCH_FILTERS:
          for (int i = 0; i < 6; ++i) g_notch_filters[i] = cmd.notch_filters[i];
          break;

        case CMD_RELEASE_OUTPUT:
          // decoder már leállítva? akkor az I2S outputot is elengedjük
          if (!g_running && g_i2s) {
            delete g_i2s;
            g_i2s = nullptr;
          }
          break;

        default:
          break;
      }
    }

    // lejátszás loop
    if (g_running && g_dec) {
      if (!g_paused) {
        if (g_dec->isRunning()) {
          if (!g_dec->loop()) {
            // Decoder loop failed (typical causes: transient SD read error). Do NOT let this fall through
            // to a "natural end", otherwise the protocol advances to the next track.
            Serial.printf("[AUDIO] Decoder loop() FALSE -> retry (%u) (%s)\n", (unsigned)g_retry_count, g_now_path);
            g_dec->stop();
            cleanup_decoder();

            if (g_retry_count < 2 && g_now_path[0] != 0) {
              g_retry_count++;
              g_retry_pending = true;
              g_retry_due_ms  = millis() + 400; // short backoff
            } else {
              // give up: signal ended so protocol can move on, but at least avoid looping forever
              g_retry_count = 0;
              apply_dac_output(AUDIO_DAC_OUT_NONE);
              g_track_ended = true;
            }
          }
        } else {
          // natural end
          Serial.printf("[AUDIO] Track vége (%s)\n", g_now_path);
          g_retry_count = 0;
          cleanup_decoder();
          apply_dac_output(AUDIO_DAC_OUT_NONE);
          g_track_ended = true;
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

    vTaskDelay(pdMS_TO_TICKS(5));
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

void audio_release_output()
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_RELEASE_OUTPUT;
  xQueueSend(audioCommandQueue, &c, 0);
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

void audio_set_volume_percent(uint8_t percent)
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_SET_VOLUME_PERCENT; c.volume_percent = percent;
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

void audio_set_notch_filters(const bool filters[6])
{
  if (!audioCommandQueue || !filters) return;
  AudioCommand c; c.type = CMD_SET_NOTCH_FILTERS;
  for (int i = 0; i < 6; ++i) c.notch_filters[i] = filters[i];
  xQueueSend(audioCommandQueue, &c, 0);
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
  if (now - g_hp_cached_ms < HP_CACHE_MS) return g_hp_cached;

  const uint8_t DEV = 0x33;
  const uint8_t REG = 0x20;

  bool ok = false;
  uint8_t v = 0xFF;

  // Többszöri próbálkozás: a busz néha transient hibát ad (263)
  for (int attempt = 0; attempt < 3 && !ok; ++attempt) {
    if (!i2c_lock(80)) {
      // busz foglalt -> marad a cache
      return g_hp_cached;
    }
    Wire.beginTransmission(DEV);
    Wire.write(REG);
    if (Wire.endTransmission(false) == 0) {
      if (Wire.requestFrom((int)DEV, 1) == 1) {
        v = Wire.read();
        ok = true;
      }
    }
    i2c_unlock();
    if (!ok) delay(2);
  }

  if (ok) {
    bool inserted = false;
    if (v == 0x00 || v == 0x01) {
      // M144 protocol
      inserted = (v == 0x01);
    } else {
      // Fallback (legacy): bit7=0 -> inserted
      inserted = ((v & 0x80) == 0);
    }

    static int s_last_raw = -1;
    if ((int)v != s_last_raw) {
      s_last_raw = (int)v;
      Serial.printf("[AUDIO] HP DET: reg0x20=0x%02X -> inserted=%s\n", v, inserted ? "YES" : "NO");
    }

    g_hp_cached = inserted;
    g_hp_cached_ms = now;
  }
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