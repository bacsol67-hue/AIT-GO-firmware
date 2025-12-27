#include "protocol.h"
#include "ui.h"
#include "state.h"
#include "audio.h"
#include "time_mgr.h"
#include "prompts.h"

#include <Arduino.h>
#include <SD.h>
#include <vector>
#include <time.h>

// Egyszerűsített, "teszt üzemmódú" protokoll.
// Cél: terápia aktiválásakor elinduljon a soron következő zenei blokk,
// szűrők nélkül, a web UI által beállított hangerővel.

// --- Belső állapotok ---

static uint8_t   g_proto_state        = STATE_IDLE;
static bool      g_session_active     = false;
static uint8_t   g_session_block_num  = 0;   // 1..20
static String    g_session_client_id  = "";
static uint32_t  g_session_start_ms   = 0;
// PAUSE támogatás (egyszerű, audio-barát megoldás):
// - pause: eltesszük a még hátralévő másodperceket, és leállítjuk az audio dekódert
// - resume: a blokkon belüli lejátszás újraindul (a track elejéről), de a visszaszámláló folytatódik
static uint32_t  g_pause_remaining_sec = 0;
static uint32_t  g_pause_at_ms         = 0;

static std::vector<String> g_music_files;

// ÚJ: egy blokkhoz használt random-lejátszási pool (indexek a g_music_files-hoz)
static std::vector<int>    g_block_unused_indices;
// ÚJ: aktuálisan játszott track (UI-hoz később jól jöhet)
static String              g_current_track;

// --- Lejátszás-indítás / track-vég védelmek ---
// Audio parancsok aszinkron queue-n mennek az AudioTask felé. Ha a protocol_loop
// túl gyorsan fut, a "még nem indult el" állapotot tévesen track-végnek
// értelmezheti, és gyorsan kimeríti a blokkon belüli random poolt.
static bool     g_waiting_audio_start   = false;
static uint32_t g_waiting_audio_start_ms= 0;
static bool     g_prev_audio_running    = false;
static bool     g_pool_exhausted_logged = false;

static const int SESSION_BLOCKLEN_SEC = 30 * 60; // 30 perc

// Prompt wav fájlok (beépített hangszóró)
// Prompt WAV fájlok az SD kártyán.
// (A felhasználó SD struktúrája: /prompts/*.wav)
static const char* PROMPT_TRAINING_START      = "/prompts/training_start_hu.wav";
static const char* PROMPT_FIRST_HEARING_DONE  = "/prompts/first_hearing_done_hu.wav";
static const char* PROMPT_TODAY_DONE          = "/prompts/today_done_hu.wav";
static const char* PROMPT_TRAINING_DONE       = "/prompts/training_done_hu.wav";
static const char* PROMPT_TRAINING_COMPLETED  = "/prompts/training_completed_hu.wav";

// --- Segédfüggvények ---

static void proto_log(const String& msg) {
  Serial.print("[PROTO] ");
  Serial.println(msg);
}

static time_t get_current_timestamp() {
  struct tm rtcnow;
  if (timeMgr_readRtc(rtcnow)) {
    return mktime(&rtcnow);
  }
  return time(nullptr);
}

static time_t strip_to_local_day(time_t t) {
  struct tm tms;
  localtime_r(&t, &tms);
  tms.tm_hour = 0;
  tms.tm_min  = 0;
  tms.tm_sec  = 0;
  return mktime(&tms);
}

// SD:/musics beolvasása .wav / .mp3 fájlokra
static bool refresh_music_list_from_sd() {
  g_music_files.clear();

  File dir = SD.open("/musics");
  if (!dir || !dir.isDirectory()) {
    proto_log("/musics konyvtar nem elerheto az SD-n!");
    return false;
  }

  for (File entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    if (entry.isDirectory()) {
      entry.close();
      continue;
    }

    String name = entry.name();
    String lower = name;
    lower.toLowerCase();

    if (!lower.endsWith(".wav") && !lower.endsWith(".mp3")) {
      entry.close();
      continue;
    }

    String fullPath = name;
    if (!fullPath.startsWith("/")) {
      fullPath = String("/musics/") + fullPath;
    }

    g_music_files.push_back(fullPath);
    entry.close();
  }

  dir.close();

  if (g_music_files.empty()) {
    proto_log("/musics alatt nem talaltam lejatszhato fajlt.");
    return false;
  }

  proto_log(String("Zenei fajlok szama: ") + String(g_music_files.size()));
  return true;
}

// ÚJ: aktuális blokkhoz random lejátszási pool felépítése (minden track egyszer szerepelhet)
static bool build_block_pool_from_current_files() {
  g_block_unused_indices.clear();
  for (int i = 0; i < (int)g_music_files.size(); ++i) {
    g_block_unused_indices.push_back(i);
  }
  if (g_block_unused_indices.empty()) {
    proto_log("build_block_pool_from_current_files: ures zenei lista.");
    return false;
  }
  g_pool_exhausted_logged = false;
  return true;
}

// ÚJ: kiválasztja a blokk következő, MÉG NEM játszott trackjét és el is indítja
static bool start_next_track_in_block() {
  if (g_block_unused_indices.empty()) {
    proto_log("start_next_track_in_block: nincs tobb egyedi zene ebben a blokkban.");
    return false;
  }

  int pick_idx = random(0, g_block_unused_indices.size());
  if (pick_idx < 0) pick_idx = 0;
  if (pick_idx >= (int)g_block_unused_indices.size()) {
    pick_idx = g_block_unused_indices.size() - 1;
  }

  int track_index = g_block_unused_indices[pick_idx];
  g_block_unused_indices.erase(g_block_unused_indices.begin() + pick_idx);

  if (track_index < 0 || track_index >= (int)g_music_files.size()) {
    proto_log("start_next_track_in_block: ervenytelen track index.");
    return false;
  }

  g_current_track = g_music_files[track_index];
  proto_log(String("Blokk kovetkezo track: ") + g_current_track);

  // Ha nincs fejhallgató / BT, az audio modul majd eldönti, hogy engedi-e.
  audio_start_playback(g_current_track.c_str());

  // VÉDELEM: amíg a lejátszás ténylegesen el nem indul (audio_is_running==true),
  // ne indítsunk új tracket. Különben a protocol_loop gyorsan végigpörgeti
  // a random poolt, és a blokk nagy része csend lesz.
  g_waiting_audio_start    = true;
  g_waiting_audio_start_ms = millis();
  return true;
}

// Egyszerű állapotüzenet UI-ra
static void protocol_apply_state(const String& msg, int remaining_sec = 0) {
  proto_log(msg);
  ui_update_training_status(msg, remaining_sec);
}

// --- Publikus API-k ---

void protocol_begin() {
  proto_log("protocol_begin()");
  g_proto_state        = STATE_IDLE;
  g_session_active     = false;
  g_session_block_num  = 0;
  g_session_client_id  = "";
  g_session_start_ms   = 0;
  g_pause_remaining_sec = 0;
  g_pause_at_ms         = 0;
  g_block_unused_indices.clear();
  g_current_track      = "";

  g_waiting_audio_start    = false;
  g_waiting_audio_start_ms = 0;
  g_prev_audio_running     = false;
  g_pool_exhausted_logged  = false;
}

// Fő állapotgép – blokkidő visszaszámlálás + több track egymás után egy blokkban.
void protocol_loop() {
  if (!g_session_active) return;

  // Spec: ha lejátszás közben lecsatlakozik a vezetékes fejhallgató,
  // akkor PAUSE módba váltunk (zene megáll, visszaszámláló megáll).
  if (g_proto_state == STATE_PLAYING && !audio_headphone_inserted()) {
    proto_log("Fejhallgato lecsatlakozott -> PAUSE");
    protocol_handle_pause();
    return;
  }

  // PAUSE: nem számolunk tovább, nem váltunk tracket, csak a UI maradjon stabil
  if (g_proto_state == STATE_PAUSED) {
    ui_update_training_status(String(g_session_block_num) + ". trening szunet", g_pause_remaining_sec);
    return;
  }

  uint32_t now_ms      = millis();
  uint32_t elapsed_sec = (now_ms - g_session_start_ms) / 1000;
  int remaining        = SESSION_BLOCKLEN_SEC - (int)elapsed_sec;
  if (remaining < 0) remaining = 0;

  // Track váltás:
  // - Indításkor VÁRUNK, amíg az audio ténylegesen elindul (különben queue-flood).
  // - Track-véget csak akkor érzékelünk, ha az audio futott, majd leállt (falling edge).
  bool running_now = audio_is_running();

  if (elapsed_sec < (uint32_t)SESSION_BLOCKLEN_SEC) {
    if (g_waiting_audio_start) {
      if (running_now) {
        // Lejátszás elindult -> innentől a track-véget edge alapon figyeljük.
        g_waiting_audio_start = false;
      } else {
        // Ha 8 másodpercen belül sem indult el, próbáljuk újra UGYANAZT a tracket
        // (nem fogyasztunk új elemet a random poolból).
        const uint32_t START_TIMEOUT_MS = 8000;
        if (now_ms - g_waiting_audio_start_ms > START_TIMEOUT_MS) {
          proto_log(String("Audio start timeout, ujraprobaljuk: ") + g_current_track);
          audio_start_playback(g_current_track.c_str());
          g_waiting_audio_start_ms = now_ms;
        }
      }
    } else {
      // Track vége = előző körben futott, most már nem fut.
      if (g_prev_audio_running && !running_now) {
        proto_log("Aktiv blokk alatt a track befejezodott, uj zene inditasa...");
        if (!start_next_track_in_block()) {
          if (!g_pool_exhausted_logged) {
            proto_log("Nincs tobb egyedi zene a blokkhoz – a blokk veget csendben varjuk ki.");
            g_pool_exhausted_logged = true;
          }
        }
      }
    }
  }

  g_prev_audio_running = running_now;

  // UI frissítés (status + hátralévő idő)
  String status = String(g_session_block_num) + ". trening folyamatban";
  ui_update_training_status(status, remaining);

  // Blokk vége
  if (elapsed_sec >= (uint32_t)SESSION_BLOCKLEN_SEC) {
    proto_log("Blokk lejart, leallitas.");

    // Napló frissítése CSAK a blokk befejezésekor.
    if (g_session_client_id.length() > 0 && g_session_block_num > 0) {
      TrainingLog log;
      state_load_training_log(g_session_client_id, log);

      time_t now      = get_current_timestamp();
      time_t today    = strip_to_local_day(now);
      time_t last_day = strip_to_local_day(log.last_block_timestamp ? log.last_block_timestamp : now);

      // Csak előre engedjük
      if (log.last_completed_block < (int)g_session_block_num) {
        log.last_completed_block = g_session_block_num;
      }
      log.last_block_timestamp = now;
      if (today == last_day) {
        log.blocks_on_last_day++;
      } else {
        log.blocks_on_last_day = 1;
      }
      state_save_training_log(g_session_client_id, log);
    }

    audio_pause_playback();

    // Prompt a blokk végén (beépített hangszóró)
    audio_release_output();
    delay(80);
    {
      TrainingLog log{};
      if (state_load_training_log(g_session_client_id, log)) {
        if (g_session_block_num >= 20) {
          prompts_play_wav_sd(PROMPT_TRAINING_COMPLETED);
        } else if (log.blocks_on_last_day == 1) {
          prompts_play_wav_sd(PROMPT_FIRST_HEARING_DONE);
        } else if (log.blocks_on_last_day == 2) {
          prompts_play_wav_sd(PROMPT_TODAY_DONE);
        } else {
          // 3. (és további) blokk az adott napon – általános "kész" prompt.
          prompts_play_wav_sd(PROMPT_TRAINING_DONE);
        }
      }
    }
    g_session_active = false;
    g_proto_state    = STATE_IDLE;
    g_block_unused_indices.clear();
    g_current_track = "";

    g_waiting_audio_start    = false;
    g_waiting_audio_start_ms = 0;
    g_prev_audio_running     = false;
    g_pool_exhausted_logged  = false;

    protocol_apply_state(String(g_session_block_num) + ". trening befejezve", 0);
  }
}

// Play gomb (érintés) / tréning indítása
void protocol_handle_play() {
  proto_log("protocol_handle_play() hivva");

  // Csak vezetékes fejhallgatóval
  if (!audio_headphone_inserted()) {
    protocol_apply_state("Nincs csatlakoztatott fejhallgató!", 0);
    return;
  }

  // Ha pause-ban vagyunk, akkor ez RESUME
  if (g_session_active && g_proto_state == STATE_PAUSED) {
    proto_log("RESUME");
    // visszaállítjuk a session_start_ms-t, hogy a hátralévő idő folytatódjon
    uint32_t played_sec = (uint32_t)(SESSION_BLOCKLEN_SEC - g_pause_remaining_sec);
    g_session_start_ms = millis() - played_sec * 1000UL;

    // VALÓDI RESUME: a dekóder/fájlpozíció megmarad audio_pause_playback() után.
    audio_resume_playback();

    g_proto_state = STATE_PLAYING;
    protocol_apply_state(String(g_session_block_num) + ". trening folytatva", g_pause_remaining_sec);
    return;
  }

  // Aktív kliens kell
  int idx = state_get_active_client_idx();
  if (idx < 0) {
    protocol_apply_state("Nincs aktiv kliens!", 0);
    return;
  }

  AitClient client;
  if (!state_get_client(idx, client)) {
    protocol_apply_state("Aktiv kliens betoltese nem sikerult!", 0);
    return;
  }

  // Tréning log betöltése
  TrainingLog log;
  state_load_training_log(client.id, log);

  uint8_t nextBlock = log.last_completed_block + 1;
  if (nextBlock == 0) nextBlock = 1;
  if (nextBlock > 20) {
    protocol_apply_state("A terapia mar befejezodott (20/20).", 0);
    return;
  }

  // TESZT ÜZEMMÓD:
  // Nem ellenőrzünk megszakítást, napi limitet, 3 órás szünetet.
  // Csak simán elindítjuk a következő blokkot.

  // Zene lista frissítése, majd az adott blokkhoz random pool felépítése
  if (!refresh_music_list_from_sd()) {
    protocol_apply_state("Nincs lejatszhato fajl a /musics alatt.", 0);
    return;
  }

  if (!build_block_pool_from_current_files()) {
    protocol_apply_state("Nincs eleg zene a blokk indulashoz.", 0);
    return;
  }

  // Prompt a beépített hangszórón a zene előtt
  // (I2S felszabadítás → prompt → utána újraindul a fejhallgatós lejátszás)
  audio_release_output();
  delay(80);
  prompts_play_wav_sd(PROMPT_TRAINING_START);

  // Első track indítása ebben a blokkban
  if (!start_next_track_in_block()) {
    protocol_apply_state("Nem sikerult zenet inditani.", 0);
    return;
  }

  proto_log(String("Blokk ") + String(nextBlock) + " elindult.");

  // FONTOS: blokkot csak a LEJÁRT / BEFEJEZETT állapotban tekintjük teljesítettnek.
  // Így újraindítás esetén nem ugrik előre a számláló.

  // Belső állapot beállítása
  g_session_active    = true;
  g_session_block_num = nextBlock;
  g_session_client_id = client.id;
  g_session_start_ms  = millis();
  g_proto_state       = STATE_PLAYING;

  // Indításkori státusz – itt már 30 perc a visszaszámláló
  String status = String(nextBlock) + ". trening elinditva";
  protocol_apply_state(status, SESSION_BLOCKLEN_SEC);
}

// Pause/stop – teszt üzemre elég egy egyszerű leállítás

void protocol_handle_pause() {
  if (!g_session_active) return;

  if (g_proto_state == STATE_PLAYING) {
    proto_log("PAUSE: leallitas (session marad)");

    // aktuális remaining számítása
    uint32_t now_ms      = millis();
    uint32_t elapsed_sec = (now_ms - g_session_start_ms) / 1000;
    int remaining        = SESSION_BLOCKLEN_SEC - (int)elapsed_sec;
    if (remaining < 0) remaining = 0;

    g_pause_remaining_sec = remaining;
    g_pause_at_ms         = now_ms;

    // VALÓDI PAUSE: nem dobjuk el a dekódert → RESUME ugyanonnan folytat.
    audio_pause_playback();

    // Érintés-visszajelző: rövid beep a belső hangszórón.
    // (Csak akkor, ha a vezetékes fejhallgató még csatlakoztatva van → tipikusan user touch.)
    if (audio_headphone_inserted()) {
      prompts_beep();
    }

    g_proto_state = STATE_PAUSED;
    protocol_apply_state(String(g_session_block_num) + ". trening szunet", g_pause_remaining_sec);
    return;
  }

  if (g_proto_state == STATE_PAUSED) {
    // Resume ugyanazzal a gombbal
    proto_log("PAUSE gomb -> RESUME");
    // ugyanezt csináljuk, mint protocol_handle_play() resume ága
    uint32_t played_sec = (uint32_t)(SESSION_BLOCKLEN_SEC - g_pause_remaining_sec);
    g_session_start_ms = millis() - played_sec * 1000UL;

    // Érintés-visszajelző: rövid beep a belső hangszórón (még a RESUME előtt).
    if (audio_headphone_inserted()) {
      prompts_beep();
    }

    audio_resume_playback();

    g_proto_state = STATE_PLAYING;
    protocol_apply_state(String(g_session_block_num) + ". trening folytatva", g_pause_remaining_sec);
    return;
  }
}

// Egyszerű kliens-váltó: ciklikusan léptetjük az aktív klienst.
void protocol_handle_next_client() {
  size_t cnt = state_get_client_count();
  if (cnt == 0) {
    protocol_apply_state("Nincs kliens a rendszerben.", 0);
    return;
  }

  int idx = state_get_active_client_idx();
  int next = (idx + 1) % (int)cnt;
  if (state_set_active_client(next)) {
    AitClient client;
    if (state_get_client(next, client)) {
      protocol_apply_state(String("Aktiv kliens: ") + client.name, 0);
    } else {
      protocol_apply_state("Aktiv kliens valtasa sikerult, de adatok betoltese nem.", 0);
    }
  } else {
    protocol_apply_state("Aktiv kliens beallitasa sikertelen.", 0);
  }
}

// --- Hangerő delta update (UI-ból hívható, ±0.1 dB egységekben) ---
void protocol_adjust_volume_offset(int dB_delta_x10) {
  // Aktív kliens lekérése
  int idx = state_get_active_client_idx();
  if (idx < 0) return;

  AitClient client;
  if (!state_get_client(idx, client)) return;

  // Jelenlegi log beolvasása
  TrainingLog log;
  state_load_training_log(client.id, log);

  // Új offset kiszámítása, ±10 dB tartományra korlátozva
  int newval = log.volume_offset_db_x10 + dB_delta_x10;
  if (newval > 100)  newval = 100;   // +10.0 dB
  if (newval < -100) newval = -100;  // -10.0 dB

  log.volume_offset_db_x10 = newval;
  state_save_training_log(client.id, log);

  // Szép szöveg az UI-nak / lognak
  float delta_db = newval / 10.0f;
  String msg = String("Hangero eltolas: ") + String(delta_db, 1) + " dB";

  // Tréning közben NE ugorjon vissza 30:00-ra a számláló:
  int remaining = 0;
  if (g_session_active) {
    uint32_t now_ms      = millis();
    uint32_t elapsed_sec = (now_ms - g_session_start_ms) / 1000;
    remaining            = SESSION_BLOCKLEN_SEC - (int)elapsed_sec;
    if (remaining < 0) remaining = 0;
  }

  protocol_apply_state(msg, remaining);

  // Jelenlegi teszt üzemmódban az aktuális lejátszás hangerőjét
  // NEM állítjuk át, csak a logban és a kijelzőn módosul az érték.
}

void protocol_update_state() {
  // Jelenleg nincs bonyolult állapot-szinkron – teszt üzem miatt.
  proto_log("protocol_update_state() hivva");
}
