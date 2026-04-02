// OWNER: Music playback (training audio)
// OUTPUT: I2S -> ES8388 (HEADPHONE / SPEAKER AMP)
// MUST NOT be used for UI prompt sounds

#include "audio.h"
#include "audio_commands.h"
#include "i2c_bus.h"

// -----------------------------------------------------------------------------
// Soft limiter
// -----------------------------------------------------------------------------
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

// ESP8266Audio is also usable on ESP32.
#include <AudioFileSourceSD.h>
#include <AudioGeneratorWAV.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

// ES8388 codec driver for the Module Audio / Core2 style setup.
#include "es8388.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
static volatile bool g_music_playback_active = false;
static volatile bool g_headphone_program_active = false;
// The command queue is created in main.cpp.
extern QueueHandle_t audioCommandQueue;

static constexpr int SYS_I2C_SDA_PIN = 21;
static constexpr int SYS_I2C_SCL_PIN = 22;

// I2S pinout for the external ES8388-based audio module.
// BCK=19, LRCK=27, DOUT=2. ESP8266Audio configures these output pins.
static constexpr int SYS_I2S_BCK_PIN  = 19;
static constexpr int SYS_I2S_LRCK_PIN = 27;
static constexpr int SYS_I2S_DOUT_PIN = 2;

// Core2 built-in speaker I2S pinout.
static constexpr int SPK_I2S_BCK_PIN  = 12;
static constexpr int SPK_I2S_LRCK_PIN = 0;
static constexpr int SPK_I2S_DOUT_PIN = 2;

// -----------------------------------------------------------------------------
// Shared I2C bus access + cached headphone state
// -----------------------------------------------------------------------------
static bool g_hp_cached = false;
static bool g_hp_stable = false;
static bool g_hp_last_raw = false;
static uint32_t g_hp_last_change_ms = 0;
static uint32_t g_hp_cached_ms = 0;
static constexpr uint32_t HP_CACHE_MS = 300;
static constexpr uint32_t HP_DEBOUNCE_MS = 80;
static volatile uint32_t g_hp_grace_until_ms = 0;
static constexpr uint32_t HP_STARTUP_GRACE_MS = 500;

static constexpr uint8_t HPDET_I2C_ADDR = 0x33;
static constexpr uint8_t HPDET_REG      = 0x20;
static constexpr uint8_t HPDET_MASK     = 0x01;
static constexpr bool HPDET_ACTIVE_LOW  = false;

static inline void audio_arm_headphone_grace(uint32_t ms);


// AXP192 speaker amplifier control for the Core2 internal speaker.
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

// Keep the ES8388 instance dynamic. Some drivers touch I2C in the constructor,
// which is unsafe before the platform is initialized.
static ES8388* g_es8388 = nullptr;

// Codec and output routing state.
static bool    g_codec_ready = false;
static uint8_t g_dac_mask    = AUDIO_DAC_OUT_NONE;

// Playback flags used by multiple helper paths.
static volatile bool g_running = false;
static volatile bool g_paused  = false;

// Active I2S pinout selection: HEADPHONE vs SPEAKER.
static uint8_t g_i2s_pinout_mask = AUDIO_DAC_OUT_NONE;

// -----------------------------------------------------------------------------
// AudioOutputI2S extension with per-channel multipliers.
// Global gain is handled by the base class; left/right scaling is applied here.
// -----------------------------------------------------------------------------
// Force dual-mono for calibration/test noise.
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
    // Force symmetric playback for calibration noise.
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

    // Optional alternating LP/HP filtering for music playback.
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

    // Keep digital headroom and apply a soft limiter on peaks.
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

static AudioOutputI2S_LR* g_i2s = nullptr;
static void i2s_set_pinout_for_mask(uint8_t mask) {
  if (!g_i2s) return;

  // Only switch when the target pinout actually changes.
  if (g_i2s_pinout_mask == mask) return;

  // SPEAKER uses the Core2 internal speaker pinout; everything else uses the audio module.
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

// Gain defaults derived from the current calibration curve.
static float g_gain = 0.0676f; // default ~48%
static float g_lr_mul_l = 1.0f;
static float g_lr_mul_r = 1.0f;

// Smooth gain ramping to avoid abrupt starts/resumes and reduce route-change pops.
static float    g_gain_current         = 0.0f;
static float    g_gain_target          = 0.0f;
static float    g_gain_ramp_from       = 0.0f;
static uint32_t g_gain_ramp_start_ms   = 0;
static uint32_t g_gain_ramp_end_ms     = 0;
static constexpr uint32_t AUDIO_FADE_IN_MS       = 10000;
static constexpr uint32_t AUDIO_FADE_RESUME_MS   = 10000;
static constexpr uint32_t AUDIO_FADE_VOLSTEP_MS  = 320;
static constexpr uint32_t AUDIO_FADE_OUT_MS      = 80;
static constexpr uint32_t AUDIO_FADE_TRACK_MS    = 120;

static constexpr uint32_t AUDIO_TRACK_END_FADE_MS = 30;

static bool     g_track_end_pending        = false;
static bool     g_track_end_is_decode_fail = false;
static uint32_t g_track_end_due_ms         = 0;
static float    g_track_end_resume_gain    = 0.0f;
static bool     g_force_seamless_handoff   = false;

static AudioStartMode g_current_start_mode = AudioStartMode::Preview;

static inline bool start_mode_uses_fade(AudioStartMode mode)
{
  return mode == AudioStartMode::Training;
}

static inline void audio_apply_gain_now(float gain)
{
  g_gain_current = gain;
  if (g_i2s) g_i2s->SetGain(gain);
}

static void audio_schedule_gain_ramp(float target, uint32_t duration_ms)
{
  if (target < 0.0f) target = 0.0f;

  g_gain_target = target;
  if (!g_i2s || duration_ms == 0) {
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms   = 0;
    audio_apply_gain_now(target);
    return;
  }

  const uint32_t now = millis();
  g_gain_ramp_from     = g_gain_current;
  g_gain_ramp_start_ms = now;
  g_gain_ramp_end_ms   = now + duration_ms;
}

static void audio_gain_tick()
{
  if (!g_i2s) return;

  if (g_gain_ramp_end_ms == 0) {
    if (fabsf(g_gain_current - g_gain_target) > 1e-6f) {
      audio_apply_gain_now(g_gain_target);
    }
    return;
  }

  const uint32_t now = millis();
  if ((int32_t)(now - g_gain_ramp_end_ms) >= 0) {
    audio_apply_gain_now(g_gain_target);
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms   = 0;
    return;
  }

  const uint32_t dur = g_gain_ramp_end_ms - g_gain_ramp_start_ms;
  float a = (dur > 0) ? (float)(now - g_gain_ramp_start_ms) / (float)dur : 1.0f;
  if (a < 0.0f) a = 0.0f;
  if (a > 1.0f) a = 1.0f;

  const float gain = g_gain_ramp_from + (g_gain_target - g_gain_ramp_from) * a;
  audio_apply_gain_now(gain);
}

static inline float percent_to_gain(uint8_t p) {
  float x = (float)p / 100.0f;
  return powf(10.0f, -2.251f * (1.0f - x));
}

// Track end event flag.
static volatile bool g_track_ended = false;
static char g_now_path[AUDIO_CMD_PATH_MAX] = {0};

// Retry bookkeeping for decoder failures. A mid-track decode error should not be
// treated as a normal track end unless the demo-safe logic explicitly wants that.
static bool     g_retry_pending = false;
static uint32_t g_retry_due_ms  = 0;
static uint8_t  g_retry_count   = 0;

static constexpr uint8_t  AUDIO_DECODE_RETRY_MAX = 2;     // total retries after the initial failure
static constexpr uint32_t AUDIO_DECODE_RETRY_DELAY_MS = 700;

// Latched notch filter state. DSP integration is still partial.
static bool g_notch_filters[6] = {false, false, false, false, false, false};

// -----------------------------------------------------------------------------
// SD card support
// Core2 SPI pinout: SCK=18, MISO=38, MOSI=23, CS=4.
// -----------------------------------------------------------------------------
static bool g_sd_ok = false;

bool audio_sd_is_mounted() {
  if (!g_sd_ok) return false;
  return (SD.cardType() != CARD_NONE);
}

bool audio_sd_begin() {
  if (audio_sd_is_mounted()) return true;

  // Idempotent SPI init for the SD card.
  constexpr int SD_SCK  = 18;
  constexpr int SD_MISO = 38;
  constexpr int SD_MOSI = 23;
  constexpr int SD_CS   = 4;

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  // 25 MHz is a practical compromise on Core2.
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
// AXP192 speaker amplifier control
// Core2: register 0x94, bit2
// -----------------------------------------------------------------------------
static void axp192_speaker_en(bool enable)
{
  // Do not trust the cached state after a failed I2C transaction.
  // If a write fails, keep the state as unknown so the next route change retries it.
  if (g_spk_amp_known && (enable == g_spk_amp_on)) return;

  uint8_t v = 0;
  if (!axp_read_u8(AXP_REG_SPK, v)) {
    // If the read fails, attempt a blind write of the requested state.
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
// ES8388 DAC output routing
// Headphones are on OUT1, the internal speaker uses OUT2 with the AXP amp enabled.
// The driver has no DAC_OUTPUT_NONE, so NONE is emulated with OUT2 + speaker amp OFF.
// -----------------------------------------------------------------------------
static uint8_t g_dac_route = AUDIO_DAC_OUT_NONE;
static bool    g_codec_muted = false;

static void apply_dac_output_hw(uint8_t mask)
{
  if (!g_codec_ready || !g_es8388) return;

  // ES8388 runtime writes are serialized and retried to avoid partial I2C updates.
  static uint8_t s_last_mask_for_codec = 0xFF;
  static uint8_t s_last_dacVol = 0xFF;

  // Headphone playback is allowed to run hotter than the internal speaker path.
  // The ES8388 driver expects a 0..100 DAC volume range.
  uint8_t dacVol = 60;
  if (mask == AUDIO_DAC_OUT_HEADPHONE) dacVol = 80;  // reduced to avoid analog clipping at loud peaks
  else if (mask == AUDIO_DAC_OUT_SPEAKER) dacVol = 60;
  else if (mask == AUDIO_DAC_OUT_ALL) dacVol = 80;
  else dacVol = 60; // NONE

  // Route changes must update both the codec output and the physical I2S pinout.
  i2s_set_pinout_for_mask(mask);

  // Only one physical route should be active at a time, except ALL for debug.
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
    // Keep the speaker amplifier consistent with the selected codec route.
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
  // Preserve the logical route even when the codec is temporarily muted.
  g_dac_route = mask;
  g_dac_mask  = mask;
  apply_dac_output_hw(g_codec_muted ? AUDIO_DAC_OUT_NONE : mask);
}

// Case-insensitive suffix helper.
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

static inline bool route_should_stay_after_stop()
{
  // For preview / calibration / test playback we keep the headphone route armed
  // and only fade the digital gain to zero. This avoids a pop caused by
  // immediate DAC route switching after stop.
  return (g_current_start_mode == AudioStartMode::Preview) && !g_music_playback_active;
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
    g_gain_current = 0.0f;
    g_gain_target  = 0.0f;
    g_gain_ramp_from = 0.0f;
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms = 0;
  }

  // A pinoutot mindig az aktuális DAC útvonal szerint állítjuk.
  // (A route váltáskor külön is meghívjuk, de initnél is legyen rendben.)
  i2s_set_pinout_for_mask(g_dac_mask);
}

static void start_playback_internal(const char* path, AudioStartMode mode)
{
  // Make sure internal speaker amp is off to avoid hiss during headphone playback
  M5.Speaker.end();

  // Detect seamless in-block music track handoff.
  const bool is_prompt = path_is_prompts(path);
  const bool is_testnoise = path_is_testnoise(path);
  const bool use_fade = start_mode_uses_fade(mode) || is_prompt;
  const bool seamless_music_handoff =
      (use_fade && !is_prompt && !is_testnoise &&
       g_dac_route == AUDIO_DAC_OUT_HEADPHONE &&
       g_i2s != nullptr &&
       (g_force_seamless_handoff || g_gain_current > 0.0f));

  const float prev_gain = g_force_seamless_handoff ? g_track_end_resume_gain : g_gain_current;
  g_force_seamless_handoff = false;

  // Keep the current track path for logs and retry handling.
  strncpy(g_now_path, path, sizeof(g_now_path) - 1);
  g_now_path[sizeof(g_now_path) - 1] = 0;
  cleanup_decoder();
  ensure_i2s_output();

  // Ensure the SD card is mounted before touching file paths.
  audio_sd_begin();

  // During prompt -> music handoff, suppress fresh HPDET I2C reads briefly.
  if (!path_is_prompts(path)) {
    audio_arm_headphone_grace(HP_STARTUP_GRACE_MS);
  }

  // Music playback is allowed only with a wired headphone attached.
  if (!path_is_prompts(path) && !audio_headphone_inserted()) {
    Serial.println("[AUDIO] Nincs vezetékes fejhallgató -> zene tiltva");
    g_music_playback_active = false;
    g_headphone_program_active = false;
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  // Force dual-mono for calibration and test noise files.
  g_force_dual_mono = path_is_testnoise(path);

  // Prompts go to the speaker path, everything else goes to headphones.
  if (path_is_prompts(path)) {
    apply_dac_output(AUDIO_DAC_OUT_SPEAKER);
  } else {
    apply_dac_output(AUDIO_DAC_OUT_HEADPHONE);
  }
  // Any non-prompt playback on headphones counts as headphone program playback
  // (training music, test music, calibration/test noise).
  g_headphone_program_active = !path_is_prompts(path);

  // Keep the original training-music-only flag for logic that truly belongs only
  // to training music.
  g_music_playback_active = (!path_is_prompts(path) && !path_is_testnoise(path));

  if (!SD.exists(path)) {
    Serial.printf("[AUDIO] Nem találom: %s\n", path);
    g_music_playback_active = false;
    g_headphone_program_active = false;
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
    g_music_playback_active = false;
    g_headphone_program_active = false;
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  // Gain policy:
  // - training music: 10 s ramp
  // - prompt: very short ramp
  // - in-block training handoff: preserve current gain and only smooth-adjust briefly
  // - preview/calibration/test: immediate gain, no fade-in
  if (seamless_music_handoff) {
    audio_apply_gain_now(prev_gain);
    g_gain_target = prev_gain;
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms = 0;
  } else if (use_fade) {
    audio_apply_gain_now(0.0f);
    g_gain_target = 0.0f;
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms = 0;
  } else {
    audio_apply_gain_now(g_gain);
    g_gain_target = g_gain;
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms = 0;
  }

  if (!g_dec->begin(g_file, g_i2s)) {
    Serial.printf("[AUDIO] Decoder begin FAIL: %s\n", path);
    cleanup_decoder();
    g_music_playback_active = false;
    g_headphone_program_active = false;
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  g_running = true;
  g_paused  = false;
  g_track_ended = false;
  g_track_end_pending = false;
  g_track_end_is_decode_fail = false;

  // Start alternating filtering only for music playback, not for prompts.
  if (!path_is_prompts(path) && g_alt_filter_enabled && g_alt_filter_ready) {
    alt_filter_reset_states();
    alt_filter_schedule_first(millis());
  }

  if (path_is_prompts(path)) {
    audio_schedule_gain_ramp(g_gain, 60);
  } else if (seamless_music_handoff) {
    audio_schedule_gain_ramp(g_gain, AUDIO_FADE_TRACK_MS);
  } else if (use_fade) {
    audio_schedule_gain_ramp(g_gain, AUDIO_FADE_IN_MS);
  } else {
    audio_apply_gain_now(g_gain);
    g_gain_target = g_gain;
    g_gain_ramp_start_ms = 0;
    g_gain_ramp_end_ms = 0;
  }

  Serial.printf("[AUDIO] Lejátszás ELINDULT: %s (target_gain=%.4f, dac_route=%u)\n",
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
  audio_schedule_gain_ramp(0.0f, AUDIO_FADE_OUT_MS);  // szünetben halk kifutás
}

static void resume_internal()
{
  if (!g_running) return;
  g_paused = false;
  audio_schedule_gain_ramp(g_gain, AUDIO_FADE_RESUME_MS);
}

static void stop_internal()
{
  cleanup_decoder();
  audio_apply_gain_now(0.0f);
  g_gain_target = 0.0f;
  g_gain_ramp_start_ms = 0;
  g_gain_ramp_end_ms = 0;
    if (!route_should_stay_after_stop()) {
    apply_dac_output(AUDIO_DAC_OUT_NONE);
  }
  g_music_playback_active = false;
  g_headphone_program_active = false;
  g_track_ended = false;
  g_track_end_pending = false;
  g_track_end_is_decode_fail = false;
  g_force_seamless_handoff = false;
}

void audio_setup()
{
  // Keep the internal speaker path off during normal audio init.
  M5.Speaker.end();
  Serial.println("[AUDIO] audio_setup()");

  i2c_bus_init();

  // Mount SD early so playback and track enumeration share the same state.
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

    // Bring the codec to a known 16-bit / 44.1 kHz state and unmute the DAC path.
    g_es8388->setDACVolume(60);
    g_es8388->setADCVolume(100);
    g_es8388->setBitsSample(ES_MODULE_DAC, BIT_LENGTH_16BITS);
    g_es8388->setSampleRate(SAMPLE_RATE_44K);
  }

  // Start with complete silence.
  g_gain_current = 0.0f;
  g_gain_target  = 0.0f;
  g_gain_ramp_start_ms = 0;
  g_gain_ramp_end_ms = 0;
  apply_dac_output(AUDIO_DAC_OUT_NONE);

  // Prepare alternating LP/HP filter coefficients and seed the random scheduler.
  alt_filter_init_coeffs_44100_2k();
  g_alt_filter_ready = true;
  randomSeed(esp_random());
}

void audioTask(void* pv)
{
  (void)pv;
  Serial.printf("[AUDIO] task indul core=%d\n", xPortGetCoreID());

  AudioCommand cmd;
  uint32_t lastStackLogMs = 0;

  for (;;) {
    // Commands
    while (audioCommandQueue && xQueueReceive(audioCommandQueue, &cmd, 0) == pdTRUE) {
      switch (cmd.type) {
        case CMD_PLAY:
          // New track: reset retry state.
          g_retry_pending = false;
          g_retry_count = 0;
          start_playback_internal(cmd.path, g_current_start_mode);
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

  // Demo-safe guard: ignore 0..5% volume commands while training music is active.
  if (g_headphone_program_active && p <= 5) {
    Serial.printf("[AUDIO] IGNORE volume %u%% while training music is active (%s)\n",
                  p, g_now_path);
    if (g_i2s) g_i2s->SetGain(g_gain);
    break;
  }

  g_gain = percent_to_gain(p);

  // Keep a little headroom for preview/test playback so the 90 -> 100% step
  // does not hit the very top of the analog/digital path.
  if (!g_music_playback_active && g_current_start_mode == AudioStartMode::Preview && g_gain > 0.92f) {
    g_gain = 0.92f;
  }

  g_lr_mul_l = 1.0f;
  g_lr_mul_r = 1.0f;

  if (g_i2s) {
    g_i2s->SetLRMul(g_lr_mul_l, g_lr_mul_r);
  }

  Serial.printf("[AUDIO] Requested volume: %u%% -> base_gain=%.4f (LR=1.00/1.00)\n",
                p, g_gain);

  if (g_i2s && g_running && !g_paused) {
    audio_schedule_gain_ramp(g_gain, AUDIO_FADE_VOLSTEP_MS);
  }
} break;

        
        case CMD_SET_VOLUME_LR_PERCENT: {
          uint8_t pl = cmd.volume_percent_l;
          uint8_t pr = cmd.volume_percent_r;
          if (pl > 100) pl = 100;
          if (pr > 100) pr = 100;

          float gl = percent_to_gain(pl);
          float gr = percent_to_gain(pr);
          float base = (gl > gr) ? gl : gr;

          if (!g_music_playback_active && g_current_start_mode == AudioStartMode::Preview && base > 0.92f) {
            base = 0.92f;
          }

          g_gain = base;
          if (base <= 0.000001f) {
            g_lr_mul_l = 0.0f;
            g_lr_mul_r = 0.0f;
          } else if (!g_track_end_pending) {
            g_lr_mul_l = gl / base;
            g_lr_mul_r = gr / base;
          }

          if (g_i2s) {
            g_i2s->SetLRMul(g_lr_mul_l, g_lr_mul_r);
          }

          Serial.printf("[AUDIO] Requested volume LR: L=%u%% R=%u%% -> base_gain=%.4f (LR=%.3f/%.3f)\n",
                        pl, pr, g_gain, g_lr_mul_l, g_lr_mul_r);

          if (g_i2s && g_running && !g_paused) audio_schedule_gain_ramp(g_gain, AUDIO_FADE_VOLSTEP_MS);
        } break;

        case CMD_SET_NOTCH_FILTERS:
          for (int i = 0; i < 6; ++i) g_notch_filters[i] = cmd.notch_filters[i];
          break;

        case CMD_RELEASE_OUTPUT:
          // Release the output object only when playback is already stopped.
          if (!g_running && g_i2s) {
            delete g_i2s;
            g_i2s = nullptr;
          }
          break;

        default:
          break;
      }
    }

    // Smooth gain updates run continuously, including pause/resume fades.
    audio_gain_tick();

    // Playback loop
    if (g_running && g_dec) {
      if (!g_paused) {
                if (g_dec->isRunning()) {
          if (!g_track_end_pending && !g_dec->loop()) {
            // Decoder loop() FALSE may be either natural end or a decode fault.
            // Do not hard-drop the path immediately; first do a very short fade-out
            // to reduce track-handoff clicks, then signal track end to protocol.
            Serial.printf("[AUDIO] Track end detected -> handoff fade (%s)\n", g_now_path);
            g_track_end_pending = true;
            g_track_end_is_decode_fail = true;
            g_track_end_resume_gain = g_gain;
            audio_schedule_gain_ramp(0.0f, AUDIO_TRACK_END_FADE_MS);
            g_track_end_due_ms = millis() + AUDIO_TRACK_END_FADE_MS;
          }
        } else {
          if (!g_track_end_pending) {
            // Natural end of track.
            Serial.printf("[AUDIO] Track end detected -> handoff fade (%s)\n", g_now_path);
            g_track_end_pending = true;
            g_track_end_is_decode_fail = false;
            g_track_end_resume_gain = g_gain;
            audio_schedule_gain_ramp(0.0f, AUDIO_TRACK_END_FADE_MS);
            g_track_end_due_ms = millis() + AUDIO_TRACK_END_FADE_MS;
          }
        }
      }
    }

    if (g_track_end_pending && (int32_t)(millis() - g_track_end_due_ms) >= 0) {
      if (g_dec) g_dec->stop();
      cleanup_decoder();
      g_music_playback_active = false;
      g_headphone_program_active = false;
      g_retry_count = 0;
      g_retry_pending = false;
      g_force_seamless_handoff = true;
      g_track_end_pending = false;
      g_track_ended = true;
      Serial.printf("[AUDIO] Track handoff ready (%s)\n", g_now_path);
      g_track_end_is_decode_fail = false;
    }


    // Retry scheduler for the same track.
    if (!g_running && g_retry_pending && (int32_t)(millis() - g_retry_due_ms) >= 0) {
      g_retry_pending = false;
      Serial.printf("[AUDIO] Retry start (%u) (%s)\n", (unsigned)g_retry_count, g_now_path);
      // Restart with the current gain and route state.
      audio_start_playback_ex(g_now_path, g_current_start_mode);
    }

    // Random LP/HP switching scheduler.
    alt_filter_tick(millis());

    if (!g_running && (millis() - lastStackLogMs >= 30000)) {
      lastStackLogMs = millis();
      UBaseType_t hw = uxTaskGetStackHighWaterMark(nullptr);
      Serial.printf("[AUDIO] stack high watermark: %u words (~%u bytes free)\n",
                    (unsigned)hw, (unsigned)(hw * sizeof(StackType_t)));
    }

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

bool audio_start_playback_ex(const char* path, AudioStartMode mode)
{
  if (!audioCommandQueue || !path || !*path) return false;

  g_current_start_mode = mode;

  AudioCommand c;
  c.type = CMD_PLAY;
  strncpy(c.path, path, AUDIO_CMD_PATH_MAX - 1);
  c.path[AUDIO_CMD_PATH_MAX - 1] = 0;

  return (xQueueSend(audioCommandQueue, &c, 0) == pdTRUE);
}

bool audio_start_playback(const char* path)
{
  return audio_start_playback_ex(path, AudioStartMode::Preview);
}

bool audio_start_playback(const String& path)
{
  return audio_start_playback(path.c_str());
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
  // DEMO-SAFE HARD GUARD:
  // Ha tréningzene szól, 0..5% hangerőparancsot teljesen eldobjuk.
  if (g_headphone_program_active && percent <= 5) {
    Serial.printf("[AUDIO] DROP volume %u%% while training music is active (%s)\n",
                  percent, g_now_path);
    return;
  }

  if (!audioCommandQueue) return;

  AudioCommand c;
  c.type = CMD_SET_VOLUME_PERCENT;
  c.volume_percent = percent;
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

// Headphone jack detection via the Module Audio controller over I2C.
// Uses shared I2C lock, cache and debounce for stable runtime behaviour.
static bool hpdet_read_reg(uint8_t& value)
{
  if (!i2c_lock(80)) return false;

  Wire.beginTransmission(HPDET_I2C_ADDR);
  Wire.write(HPDET_REG);
  uint8_t err = Wire.endTransmission(false);
  if (err != 0) {
    i2c_unlock();
    return false;
  }

  uint8_t n = Wire.requestFrom((int)HPDET_I2C_ADDR, 1);
  if (n != 1) {
    i2c_unlock();
    return false;
  }

  value = Wire.read();
  i2c_unlock();
  return true;
}

static bool hpdet_decode_inserted(uint8_t regv)
{
  const bool bit_set = ((regv & HPDET_MASK) != 0);
  return HPDET_ACTIVE_LOW ? !bit_set : bit_set;
}

static inline void audio_arm_headphone_grace(uint32_t ms)
{
  g_hp_grace_until_ms = millis() + ms;
}

bool audio_headphone_inserted()
{
  const uint32_t now = millis();

  if ((int32_t)(g_hp_grace_until_ms - now) > 0) {
    return g_hp_cached_ms ? g_hp_cached : g_hp_stable;
  }

  static uint32_t g_hp_last_poll_ms = 0;
  static constexpr uint32_t HP_POLL_MS = 250;

  // Poll ritkítás: a stabil állapotot adjuk vissza, ha túl korán kérdezik újra.
  if ((now - g_hp_last_poll_ms) < HP_POLL_MS) {
    return g_hp_stable;
  }
  g_hp_last_poll_ms = now;

  uint8_t regv = 0;
  if (!hpdet_read_reg(regv)) {
    // I2C hiba esetén maradjon a legutóbbi stabil/cache-elt állapot.
    if ((now - g_hp_cached_ms) <= HP_CACHE_MS) {
      return g_hp_cached;
    }
    return g_hp_stable;
  }

  const bool raw = hpdet_decode_inserted(regv);

  if (raw != g_hp_last_raw) {
    g_hp_last_raw = raw;
    g_hp_last_change_ms = now;
  }

  if ((now - g_hp_last_change_ms) >= HP_DEBOUNCE_MS) {
    g_hp_stable = raw;
  }

  g_hp_cached = g_hp_stable;
  g_hp_cached_ms = now;
  return g_hp_stable;
}

// -----------------------------------------------------------------------------
// Extra helpers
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
  // Force the internal speaker amplifier state when needed.
  axp192_speaker_en(on);
}
