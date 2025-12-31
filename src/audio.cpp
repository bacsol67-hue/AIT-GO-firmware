#include "audio.h"
#include "audio_commands.h"

#include <Arduino.h>
#include <Wire.h>
#include <SD.h>
#include <SPI.h>

// ESP8266Audio (ESP32-n is használható)
#include <AudioFileSourceSD.h>
#include <AudioGeneratorWAV.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

// ES8388 (Module-Audio / Core2 jellegű felépítés)
#include "es8388.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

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

// FONTOS: ne legyen globális ES8388 példány, mert egyes driverek a konstruktorban
// I2C-t inicializálnak (0,0 pin esetén ez hibát okozhat már a setup() előtt).
static ES8388* g_es8388 = nullptr;

// --- Codec / kimenet állapot ---
static bool    g_codec_ready = false;
static uint8_t g_dac_mask    = AUDIO_DAC_OUT_NONE;

static AudioFileSourceSD* g_file = nullptr;
static AudioGenerator*    g_dec  = nullptr;
static AudioOutputI2S*    g_i2s  = nullptr;

static volatile bool g_running = false;
static volatile bool g_paused  = false;

static AudioOutputType g_output_type = OUTPUT_I2S;

// Hangerő (log alapján): 20%->0.0158; 48%->0.0676; 90%->0.5957
static float g_gain = 0.0676f; // default ~48%

// Track-ended flag
static volatile bool g_track_ended = false;
static char g_now_path[AUDIO_CMD_PATH_MAX] = {0};

// Notch filter állapot (DSP későbbi lépés)
static bool g_notch_filters[6] = {false, false, false, false, false, false};

// -----------------------------------------------------------------------------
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
  (void)enable;
  // V3 STEP1i: ideiglenesen NEM piszkaljuk az AXP192 GPIO-t.
  // (Tobb Core2 revizio eseten ez a resz el tudja nemitani a teljes hangutat.)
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

  // ALAPELV: egyszerre csak az egyik legyen aktív
  // - HEADPHONE -> OUT1
  // - SPEAKER   -> OUT2
  // - NONE      -> NONE
  // - ALL       -> ALL (debug)
  if (mask == AUDIO_DAC_OUT_HEADPHONE) {
    // V3 STEP1i: stabilitási okból itt NEM kapcsolgatjuk az AXP192-t,
    // és kifejezetten az OUT1-re (fejhallgató) route-olunk.
    axp192_speaker_en(false);
    g_es8388->setDACOutput(DAC_OUTPUT_OUT1);
  } else if (mask == AUDIO_DAC_OUT_SPEAKER) {
    axp192_speaker_en(true);
    g_es8388->setDACOutput(DAC_OUTPUT_OUT2);
  } else if (mask == AUDIO_DAC_OUT_ALL) {
    axp192_speaker_en(true);
    g_es8388->setDACOutput(DAC_OUTPUT_ALL);
  } else {
    // "NONE": nincs valódi DAC_OUTPUT_NONE a driverben.
    // Itt csak a fejhallgató ágat választjuk, az I2S gain úgyis 0, ha nincs lejátszás.
    axp192_speaker_en(false);
    g_es8388->setDACOutput(DAC_OUTPUT_OUT1);
  }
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

  // ESP8266Audio: a 2. paraméter ESP32-n belső DAC módot is jelölhet.
  // Külső I2S (ES8388) esetén hagyjuk az alapértelmezett módot.
  g_i2s = new AudioOutputI2S(0);
  // ES8388 (Module Audio) I2S kimenet.
  g_i2s->SetPinout(SYS_I2S_BCK_PIN, SYS_I2S_LRCK_PIN, SYS_I2S_DOUT_PIN);
  g_i2s->SetGain(0.0f);              // induláskor némítunk, majd fade-in
}

static void start_playback_internal(const char* path)
{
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

  // nagyon gyors fade-in (pop/pukkanás ellen)
  const int steps = 10;
  for (int i = 1; i <= steps; i++) {
    float gg = g_gain * (float)i / (float)steps;
    g_i2s->SetGain(gg);
    delay(8);
  }

  Serial.printf("[AUDIO] Lejátszás ELINDULT: %s (gain=%.4f, dac_route=%u)\n",
                path, g_gain, (unsigned)g_dac_route);
  Serial.printf("[AUDIO] Route=HEADPHONE (OUT1), gain=%.4f\n", g_gain);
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
  Serial.println("[AUDIO] audio_setup()");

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

          // gain = 10^(-2.251*(1 - p/100))
          float x = (float)p / 100.0f;
          g_gain = powf(10.0f, -2.251f * (1.0f - x));
          Serial.printf("[AUDIO] Requested volume: %u%% -> gain=%.4f\n", p, g_gain);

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
            // loop hibával megállt (tipikusan I2S/SD/decoder gond)
            Serial.printf("[AUDIO] Decoder loop() FALSE -> stop (%s)\n", g_now_path);
            g_dec->stop();
          }
        } else {
          // természetes vég
          Serial.printf("[AUDIO] Track vége (%s)\n", g_now_path);
          cleanup_decoder();
          apply_dac_output(AUDIO_DAC_OUT_NONE);
          g_track_ended = true;
        }
      }
    }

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

// Fejhallgató jack detektálás a 0x33-as MCU-n (bit7=0 -> inserted)
bool audio_headphone_inserted()
{
  const uint8_t DEV = 0x33;
  const uint8_t REG = 0x20;

  Wire.beginTransmission(DEV);
  Wire.write(REG);
  if (Wire.endTransmission(false) != 0) return false;

  if (Wire.requestFrom((int)DEV, 1) != 1) return false;

  uint8_t v = Wire.read();
  return ((v & 0x80) == 0);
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