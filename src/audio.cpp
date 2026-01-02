#include "audio.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <Wire.h>
#include <SD.h>
#include <LittleFS.h>

// ESP8266Audio (works on ESP32 too)
#include <AudioFileSource.h>
#include <AudioFileSourceSD.h>
#include <AudioFileSourceFS.h>
#include <AudioGeneratorWAV.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

// ESP-IDF i2s driver (to forcibly release I2S0 if another lib already grabbed it)
#include <driver/i2s.h>

// ES8388 codec control (provided by the project / libdeps)
#include "es8388.hpp"

#include <math.h>

// main.cpp owns the command queue / task handle
extern QueueHandle_t audioCommandQueue;

// -----------------------------------------------------------------------------
// Hardware helpers
// -----------------------------------------------------------------------------

// AXP192 I2C address on Core2
static constexpr uint8_t AXP192_ADDR = 0x34;

// Speaker amplifier enable bit (Core2 / AXP192): reg 0x94, bit 0x04
// (Based on the M5Core2 Arduino library's AXP192 speaker enable implementation.)
static constexpr uint8_t AXP_SPK_REG = 0x94;
static constexpr uint8_t AXP_SPK_BIT = 0x04;

// Core2 internal I2C bus is on GPIO21/22. If Wire hasn't been started yet,
// the ESP32 Wire implementation keeps a NULL tx buffer and any write() will
// error out (exactly what you saw at boot).
static bool ensure_wire_ready()
{
  static bool once = false;
  static bool ok   = false;
  if (once) return ok;
  once = true;

  // Core2 internal I2C: use Wire1 on SDA=21 / SCL=22.
  // (M5Stack boards often reserve Wire1 for internal devices.)
  ok = Wire1.begin(21, 22, 100000);
  Wire1.setClock(100000);

  // Some builds return false if Wire1 was already started by another library.
  // In that case, probe the AXP192 (0x34) to confirm the bus is alive.
  if (!ok) {
    Wire1.beginTransmission(AXP192_ADDR);
    ok = (Wire1.endTransmission() == 0);
  }
  return ok;
}

static uint8_t axp_read(uint8_t reg)
{
  Wire1.beginTransmission(AXP192_ADDR);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return 0;
  if (Wire1.requestFrom((int)AXP192_ADDR, 1) != 1) return 0;
  return (uint8_t)Wire1.read();
}

static void axp_write(uint8_t reg, uint8_t val)
{
  Wire1.beginTransmission(AXP192_ADDR);
  Wire1.write(reg);
  Wire1.write(val);
  Wire1.endTransmission();
}

static void axp192_speaker_en(bool en)
{
  uint8_t v = axp_read(AXP_SPK_REG);
  if (en) v |= AXP_SPK_BIT;
  else    v &= (uint8_t)~AXP_SPK_BIT;
  axp_write(AXP_SPK_REG, v);
}

// Wired headphone detect (external MCU @0x33, REG 0x20, bit7=0 => inserted)
static bool headphone_inserted_i2c()
{
  const uint8_t DEV = 0x33;
  const uint8_t REG = 0x20;

  Wire1.beginTransmission(DEV);
  Wire1.write(REG);
  if (Wire1.endTransmission(false) != 0) return false;
  if (Wire1.requestFrom((int)DEV, 1) != 1) return false;

  uint8_t v = Wire1.read();
  return ((v & 0x80) == 0);
}

// -----------------------------------------------------------------------------
// Audio state
// -----------------------------------------------------------------------------

static ES8388 g_es8388(&Wire1, 21, 22);
static bool   g_codec_ready = false;

// Core2 + ES8388 routing defaults:
//   - headphone jack uses OUT1
//   - speaker amplifier uses OUT2
// If your hardware is wired differently, swap these two defines.
#ifndef AITGO_DAC_OUT_HEADPHONE
#define AITGO_DAC_OUT_HEADPHONE DAC_OUTPUT_OUT1
#endif
#ifndef AITGO_DAC_OUT_SPEAKER
#define AITGO_DAC_OUT_SPEAKER   DAC_OUTPUT_OUT2
#endif

static AudioFileSource* g_file = nullptr;
static AudioGenerator*    g_dec  = nullptr;
static AudioOutputI2S*    g_i2s  = nullptr;

static volatile bool g_running = false;
static volatile bool g_paused  = false;
static volatile bool g_track_ended = false;

static AudioOutputType g_output_type = OUTPUT_I2S;
static uint8_t g_dac_mask    = AUDIO_DAC_OUT_NONE;

static uint8_t g_volume_percent = 48;  // default matches earlier logs
static float   g_gain = 0.0676f;        // ~48% on the curve used in this project

// -----------------------------------------------------------------------------
// Utility
// -----------------------------------------------------------------------------

static bool ends_with_ci(const char* s, const char* suffix)
{
  if (!s || !suffix) return false;
  size_t ls = strlen(s);
  size_t lf = strlen(suffix);
  if (lf > ls) return false;
  const char* p = s + (ls - lf);
  for (size_t i = 0; i < lf; ++i) {
    char a = p[i];
    char b = suffix[i];
    if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
    if (a != b) return false;
  }
  return true;
}

static bool path_is_prompts(const char* path)
{
  if (!path) return false;
  // Any file under /prompts/ is routed to speaker.
  return (strstr(path, "/prompts/") != nullptr);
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
}

static void ensure_i2s_output()
{
  if (g_i2s) return;

  // Some libraries (notably M5Unified/M5.Speaker) may install an I2S0 driver early.
  // ESP8266Audio will then fail with:
  //   "I2S: register I2S object to platform failed"
  // When that happens, playback silently fails on the headphone jack.
  // We always force-uninstall any existing I2S driver before creating our own output.
  i2s_driver_uninstall(I2S_NUM_0);
  i2s_driver_uninstall(I2S_NUM_1);
  // Core2 / ES8388: wired audio uses the standard I2S pinout (BCK=12, WS=0, DOUT=2).
  // NOTE: Using I2S1 here caused "I2S: register I2S object to platform failed" on your build
  // and resulted in silent headphone output. Reverting to I2S0 restores the known-good path.
  g_i2s = new AudioOutputI2S(0, 1);  // port0, external I2S
  g_i2s->SetPinout(12, 0, 2);        // BCK=12, WS=0, DOUT=2 (Core2)
  g_i2s->SetGain(0.0f);
}

static void apply_dac_output(uint8_t mask)
{
  g_dac_mask = mask;

  // Always disable speaker amp unless we explicitly need speaker.
  bool need_speaker = (mask & AUDIO_DAC_OUT_SPEAKER) != 0;
  axp192_speaker_en(need_speaker);

  if (!g_codec_ready) return;

  if (mask == AUDIO_DAC_OUT_HEADPHONE) {
    // "Headphone-only" means speaker amp OFF, but the codec outputs must still be ON.
    // Different ES8388 headers/wirings map OUT1/OUT2 differently; using ALL is the
    // most robust way to avoid a silent headphone jack.
    g_es8388.setDACOutput(DAC_OUTPUT_ALL);
  } else if (mask == AUDIO_DAC_OUT_SPEAKER) {
    g_es8388.setDACOutput(AITGO_DAC_OUT_SPEAKER);
  } else {
    // DAC_OUTPUT_NONE is not available in all ES8388 headers; keep it portable.
    // Best effort:
    //  - NONE: keep codec on OUT1 only (speaker amp is already OFF)
    //  - BOTH: enable both OUT1+OUT2
    if (mask == AUDIO_DAC_OUT_NONE) {
      // Prefer a true OFF if available.
      #ifdef DAC_OUTPUT_NONE
        g_es8388.setDACOutput(DAC_OUTPUT_NONE);
      #else
        g_es8388.setDACOutput(AITGO_DAC_OUT_HEADPHONE);
      #endif
    } else {
      g_es8388.setDACOutput(DAC_OUTPUT_ALL);
    }
  }
}

static void recompute_gain_from_percent(uint8_t p)
{
  if (p > 100) p = 100;
  g_volume_percent = p;

  // Curve used in your logs:
  // gain = 10^(-2.251*(1 - p/100))
  float x = (float)p / 100.0f;
  g_gain = powf(10.0f, -2.251f * (1.0f - x));
}

static void start_playback_internal(const char* path)
{
  cleanup_decoder();
  ensure_i2s_output();

  // Routing rule: prompts -> speaker, everything else -> headphone.
  apply_dac_output(path_is_prompts(path) ? AUDIO_DAC_OUT_SPEAKER : AUDIO_DAC_OUT_HEADPHONE);

  if (!path || !path[0]) {
    Serial.printf("[AUDIO] Nem találom: (null)\n");
    apply_dac_output(AUDIO_DAC_OUT_NONE);
    return;
  }

  // Prompts (beeps + voice) may live on LittleFS or SD.
  // Music lives on SD.
  if (path_is_prompts(path)) {
    if (LittleFS.exists(path)) {
      g_file = new AudioFileSourceFS(LittleFS, path);
    } else if (SD.exists(path)) {
      g_file = new AudioFileSourceSD(path);
    } else {
      Serial.printf("[AUDIO] Nem találom (LittleFS/SD): %s\n", path);
      apply_dac_output(AUDIO_DAC_OUT_NONE);
      return;
    }
  } else {
    if (!SD.exists(path)) {
      Serial.printf("[AUDIO] Nem találom (SD): %s\n", path);
      apply_dac_output(AUDIO_DAC_OUT_NONE);
      return;
    }
    g_file = new AudioFileSourceSD(path);
  }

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

  // Fade-in: start muted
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

  // Quick fade-in
  const int steps = 10;
  for (int i = 1; i <= steps; ++i) {
    float gg = g_gain * (float)i / (float)steps;
    g_i2s->SetGain(gg);
    delay(8);
  }

  Serial.printf("[AUDIO] Lejátszás ELINDULT: %s\n", path);
}

static void pause_internal()
{
  if (!g_running) return;
  g_paused = true;
  if (g_i2s) g_i2s->SetGain(0.0f);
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

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

void audio_setup()
{
  Serial.println("[AUDIO] audio_setup()");

  if (!ensure_wire_ready()) {
    Serial.println("[AUDIO] I2C/Wire init FAIL (SDA=21,SCL=22) -> codec/power will not work");
    return;
  }

  // ES8388 init
  g_codec_ready = g_es8388.init();
  if (g_codec_ready) {
    Serial.println("[AUDIO] ES8388 init OK");

    // A codec init after reset often comes up with very low/zero output volume
    // depending on library defaults. Ensure a sensible default DAC volume so
    // headphone/speaker are actually audible.
    // (Range depends on the ES8388 wrapper; in the commonly used M5Stack
    // wrapper it's 0..100.)
    g_es8388.setDACVolume(60);
  } else {
    Serial.println("[AUDIO] ES8388 init FAIL (codec routing will be limited)");
  }

  // Ensure amp is OFF initially
  axp192_speaker_en(false);

  // Start silent
  apply_dac_output(AUDIO_DAC_OUT_NONE);
  recompute_gain_from_percent(g_volume_percent);
}

bool audio_begin()
{
  // Kept for backward compatibility. setup() calls audio_setup() explicitly.
  return true;
}

void audio_loop()
{
  // No-op: all work happens in audioTask()
}

void audio_start_core0_task(const DeviceConfig&)
{
  // In this project main.cpp already creates the core0 task.
  // Keep as a no-op for compatibility.
}

bool audio_start_playback(const char* filename)
{
  if (!audioCommandQueue || !filename) return false;

  AudioCommand c;
  c.type = CMD_PLAY;
  strncpy(c.path, filename, AUDIO_CMD_PATH_MAX - 1);
  c.path[AUDIO_CMD_PATH_MAX - 1] = 0;
  xQueueSend(audioCommandQueue, &c, 0);
  return true;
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

bool audio_is_playing() { return g_running && !g_paused; }
bool audio_is_paused()  { return g_paused; }
bool audio_is_running() { return g_running; }

bool audio_take_track_ended_event()
{
  if (g_track_ended) {
    g_track_ended = false;
    return true;
  }
  return false;
}

void audio_set_output_type(AudioOutputType type)
{
  if (!audioCommandQueue) return;
  AudioCommand c; c.type = CMD_SET_OUTPUT; c.output_type = (uint8_t)type;
  xQueueSend(audioCommandQueue, &c, 0);
}

AudioOutputType audio_get_output_type() { return g_output_type; }

void audio_set_volume(int percent)
{
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (!audioCommandQueue) {
    recompute_gain_from_percent((uint8_t)percent);
    return;
  }
  AudioCommand c; c.type = CMD_SET_VOLUME_PERCENT; c.volume_percent = (uint8_t)percent;
  xQueueSend(audioCommandQueue, &c, 0);
}

int audio_get_volume() { return (int)g_volume_percent; }

void audio_set_notch_filters(uint8_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t)
{
  // Kept for API compatibility (DSP not implemented here).
}

uint8_t audio_get_dac_output() { return g_dac_mask; }

void audio_set_dac_output(uint8_t mask)
{
  if (!audioCommandQueue) {
    apply_dac_output(mask);
    return;
  }
  AudioCommand c; c.type = CMD_SET_DAC_OUTPUT; c.dac_mask = mask;
  xQueueSend(audioCommandQueue, &c, 0);
}

void audio_set_speaker_amp(bool on)
{
  axp192_speaker_en(on);
}

void audio_set_codec_mute(bool mute)
{
  // ES8388 mute method isn't consistently available across headers.
  // Best-effort: silence output and/or amp.
  if (mute) {
    if (g_i2s) g_i2s->SetGain(0.0f);
    axp192_speaker_en(false);
  }
}

bool audio_codec_ready() { return g_codec_ready; }

void audio_release_output()
{
  if (!audioCommandQueue) {
    if (!g_running && g_i2s) {
      delete g_i2s;
      g_i2s = nullptr;
    }
    return;
  }
  AudioCommand c; c.type = CMD_RELEASE_OUTPUT;
  xQueueSend(audioCommandQueue, &c, 0);
}

bool audio_headphone_inserted() { return headphone_inserted_i2c(); }

bool audio_has_wired_output() { return audio_headphone_inserted(); }
bool audio_is_bt_connected() { return false; }
int  audio_get_headphone_battery() { return -1; }
String audio_get_bt_connected_name() { return String(); }

// -----------------------------------------------------------------------------
// Core0 task
// -----------------------------------------------------------------------------

void audioTask(void* pv)
{
  (void)pv;
  AudioCommand cmd;

  for (;;) {
    // Drain queue
    while (audioCommandQueue && xQueueReceive(audioCommandQueue, &cmd, 0) == pdTRUE) {
      switch (cmd.type) {
        case CMD_PLAY:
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
        case CMD_SET_VOLUME_PERCENT:
          recompute_gain_from_percent(cmd.volume_percent);
          if (g_i2s && g_running && !g_paused) g_i2s->SetGain(g_gain);
          break;
        case CMD_SET_NOTCH_FILTERS:
          // Not implemented.
          break;
        case CMD_RELEASE_OUTPUT:
          if (!g_running && g_i2s) {
            delete g_i2s;
            g_i2s = nullptr;
          }
          break;
        default:
          break;
      }
    }

    // Playback loop
    if (g_running && g_dec) {
      if (!g_paused) {
        if (g_dec->isRunning()) {
          if (!g_dec->loop()) {
            g_dec->stop();
          }
        } else {
          // Natural end
          cleanup_decoder();
          apply_dac_output(AUDIO_DAC_OUT_NONE);
          g_track_ended = true;
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
