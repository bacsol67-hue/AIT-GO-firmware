#include <Arduino.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <Wire.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#include <AudioGenerator.h>
#include <AudioGeneratorWAV.h>
#include <AudioGeneratorMP3.h>
#include <AudioFileSourceSD.h>
#include <AudioFileSourceID3.h>
#include <AudioFileSourceBuffer.h>
#include <AudioOutputI2S.h>

#include "audio.h"
#include "audio_commands.h"
#include "state.h"
#include "AudioOutputA2DP.h"
#include <Wire.h>
// --- M5Stack Audio Module (ES8388) ---
#include "audio_i2c.hpp"
#include "es8388.hpp"
#include <math.h>

// ====== I/O kiosztás az Audio Module-hoz ======
#define SYS_I2C_SDA_PIN   21
#define SYS_I2C_SCL_PIN   22
#define SYS_I2S_MCLK_PIN  0
#define SYS_I2S_SCLK_PIN  19   // BCK
#define SYS_I2S_LRCK_PIN  27   // LRCK/WS
#define SYS_I2S_DOUT_PIN  2    // DAC DOUT (ESP32 -> ES8388)

// ====== Külső queue (a main.cpp definiálja) ======
extern QueueHandle_t audioCommandQueue;

// ====== Belső állapot ======
static AudioI2c g_audio_dev;
static ES8388   g_es8388(&Wire, SYS_I2C_SDA_PIN, SYS_I2C_SCL_PIN);

static portMUX_TYPE g_atomic_mux = portMUX_INITIALIZER_UNLOCKED;

static volatile bool g_is_playing   = false;
static volatile bool g_is_paused    = false;
// Track-vége esemény számláló (STOP/PAUSE nem növeli). Protokoll ebből indít következő számot.
static volatile uint32_t g_track_end_seq = 0;
static uint32_t          g_track_end_seq_consumed = 0;
static volatile bool g_bt_connected = false;
static volatile int  g_bt_battery   = -1;
static char g_bt_name_safe[32] = {0};

static AudioOutputType g_desired_output = OUTPUT_I2S;
static AudioOutput    *g_out            = nullptr;
static float           g_last_gain      = 1.0f;   // utolsó beállított (master-rel együtt) lineáris gain
// Globális digitális master gain (terápiás anyagok -18 dBFS normalizálva)
// ~ +12 dB ≈ 4× szorzó
static constexpr float MASTER_GAIN_DB = 12.0f;

// 0–100% → dBFS → lineáris gain
// 0% = némítás, 100% ≈ 0 dBFS, közte -45..0 dBFS tartomány

static float percent_to_gain_dbfs(uint8_t percent) {
  if (percent == 0) return 0.0f;
  if (percent > 100) percent = 100;

  const float dB_min = -45.0f;   // alsó határ
  const float dB_max = 0.0f;     // felső határ (0 dBFS környéke)

  float t  = (float)percent / 100.0f;
  float db = dB_min + (dB_max - dB_min) * t;

  // dB → lineáris szint
  float gain = powf(10.0f, db / 20.0f);
  return gain;
}

static AudioGenerator        *g_decoder  = nullptr;
static AudioFileSourceSD     *g_fs_sd    = nullptr;
static AudioFileSourceBuffer *g_fs_buf   = nullptr;
static AudioFileSourceID3    *g_fs_id3   = nullptr;

static DeviceConfig g_cfg{};
static bool g_i2cInited = false;

// ====== Segéd ======
static bool endsWithIgnoreCase(const String& s, const char* suf) {
  size_t n = s.length(), m = strlen(suf);
  if (m > n) return false;
  for (size_t i = 0; i < m; ++i) {
    char a = (char)tolower((int)s[n - m + i]);
    char b = (char)tolower((int)suf[i]);
    if (a != b) return false;
  }
  return true;
}

static void destroy_decoder(bool ended_naturally = false) {
  if (g_decoder) {
    g_decoder->stop();
    delete g_decoder;
    g_decoder = nullptr;
  }
  if (g_fs_id3) { delete g_fs_id3;  g_fs_id3  = nullptr; }
  if (g_fs_buf) { delete g_fs_buf;  g_fs_buf  = nullptr; }
  if (g_fs_sd)  { delete g_fs_sd;   g_fs_sd   = nullptr; }

  portENTER_CRITICAL(&g_atomic_mux);
  g_is_playing = false;
  g_is_paused  = false;
  if (ended_naturally) {
    g_track_end_seq++;
  }
  portEXIT_CRITICAL(&g_atomic_mux);
}

static void destroy_output() {
  if (g_out) { g_out->stop(); delete g_out; g_out = nullptr; }
}

static AudioOutput* make_output(AudioOutputType t) {
  destroy_output();

  if (t == OUTPUT_I2S) {
    auto *o = new AudioOutputI2S(0, AudioOutputI2S::EXTERNAL_I2S);
    o->SetPinout(SYS_I2S_SCLK_PIN, SYS_I2S_LRCK_PIN, SYS_I2S_DOUT_PIN); // 19,27,2
    o->SetRate(44100);
    o->SetBitsPerSample(16);
    o->SetChannels(2);
    return o;
  }

  if (t == OUTPUT_A2DP) {
    auto *o = new AudioOutputA2DP();
    ((AudioOutputA2DP*)o)->SetDeviceName(g_cfg.bt_local_name.c_str());
    ((AudioOutputA2DP*)o)->SetStatusCallback([](A2DPStatus st, const void *param){
      if (st == A2DP_CONNECTED) {
        portENTER_CRITICAL(&g_atomic_mux);
        g_bt_connected = true;
        strncpy(g_bt_name_safe, param ? (const char*)param : "BT", sizeof(g_bt_name_safe)-1);
        portEXIT_CRITICAL(&g_atomic_mux);
      } else if (st == A2DP_DISCONNECTED) {
        portENTER_CRITICAL(&g_atomic_mux);
        g_bt_connected = false;
        g_bt_name_safe[0] = 0;
        portEXIT_CRITICAL(&g_atomic_mux);
      }
    });
    ((AudioOutputA2DP*)o)->SetBatteryCallback([](int pct){
      portENTER_CRITICAL(&g_atomic_mux);
      g_bt_battery = pct;
      portEXIT_CRITICAL(&g_atomic_mux);
    });
    ((AudioOutputA2DP*)o)->begin(g_cfg.bt_name.c_str());
    return o;
  }

  return nullptr;
}

static bool start_playback(const char* path) {
  destroy_decoder();

  if (!SD.exists(path)) {
    Serial.printf("[AUDIO] Fájl nem létezik: %s\n", path);
    return false;
  }

  g_fs_sd = new AudioFileSourceSD();
  if (!g_fs_sd->open(path)) {
    Serial.printf("[AUDIO] Nem nyitható (SD.open sikertelen): %s\n", path);
    delete g_fs_sd; g_fs_sd = nullptr;
    return false;
  }

  // Nagyobb, 64 kB-os buffer PSRAM esetén, 16 kB belső RAM esetén.
  size_t bufsize = psramFound() ? (1024 * 1024) : (64 * 1024);
  g_fs_buf = new AudioFileSourceBuffer(g_fs_sd, bufsize);
  g_fs_id3 = new AudioFileSourceID3(g_fs_buf);

  if (!g_out) {
    g_out = make_output(g_desired_output);
  }

  if (endsWithIgnoreCase(String(path), ".wav")) {
    g_decoder = new AudioGeneratorWAV();
  } else if (endsWithIgnoreCase(String(path), ".mp3")) {
    g_decoder = new AudioGeneratorMP3();
  } else {
    Serial.println("[AUDIO] Ismeretlen kiterjesztés (csak WAV/MP3).");
    destroy_decoder();
    return false;
  }

  Serial.printf("[AUDIO] Decoder begin... (%s)\n", path);
  if (!g_decoder->begin(g_fs_id3, g_out)) {
    Serial.println("[AUDIO] Dekóder begin() hiba.");
    destroy_decoder();
    return false;
  }

  portENTER_CRITICAL(&g_atomic_mux);
  g_is_playing = true;
  g_is_paused  = false;
  portEXIT_CRITICAL(&g_atomic_mux);

  Serial.printf("[AUDIO] Lejátszás ELINDULT: %s\n", path);
  return true;
}

static void handle_cmd(const AudioCommand& cmd) {
  switch (cmd.type) {
    case CMD_PLAY:
      start_playback(cmd.filename);
      break;

    case CMD_STOP:
      destroy_decoder();
      break;

    // Soft pause: dekóder és fájlpozíció megmarad, RESUME ugyanonnan folytat.
    case CMD_PAUSE:
      portENTER_CRITICAL(&g_atomic_mux);
      g_is_paused = true;
      portEXIT_CRITICAL(&g_atomic_mux);
      // opcionális: gain 0-ra, hogy azonnal csönd legyen
      if (g_out) g_out->SetGain(0.0f);
      break;

    case CMD_RESUME:
      portENTER_CRITICAL(&g_atomic_mux);
      g_is_paused = false;
      portEXIT_CRITICAL(&g_atomic_mux);
      if (g_out) g_out->SetGain(g_last_gain);
      break;

    case CMD_RELEASE_OUTPUT:
      // Promptok (M5.Speaker) előtt: szabadítsuk fel az I2S-t.
      destroy_decoder();
      destroy_output();
      break;

    case CMD_SET_NOTCH_FILTERS:
      // ha kell, itt kezeld a notch szűrők állapotát (cmd.notch_filters)
      break;

    case CMD_SET_OUTPUT:
      audio_set_output_mode(cmd.output_mode);
      break;

    // Master gain minden aktív kimenetre (I2S / A2DP)
    // Itt már lineáris 0.0..1.0 gain érkezik a queue-ból
    case CMD_SET_VOLUME: {
      float gain = cmd.volume;
      if (gain < 0.0f) gain = 0.0f;
      if (gain > 1.0f) gain = 1.0f;

      // Globális master gain (+12 dB) a -18 dBFS-re normalizált hanganyagokhoz.
      // Ez nagyjából 4× szorzó. A biztonság kedvéért 4.0 fölé nem engedjük.
      if (gain > 0.0f) {
        const float master = powf(10.0f, MASTER_GAIN_DB / 20.0f);
        gain *= master;
        if (gain > 4.0f) gain = 4.0f;
      }

      if (g_out) {
        g_out->SetGain(gain);
        g_last_gain = gain;
        Serial.printf(
          "[AUDIO] Output gain set: %.0f%% (type=%d)\n",
          gain * 100.0f,
          (int)g_desired_output
        );
      } else {
        Serial.printf(
          "[AUDIO] Gain set requested but no output active: %.0f%%\n",
          gain * 100.0f
        );
      }
      break;
    }
  }
}

// ====== Publikus API (audio.h) ======
void audio_setup() {
  if (!g_i2cInited) {
    Wire.begin(SYS_I2C_SDA_PIN, SYS_I2C_SCL_PIN);
    g_i2cInited = true;
  }

  g_audio_dev.begin(&Wire, SYS_I2C_SDA_PIN, SYS_I2C_SCL_PIN);
  g_audio_dev.setHPMode(AUDIO_HPMODE_NATIONAL); // CTIA

  if (!g_es8388.init()) {
    Serial.println("[AUDIO] ES8388 init FAIL");
  } else {
    g_es8388.setDACOutput(DAC_OUTPUT_OUT1);                 // HP kimenet
    g_es8388.setDACVolume(80);                              // 0..100
    g_es8388.setBitsSample(ES_MODULE_DAC, BIT_LENGTH_16BITS);
    g_es8388.setSampleRate(SAMPLE_RATE_44K);                // 44.1 kHz
    Serial.println("[AUDIO] ES8388 init OK");
  }

  if (!SD.begin(4, SPI, 40000000)) {
    Serial.println("[AUDIO] SD init hiba!");
  } else {
    Serial.println("[AUDIO] SD OK.");
  }
}

void audio_start_core0_task(const DeviceConfig& cfg) {
  g_cfg = cfg;
  strncpy(g_bt_name_safe, cfg.bt_name.c_str(), sizeof(g_bt_name_safe)-1);
}

void audio_set_output_mode(AudioOutputType t) {
  g_desired_output = t;
  if (g_out) {
    destroy_output();
    g_out = make_output(g_desired_output);
  }
}

// Jelenlegi kimeneti mód lekérdezése (I2S / A2DP)
AudioOutputType audio_get_output_type() {
  return g_desired_output;
}

bool audio_start_playback(const char* filename) {
  // Jelen verzió: csak VEZETÉKES fejhallgató engedélyezett.
  if (!audio_headphone_inserted()) {
    Serial.println("[AUDIO] Lejátszás blokkolva: nincs vezetékes fejhallgató (jack).");
    return false;
  }
  if (!audioCommandQueue) return false;
  AudioCommand cmd{};
  cmd.type = CMD_PLAY;
  strlcpy(cmd.filename, filename, sizeof(cmd.filename));
  // Kis timeout: ha épp egyszerre több komponens küld parancsot, ne vesszen el.
  BaseType_t ok = xQueueSend(audioCommandQueue, &cmd, pdMS_TO_TICKS(20));
  if (ok != pdTRUE) {
    Serial.println("[AUDIO] CMD_PLAY queue full – indítás elutasítva.");
    return false;
  }
  return true;
}

void audio_stop_playback() {
  if (!audioCommandQueue) return;
  AudioCommand cmd{};
  cmd.type = CMD_STOP;
  xQueueSend(audioCommandQueue, &cmd, 0);
}

void audio_pause_playback() {
  if (!audioCommandQueue) return;
  AudioCommand cmd{};
  cmd.type = CMD_PAUSE;
  xQueueSend(audioCommandQueue, &cmd, 0);
}

void audio_resume_playback() {
  if (!audioCommandQueue) return;
  AudioCommand cmd{};
  cmd.type = CMD_RESUME;
  xQueueSend(audioCommandQueue, &cmd, 0);
}

void audio_release_output() {
  if (!audioCommandQueue) return;
  AudioCommand cmd{};
  cmd.type = CMD_RELEASE_OUTPUT;
  xQueueSend(audioCommandQueue, &cmd, 0);
}
void audio_set_volume_percent(uint8_t percent) {
  if (!audioCommandQueue) return;
  if (percent > 100) percent = 100;

  float gain = percent_to_gain_dbfs(percent);

  AudioCommand cmd{};
  cmd.type   = CMD_SET_VOLUME;
  cmd.volume = gain;  // 0.0 .. 1.0 lineáris gain

  xQueueSend(audioCommandQueue, &cmd, 0);

  Serial.printf("[AUDIO] Requested volume: %u%% -> gain=%.4f\n",
                (unsigned)percent, gain);
}
void audio_set_volume_dbfs(float dbfs) {
  if (!audioCommandQueue) return;

  // Biztonságos clamp
  if (dbfs <= -80.0f) {
    // gyakorlatilag némítás
    AudioCommand cmd{};
    cmd.type   = CMD_SET_VOLUME;
    cmd.volume = 0.0f;
    xQueueSend(audioCommandQueue, &cmd, 0);
    return;
  }
  if (dbfs > 0.0f) dbfs = 0.0f;

  float gain = powf(10.0f, dbfs / 20.0f);

  AudioCommand cmd{};
  cmd.type   = CMD_SET_VOLUME;
  cmd.volume = gain;
  xQueueSend(audioCommandQueue, &cmd, 0);

  Serial.printf("[AUDIO] Requested volume: %.1f dBFS -> gain=%.4f\n",
                dbfs, gain);
}

void audio_set_notch_filters(const bool filters[6]) {
    if (!audioCommandQueue) return;
    AudioCommand cmd{};
    cmd.type = CMD_SET_NOTCH_FILTERS;
    memcpy(cmd.notch_filters, filters, 6);
    xQueueSend(audioCommandQueue, &cmd, 0);
}

bool audio_is_running() {
  bool playing;
  bool paused;
  portENTER_CRITICAL(&g_atomic_mux);
  playing = g_is_playing;
  paused  = g_is_paused;
  portEXIT_CRITICAL(&g_atomic_mux);
  // "running" = ténylegesen szól. Pause állapotban a dekóder megvan, de nem fut.
  return playing && !paused;
}

bool audio_is_paused() {
  bool v;
  portENTER_CRITICAL(&g_atomic_mux);
  v = g_is_paused;
  portEXIT_CRITICAL(&g_atomic_mux);
  return v;
}

bool audio_take_track_ended_event() {
  bool has = false;
  portENTER_CRITICAL(&g_atomic_mux);
  if (g_track_end_seq != g_track_end_seq_consumed) {
    g_track_end_seq_consumed = g_track_end_seq;
    has = true;
  }
  portEXIT_CRITICAL(&g_atomic_mux);
  return has;
}

bool audio_is_bt_connected() {
  bool v;
  portENTER_CRITICAL(&g_atomic_mux);
  v = g_bt_connected;
  portEXIT_CRITICAL(&g_atomic_mux);
  return v;
}

int audio_get_headphone_battery() {
  int v;
  portENTER_CRITICAL(&g_atomic_mux);
  v = g_bt_battery;
  portEXIT_CRITICAL(&g_atomic_mux);
  return v;
}

String audio_get_bt_connected_name() {
  char tmp[32];
  portENTER_CRITICAL(&g_atomic_mux);
  strlcpy(tmp, g_bt_name_safe, sizeof(tmp));
  portEXIT_CRITICAL(&g_atomic_mux);
  return String(tmp);
}

// ====== Audio task (CORE1) ======
// ====== Audio task (CORE1) ======
void audioTask(void *pvParameters) {
  // Egy sorban, hogy ne legyen "missing terminating \"" fordítási hiba
  Serial.printf("[AUDIO] task indul core=%d\n", xPortGetCoreID());

  QueueHandle_t q = (QueueHandle_t)pvParameters;
  AudioCommand cmd{};

  g_out = make_output(g_desired_output);

  for (;;) {
    // Parancsok kezelése (play/stop/volume stb.)
    while (xQueueReceive(q, &cmd, 0) == pdTRUE) {
      handle_cmd(cmd);
    }

    // PAUSE: a dekódert nem futtatjuk, így a fájlpozíció és a belső állapot megmarad.
    bool paused_now = false;
    portENTER_CRITICAL(&g_atomic_mux);
    paused_now = g_is_paused;
    portEXIT_CRITICAL(&g_atomic_mux);
    if (g_decoder && paused_now) {
      vTaskDelay(pdMS_TO_TICKS(2));
      continue;
    }

    // Dekóder futtatása – a cél: minél stabilabban tölteni az I2S kimenetet.
    // FONTOS BUGFIX: bizonyos AudioGenerator verziók a track végén úgy állnak le,
    // hogy isRunning() false lesz, de loop() már nem hívódik → a dekóder objektum
    // bennragad, g_is_playing true marad, és a protokoll nem indít következő tracket.
    if (g_decoder) {
      // PAUSE: dekódert és fájlpozíciót megtartjuk, csak nem hívjuk a loop()-ot.
      if (audio_is_paused()) {
        vTaskDelay(pdMS_TO_TICKS(2));
        continue;
      }
      if (g_decoder->isRunning()) {
        uint32_t t0 = micros();
        // Rövid burst: több loop() hívás, de korlátozott idő alatt
        for (int i = 0; i < 10; ++i) {
          if (!g_decoder->loop()) {
            // Track vége (vagy dekóder hiba) → protokoll indíthassa a következőt.
            destroy_decoder(true);
            break;
          }
          // Ne töltsünk túl sok időt egyben itt; hagyjunk helyet más feladatoknak is.
          if ((uint32_t)(micros() - t0) > 2500) break;  // ~2.5 ms
        }
        // Rövid blokkolás, hogy az Arduino loopTask (protocol/ui) is biztosan fusson.
        vTaskDelay(pdMS_TO_TICKS(1));
      } else {
        // Track vége / dekóder leállt: takarítás + g_is_playing false.
        // Track vége / dekóder leállt: takarítás + g_is_playing false + track end event.
        destroy_decoder(true);
        vTaskDelay(pdMS_TO_TICKS(2));
      }
    } else {
      // Nincs lejátszás → nyugodtan engedjük a CPU-t.
      vTaskDelay(pdMS_TO_TICKS(2));
    }
  }
}


// Module Audio (STM32G030) I2C címe és regiszter a jack érzékeléshez.
// Reg 0x20: 0 = INSERTED (bedugva), 1 = NOT INSERTED.  (Hivatalos protokoll PDF)
static constexpr uint8_t MODA_I2C_ADDR   = 0x33;
static constexpr uint8_t REG_HP_STATUS   = 0x20;

bool audio_headphone_inserted() {
  static uint32_t lastPoll = 0;
  static bool     lastVal  = false;

  uint32_t now = millis();
  if (now - lastPoll < 250) return lastVal;
  lastPoll = now;

  const uint8_t MODA_I2C_ADDR = 0x33;
  const uint8_t REG_HP_STATUS = 0x20;

  Wire.beginTransmission(MODA_I2C_ADDR);
  Wire.write(REG_HP_STATUS);
  if (Wire.endTransmission(false) != 0) return lastVal;

  if (Wire.requestFrom((int)MODA_I2C_ADDR, 1) != 1) return lastVal;
  uint8_t v = Wire.read();

  // <<< MEGFORDÍTVA: itt 1 = INSERTED >>>
  lastVal = (v != 0);
  return lastVal;
}