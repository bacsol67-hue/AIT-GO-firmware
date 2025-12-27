#include "prompts.h"

#include <M5Unified.h>
#include <SD.h>
#include <Arduino.h>

#if __has_include(<esp_heap_caps.h>)
  #include <esp_heap_caps.h>
#endif

static void* alloc_prompt_buf(size_t len) {
#if __has_include(<esp_heap_caps.h>)
  // Core2 általában PSRAM-os; ha elérhető, oda tesszük.
  void* p = heap_caps_malloc(len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (p) return p;
#endif
  return malloc(len);
}

static void free_prompt_buf(void* p) {
#if __has_include(<esp_heap_caps.h>)
  heap_caps_free(p);
#else
  free(p);
#endif
}

// ---- M5Unified API-eltérések kezelése (különböző verziók) ----
template <typename T>
static auto speaker_begin_impl(T& s, int) -> decltype(s.begin(), void()) { s.begin(); }
template <typename T>
static void speaker_begin_impl(T&, ...) {}

template <typename T>
static auto speaker_end_impl(T& s, int) -> decltype(s.end(), void()) { s.end(); }
template <typename T>
static void speaker_end_impl(T&, ...) {}

template <typename T>
static auto speaker_stop_impl(T& s, int) -> decltype(s.stop(), void()) { s.stop(); }
template <typename T>
static void speaker_stop_impl(T&, ...) {}

template <typename T>
static auto speaker_stopWav_impl(T& s, int) -> decltype(s.stopWav(), void()) { s.stopWav(); }
template <typename T>
static void speaker_stopWav_impl(T&, ...) {}

template <typename T>
static auto speaker_setEnable_impl(T& s, bool en, int) -> decltype(s.setEnable(en), void()) { s.setEnable(en); }
template <typename T>
static void speaker_setEnable_impl(T&, bool, ...) {}

template <typename T>
static auto speaker_tone_try(T& s, uint16_t f, uint16_t ms, int) -> decltype(s.tone(f, ms), bool()) {
  s.tone(f, ms);
  return true;
}
template <typename T>
static bool speaker_tone_try(T&, uint16_t, uint16_t, ...) { return false; }

template <typename T>
static auto speaker_playTone_try(T& s, uint16_t f, uint16_t ms, int) -> decltype(s.playTone(f, ms), bool()) {
  s.playTone(f, ms);
  return true;
}
template <typename T>
static bool speaker_playTone_try(T&, uint16_t, uint16_t, ...) { return false; }

static void speaker_enable(uint8_t volume) {
  // egyes M5Unified verziókban a Speaker csak begin() után él
  speaker_begin_impl(M5.Speaker, 0);
  speaker_setEnable_impl(M5.Speaker, true, 0);
  M5.Speaker.setVolume(volume);
}

static void speaker_disable() {
  // Zajelkerülés: prompt/beep után azonnal némítunk és kikapcsoljuk a hangszórót.
  speaker_stopWav_impl(M5.Speaker, 0);
  speaker_stop_impl(M5.Speaker, 0);
  M5.Speaker.setVolume(0);
  speaker_setEnable_impl(M5.Speaker, false, 0);
  speaker_end_impl(M5.Speaker, 0);
}

static void speaker_wait_done(uint32_t max_wait_ms = 15000) {
  uint32_t t0 = millis();
  while (M5.Speaker.isPlaying()) {
    M5.update();
    delay(10);
    if (max_wait_ms && (millis() - t0) > max_wait_ms) break;
  }
}

bool prompts_play_wav_sd(const char* path, uint8_t volume, bool wait_done) {
  if (!path || !*path) return false;

  if (!SD.begin()) {
    Serial.println("[PROMPT] SD not ready");
    return false;
  }

  File f = SD.open(path, FILE_READ);
  if (!f) {
    Serial.printf("[PROMPT] missing: %s\n", path);
    return false;
  }

  const size_t len = (size_t)f.size();
  if (len < 16) {
    Serial.printf("[PROMPT] invalid size: %s (%u)\n", path, (unsigned)len);
    f.close();
    return false;
  }

  void* buf = alloc_prompt_buf(len);
  if (!buf) {
    Serial.printf("[PROMPT] alloc failed (%u): %s\n", (unsigned)len, path);
    f.close();
    return false;
  }

  size_t n = f.read((uint8_t*)buf, len);
  f.close();

  if (n != len) {
    Serial.printf("[PROMPT] read failed: %s (%u/%u)\n", path, (unsigned)n, (unsigned)len);
    free_prompt_buf(buf);
    return false;
  }

  // Biztos ami biztos: a beépített hangszóró legyen aktív.
  // FONTOS: a prompt után azonnal némítjuk/kikapcsoljuk, hogy ne legyen fehér zaj.
  speaker_enable(volume);

  bool ok = M5.Speaker.playWav((const uint8_t*)buf, len, 1, -1, true);
  if (!ok) {
    Serial.printf("[PROMPT] playWav failed: %s\n", path);
    speaker_disable();
    free_prompt_buf(buf);
    return false;
  }

  // A promptokat jelenleg mindig blokkolva játsszuk le (zene előtt/után),
  // mert a buffer élettartama kritikus. Ha valaha nem-blokkoló mód kell,
  // akkor át kell alakítani (buffer megtartása + későbbi felszabadítás).
  (void)wait_done;
  speaker_wait_done(20000);

  // Lejátszás vége után AZONNAL csend és speaker OFF, hogy ne jöjjön fehér zaj.
  speaker_disable();

  free_prompt_buf(buf);
  return true;
}

bool prompts_beep(uint16_t freq_hz, uint16_t duration_ms, uint8_t volume) {
  // Rövid UI beep: csak addig éljen a speaker, amíg a hang szól.
  speaker_enable(volume);

  // Különböző M5Unified verziókban tone()/playTone() név eltérhet.
  bool ok = speaker_tone_try(M5.Speaker, freq_hz, duration_ms, 0);
  if (!ok) ok = speaker_playTone_try(M5.Speaker, freq_hz, duration_ms, 0);

  // Ha a tone blokkoló, ez csak minimális extra; ha nem, akkor kivárjuk.
  delay(duration_ms + 10);
  speaker_wait_done(2000);
  speaker_disable();
  return ok;
}
