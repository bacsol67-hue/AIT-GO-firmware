#include "protocol.h"
#include "wifi_manager.h"
#include "ui.h"
#include "state.h"
#include "audio.h"
#include "time_mgr.h"
#include "prompt_player.h"

#include <Arduino.h>
#include <SD.h>
#include <vector>
#include <time.h>
#include <math.h>
// ---- master volume (dB offset) deferred persistence ----
static bool   g_pending_vol_dirty = false;
static String g_pending_vol_client_id;
static int16_t g_pending_vol_off_x10 = 0;
static uint32_t g_pending_vol_last_change_ms = 0;


static int seconds_until_tomorrow_local(time_t now);

// Egyszerűsített, "teszt üzemmódú" protokoll.
// Cél: terápia aktiválásakor elinduljon a soron következő zenei blokk,
// szűrők nélkül, a web UI által beállított hangerővel.

// --- Belső állapotok ---

static uint8_t   g_proto_state        = STATE_IDLE;
static bool      g_session_active     = false;
static uint8_t   g_session_block_num  = 0;   // 1..20
static String    g_session_client_id  = "";
static uint32_t  g_session_start_ms   = 0;

// --- Last computed volume (for UI) ---
static bool    g_last_vol_valid = false;
static uint8_t g_last_vol_pct_l = 0;
static uint8_t g_last_vol_pct_r = 0;

// --- Last computed target dB (for UI 1..40 scale) ---
static bool   g_last_vol_db_valid = false;
static float  g_last_vol_db_l = NAN;
static float  g_last_vol_db_r = NAN;


static uint32_t  g_pause_started_ms  = 0;
static bool      g_user_paused        = false;  // szándékos user pause -> auto-resume tiltva
static uint32_t  g_pause_accum_ms    = 0; // összesített pause idő (ms)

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

// UI helper: paused state query
bool protocol_is_session_paused() {
  return (g_proto_state == STATE_PAUSED);
}

bool protocol_is_session_active() {
  return g_session_active;
}

static const int SESSION_BLOCKLEN_SEC = 30 * 60; // 30 perc
static const int MIN_BREAK_SEC        = 3 * 60 * 60; // 3 óra
static const int DAILY_MAX_BLOCKS     = 2;          // napi max 2 tréning

static bool is_time_ready(time_t t) {
  // Ha nincs RTC/NTP idő, a rendszeridő 0 körül van. (Védjük a szabályokat.)
  return (t > 100000); // ~1970-01-02
}

// Pause idő kezelése: a blokk ideje pause alatt nem fogy.
static uint32_t protocol_get_paused_ms(uint32_t now_ms) {
  uint32_t paused = g_pause_accum_ms;
  if (g_proto_state == STATE_PAUSED && g_pause_started_ms != 0 && now_ms >= g_pause_started_ms) {
    paused += (now_ms - g_pause_started_ms);
  }
  uint32_t base = (now_ms >= g_session_start_ms) ? (now_ms - g_session_start_ms) : 0;
  if (paused > base) paused = base;
  return paused;
}

static uint32_t protocol_get_elapsed_sec(uint32_t now_ms) {
  uint32_t base = (now_ms >= g_session_start_ms) ? (now_ms - g_session_start_ms) : 0;
  uint32_t paused = protocol_get_paused_ms(now_ms);
  if (paused > base) paused = base;
  return (base - paused) / 1000;
}

static int protocol_calc_remaining_sec(uint32_t now_ms) {
  uint32_t elapsed_sec = protocol_get_elapsed_sec(now_ms);
  int remaining = SESSION_BLOCKLEN_SEC - (int)elapsed_sec;
  if (remaining < 0) remaining = 0;
  return remaining;
}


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

// --- A) szabályok (napi limit + 3 óra szünet) ---
ProtoStartGate protocol_check_start_gate(int* out_wait_sec, int* out_next_block) {
  if (out_wait_sec)  *out_wait_sec  = 0;
  if (out_next_block) *out_next_block = 0;

  // Aktív kliens kell
  int idx = state_get_active_client_idx();
  if (idx < 0) return PROTO_GATE_NO_CLIENT;

  AitClient client;
  if (!state_get_client(idx, client)) return PROTO_GATE_NO_CLIENT;

  TrainingLog log;
  state_load_training_log(client.id, log);

  int nextBlock = log.last_completed_block + 1;
  if (nextBlock < 1) nextBlock = 1;
  if (nextBlock > 20) return PROTO_GATE_DONE;
  if (out_next_block) *out_next_block = nextBlock;

  // Idő kell az érvényesítéshez
  time_t now = get_current_timestamp();
  if (!is_time_ready(now)) return PROTO_GATE_TIME_NOT_READY;

  // Napi limit
  time_t today = strip_to_local_day(now);
  int blocks_today = 0;
  if (log.last_block_timestamp != 0) {
    time_t last_day = strip_to_local_day(log.last_block_timestamp);
    if (last_day == today) blocks_today = log.blocks_on_last_day;
  }
  if (blocks_today >= DAILY_MAX_BLOCKS) {
    // Napi limit elérve: legkorábban holnap 00:00-tól, DE a 3 órás minimum szünet továbbra is érvényes.
    time_t next_day = today + 24 * 3600;
    time_t next_allowed = next_day;
    if (log.last_block_timestamp != 0) {
      time_t break_done = log.last_block_timestamp + MIN_BREAK_SEC;
      if (break_done > next_allowed) next_allowed = break_done;
    }

    long w = (long)difftime(next_allowed, now);
    if (w < 1) w = 1;
    if (out_wait_sec) *out_wait_sec = (int)w;
    return PROTO_GATE_DAILY_LIMIT;
  }

  // 3 órás szünet (utolsó BEFEJEZETT blokk végétől)
  if (log.last_block_timestamp != 0) {
    long diff = (long)difftime(now, log.last_block_timestamp);
    if (diff < MIN_BREAK_SEC) {
      int wait = (int)(MIN_BREAK_SEC - diff);
      if (wait < 1) wait = 1;
      if (out_wait_sec) *out_wait_sec = wait;
      return PROTO_GATE_WAIT_3H;
    }
  }

  // Fejhallgató kell (vezetékes jack) – csak akkor döntő, ha egyébként indítható lenne.
  // Így várakozás (3 óra / holnap) közben a nagy visszaszámláló nem ugrik vissza 30:00-ra.
  if (!audio_headphone_cached()) return PROTO_GATE_NO_HEADPHONE;  // cache: no Wire1 from loop()

  return PROTO_GATE_OK;
}

// SD:/musics beolvasása .wav / .mp3 fájlokra
static bool refresh_music_list_from_sd() {
  g_music_files.clear();

  // Biztosítsuk, hogy az SD fel legyen csatolva (különben "File system is not mounted").
  if (!audio_sd_begin()) {
    proto_log("SD kartya nincs felcsatolva!");
    return false;
  }

  File dir = SD.open("/musics");
  if (!dir || !dir.isDirectory()) {
    // FAT-on előfordulhat, hogy a mappa neve nagybetűs (MUSICS)
    dir = SD.open("/MUSICS");
  }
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


static void apply_session_audio_from_plan(const AitClient& client, const TrainingLog& log, uint8_t blockNo) {
  if (blockNo < 1 || blockNo > 20) return;
  uint8_t idx = (uint8_t)(blockNo - 1);

  const Session& s = client.sessions[idx];

  // Notch szűrők (DSP később; jelenleg az audio modul csak tárolja az állapotot)
  bool filters[7];
  for (int i = 0; i < 7; ++i) filters[i] = s.f[i];
  audio_set_notch_filters(filters);

  // dB célérték + globális offset (log.volume_offset_db_x10)
  float off = (float)log.volume_offset_db_x10 / 10.0f;
  float dbL = s.vl + off;
  float dbR = s.vr + off;

  // cache for UI (1..40 dB-skála)
  g_last_vol_db_valid = true;
  g_last_vol_db_l = dbL;
  g_last_vol_db_r = dbR;

  // dB -> % (kalibrációs görbe alapján; ha nincs: 40..85 dB → 0..100%)
  float pLf = state_db_to_percent(dbL);
  float pRf = state_db_to_percent(dbR);

  if (!isfinite(pLf)) pLf = 0;
  if (!isfinite(pRf)) pRf = 0;

  int pL = (int)lroundf(pLf);
  int pR = (int)lroundf(pRf);
  if (pL < 0) pL = 0; if (pL > 100) pL = 100;
  if (pR < 0) pR = 0; if (pR > 100) pR = 100;

  audio_set_volume_lr_percent((uint8_t)pL, (uint8_t)pR);

  // cache for UI
  g_last_vol_valid = true;
  g_last_vol_pct_l = (uint8_t)pL;
  g_last_vol_pct_r = (uint8_t)pR;
  Serial.printf("[PROTO] block=%u plan dB L=%.1f R=%.1f (off=%.1f) -> %% L=%d R=%d\n",
                (unsigned)blockNo, s.vl, s.vr, off, pL, pR);
}

// --- Publikus API-k ---

void protocol_begin() {
  proto_log("protocol_begin()");
  g_proto_state        = STATE_IDLE;
  g_session_active     = false;
  g_session_block_num  = 0;
  g_session_client_id  = "";
  g_session_start_ms   = 0;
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

  uint32_t now_ms      = millis();

  // Biztonsági szabály: ha lejátszás közben kihúzzák a fejhallgatót,
  // PAUSE módba váltunk – de csak ha a cached érték FOLYAMATOSAN false marad
  // legalább 1500ms-ig. Az I2C vonalzaj miatt rövid false "villantások" jönnek
  // (0x81, 0xBF stb. -> cached=false), ezeket időalapú debounce szűri ki.
  if (g_proto_state == STATE_PLAYING) {
    static uint32_t s_hp_false_since_ms = 0;
    if (!audio_headphone_cached()) {
      if (s_hp_false_since_ms == 0) s_hp_false_since_ms = now_ms;  // első false
      if (now_ms - s_hp_false_since_ms >= 1500) {  // 1.5s folyamatos false -> valódi kihúzás
        s_hp_false_since_ms = 0;
        audio_pause_playback();
        g_user_paused      = false;  // fejhallgató kihúzás -> auto-pause, auto-resume engedélyezett
        g_pause_started_ms = now_ms;
        g_proto_state      = STATE_PAUSED;
      }
    } else {
      s_hp_false_since_ms = 0;  // true olvasat -> nem volt/nincs kihúzás
    }
  }

  // Auto-resume: ha fejhallgató visszacsatlakozott miközben PAUSED állapotban voltunk
  // az átmeneti I2C hiba miatt (hp_false_count debounce által nem lett volna szabad megállni,
  // de ha mégis: ha a felhasználó nem szándékosan pausolt, automatikusan folytatjuk).
  if (g_proto_state == STATE_PAUSED && g_session_active && !g_user_paused) {
    // g_user_paused=true esetén a felhasználó szándékosan pausolt -> auto-resume tiltva.
    // Csak fejhallgató kihúzás miatti (automatikus) pause esetén fut le ez a blokk.
    static bool s_auto_resume_armed = false;
    if (audio_headphone_cached()) {
      if (!s_auto_resume_armed) {
        s_auto_resume_armed = true;
      }
      // Ha a PAUSE nem felhasználói akció volt (g_pause_started_ms nagyon friss),
      // és a fejhallgató most true -> auto-resume.
      if (s_auto_resume_armed && (now_ms - g_pause_started_ms) < 8000UL
          && !audio_is_playing()) {
        s_auto_resume_armed = false;
        audio_resume_playback();
        if (g_pause_started_ms != 0) {
          g_pause_accum_ms += (now_ms - g_pause_started_ms);
          g_pause_started_ms = 0;
        }
        g_proto_state = STATE_PLAYING;
        Serial.println("[PROTO] Auto-resume: fejhallgató visszacsatlakozott (I2C glitch recovery)");
      }
    } else {
      s_auto_resume_armed = false;
    }
  }

  uint32_t elapsed_sec = protocol_get_elapsed_sec(now_ms);
  int remaining        = SESSION_BLOCKLEN_SEC - (int)elapsed_sec;
  if (remaining < 0) remaining = 0;
// Track váltás:
  // - Indításkor várunk, amíg az audio ténylegesen elindul (különben queue-flood).
  // - Track-véget kizárólag az audio modul "természetes vége" eseményéből vesszük
  //   (STOP/PAUSE/RESUME nem számít, így PAUSE után nem ugrik a következő számra).
  const bool running_now = audio_is_running();

  if (elapsed_sec < (uint32_t)SESSION_BLOCKLEN_SEC) {
    if (g_waiting_audio_start) {
      if (running_now) {
        // Lejátszás elindult -> innentől track-end eseményt figyelünk.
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
    } else if (g_proto_state == STATE_PLAYING) {
      // Track vége esemény (csak természetes vég)
      if (audio_take_track_ended_event()) {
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
  String status;
  if (g_proto_state == STATE_PAUSED) status = String(g_session_block_num) + ". trening szunet";
  else status = String(g_session_block_num) + ". trening folyamatban";
  ui_update_training_status(status, remaining);

  // Blokk vége
  if (elapsed_sec >= (uint32_t)SESSION_BLOCKLEN_SEC) {
    proto_log("Blokk lejart, leallitas.");
    audio_stop_playback();

    // --- A) Log frissítése CSAK a blokk befejezésekor ---
    {
      if (g_session_client_id.length() > 0 && g_session_block_num > 0) {
        TrainingLog log;
        state_load_training_log(g_session_client_id, log);

        time_t end_ts = get_current_timestamp();
        if (!is_time_ready(end_ts)) {
          // Ha épp nincs idő, inkább ne rontsuk el a logot – marad a régi.
          proto_log("WARNING: ido nem elerheto, log nem frissul a blokk vegen.");
        } else {
          time_t end_day = strip_to_local_day(end_ts);
          time_t last_day = (log.last_block_timestamp != 0) ? strip_to_local_day(log.last_block_timestamp) : 0;

          log.last_completed_block = g_session_block_num;
          log.last_block_timestamp = end_ts;
          if (last_day != 0 && last_day == end_day) {
            log.blocks_on_last_day = log.blocks_on_last_day + 1;
          } else {
            log.blocks_on_last_day = 1;
          }
          log.schema_version = 2;
          state_save_training_log(g_session_client_id, log);
        }
      }
    }

    // 3) Záró prompt a hangszórón (...)
    {
      const int b = g_session_block_num;
      const char* wav = nullptr;
      if (b >= 20) wav = "/prompts/training_completed_hu.wav";
      else if (b % 2 == 1) wav = "/prompts/first_hearing_done_hu.wav";
      else wav = "/prompts/today_done_hu.wav";

      // I2S0 driver felszabadítása: M5.Speaker ugyanazt az I2S0-t használja mint az audioTask.
      // Ha g_i2s még létezik (audioTask nem törölte), M5.Speaker.begin() "platform failed" hibát ad.
      audio_release_output();
      delay(150);  // audioTask CMD_RELEASE feldolgozásához idő (queue + task yield)

      proto_log(String("Zaro prompt (SPEAKER): ") + wav);
      (void)prompt_play_wav_from_sd(wav);
    }

    // Module-Audio kikapcsolás: záró prompt után ES8388 + BUS 5V le (energiatakarékos)
    audio_module_power_down();

    Serial.println("[PROTO] WiFi ON - tréning befejezve");
    wifi_set_training_mode(false);

    g_session_active = false;
    g_proto_state    = STATE_IDLE;
    g_pause_started_ms = 0;
    g_pause_accum_ms   = 0;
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

  // A) Szabályok: napi max 2 blokk, blokkok között min. 3 óra.
  int waitSec = 0;
  int nextBlockChecked = 0;
  ProtoStartGate gate = protocol_check_start_gate(&waitSec, &nextBlockChecked);
  if (gate != PROTO_GATE_OK) {
    if (gate == PROTO_GATE_NO_CLIENT) {
      protocol_apply_state("Nincs aktiv kliens!", 0);
    } else if (gate == PROTO_GATE_DONE) {
      protocol_apply_state("A terapia mar befejezodott (20/20).", 0);
    } else if (gate == PROTO_GATE_NO_HEADPHONE) {
      protocol_apply_state("Nincs vezetékes fejhallgato!", 0);
    } else if (gate == PROTO_GATE_DAILY_LIMIT) {
      protocol_apply_state("Mai napi limit elerve (2 trening).", 0);
    } else if (gate == PROTO_GATE_WAIT_3H) {
      int mm = (waitSec + 59) / 60;
      int hh = mm / 60;
      int rm = mm % 60;
      String msg = String("Varj ") + String(hh) + ":" + (rm < 10 ? "0" : "") + String(rm) + " a kovetkezo treningig.";
      protocol_apply_state(msg, 0);
    } else if (gate == PROTO_GATE_TIME_NOT_READY) {
      protocol_apply_state("Ido szinkronizalas alatt...", 0);
    }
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

  uint8_t nextBlock = (uint8_t)nextBlockChecked;
  if (nextBlock == 0) nextBlock = 1;
  if (nextBlock > 20) {
    protocol_apply_state("A terapia mar befejezodott (20/20).", 0);
    return;
  }

  // Zene lista frissítése, majd az adott blokkhoz random pool felépítése
  if (!refresh_music_list_from_sd()) {
    protocol_apply_state("Nincs lejatszhato fajl a /musics alatt.", 0);
    return;
  }

  if (!build_block_pool_from_current_files()) {
    protocol_apply_state("Nincs eleg zene a blokk indulashoz.", 0);
    return;
  }

  // === KALIBRÁCIÓ KÖTELEZŐ ===
  // Tréning nem indítható érvényes kalibrációs görbe nélkül,
  // mert a dB->% konverzió nélkül a fejhallgató hangereje ismeretlen.
  if (!state_calibration_ready()) {
    Serial.println("[PROTO] ABORT: nincs kalibrációs görbe -> tréning nem indítható!");
    protocol_apply_state("Kalibralj elobb! (Fejhallgato lap)", 0);
    return;
  }

  // 1) Nyitó prompt a beépített hangszórón.
  // A prompt lejátszó a speaker erősítőt bekapcsolja, majd a lejátszás végén lekapcsolja,
  // így a zene közben a hangszóró néma marad (ne sisteregjen).
  // Module-Audio bekapcsolás: nyitó prompt előtt ES8388 + BUS 5V aktív
  // Ez egyben frissíti a fejhallgató cache-t (audio_headphone_inserted() hívás).
  audio_module_power_up();

  // Fejhallgató friss ellenőrzés power_up után (cache most frissült)
  if (!audio_headphone_cached()) {
    Serial.println("[PROTO] Nincs fejhallgató power_up után -> abort");
    audio_module_power_down();
    protocol_apply_state("Nincs vezetekes fejhallgato!", 0);
    return;
  }

  {
    // ES8388 DAC némítása: M5.Speaker.begin() I2S újrakonfiguráció közben
    // garbage minták kerülnének a fejhallgatóba (sistergés). A zene indításakor
    // a route automatikusan visszaáll (HEADPHONE/SPEAKER a HP állapottól függően).
    audio_set_dac_output(AUDIO_DAC_OUT_NONE);

    const char* p = "/prompts/training_start_hu.wav";
    Serial.printf("[PROMPT] Lejátszás (SPEAKER): %s\n", p);
    if (!prompt_play_wav_from_sd(p)) {
      Serial.println("[PROMPT] WARNING: training_start_hu.wav nem játszható le (SD/format/amp). Folytatom zenevel.");
    }
  }

  // 2) A zene kizárólag a fejhallgatón szóljon.
  //    (Ezzel együtt az I2S pinout is visszaáll a modulra.)
  audio_set_dac_output(AUDIO_DAC_OUT_HEADPHONE);

  // 2/a) Hangerő + szűrők a tréningterv alapján (csatornánként)
  apply_session_audio_from_plan(client, log, nextBlock);


  // Első track indítása ebben a blokkban
  if (!start_next_track_in_block()) {
    protocol_apply_state("Nem sikerult zenet inditani.", 0);
    return;
  }

  proto_log(String("Blokk ") + String(nextBlock) + " elindult.");
  // Napló frissítése CSAK a blokk végén történik (protocol_loop).

  // Belső állapot beállítása
  g_session_active    = true;
  g_session_block_num = nextBlock;
  g_session_client_id = client.id;
  g_session_start_ms  = millis();
  g_proto_state       = STATE_PLAYING;

  // WiFi.mode(WIFI_OFF) eltávolítva: a WiFi driver teardown összetöri a wifi_manager scan loopját.
  // A wifi_manager-t kell szüneteltetni tréning alatt (lásd wifi_manager.cpp g_wifi_paused flag).
  Serial.println("[PROTO] WiFi OFF - tréning módban");
  wifi_set_training_mode(true);

  
  g_pause_started_ms = 0;
  g_pause_accum_ms   = 0;
// Indításkori státusz – itt már 30 perc a visszaszámláló
  String status = String(nextBlock) + ". trening elinditva";
  protocol_apply_state(status, SESSION_BLOCKLEN_SEC);
}

// Pause/Resume – tréning közben csak a zene álljon meg, és onnan folytassuk.
// (A számláló pause alatt nem fogy.)
void protocol_handle_pause() {
  if (!g_session_active) return;

  uint32_t now_ms = millis();
  int remaining   = protocol_calc_remaining_sec(now_ms);

  if (g_proto_state == STATE_PLAYING) {
    proto_log("PAUSE: zene szunet");
    audio_pause_playback();
    // Sorrend: előbb ténylegesen PAUSE állapotba kerülünk (F), utána jöhet a (H) beep.
    const uint32_t WAIT_AUDIO_PAUSE_MS = 250;
    uint32_t t0 = millis();
    while (!audio_is_paused() && (millis() - t0) < WAIT_AUDIO_PAUSE_MS) {
      delay(5);
    }
    g_user_paused      = true;   // szándékos pause -> auto-resume tiltva
    g_proto_state      = STATE_PAUSED;
    g_pause_started_ms = now_ms;
    protocol_apply_state(String(g_session_block_num) + ". trening szunet", remaining);
    return;
  }

  if (g_proto_state == STATE_PAUSED) {
    proto_log("RESUME: zene folytatas");
    audio_resume_playback();
    g_user_paused = false;  // felhasználó manuálisan folytatja
    g_proto_state = STATE_PLAYING;
    // Pause idő összesítése: a blokk ideje pause alatt nem fogy.
    if (g_pause_started_ms != 0 && now_ms >= g_pause_started_ms) {
      g_pause_accum_ms += (now_ms - g_pause_started_ms);
    }
    g_pause_started_ms = 0;
    // UI-t rögtön frissítjük (a protocol_loop majd felülírja a következő tickben)
    protocol_apply_state(String(g_session_block_num) + ". trening folytatva", remaining);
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
    remaining = protocol_calc_remaining_sec(millis());
  }
  protocol_apply_state(msg, remaining);

  // Ha fut tréning blokk, a hangerőt AZONNAL állítsuk át.
  // (A block-hoz tartozó tervet újraszámoljuk az új off= értékkel,
  // és az audio modul gain-je frissül.)
  if (g_session_active && g_session_block_num >= 1 && g_session_block_num <= 20) {
    apply_session_audio_from_plan(client, log, (uint8_t)g_session_block_num);
  }
}

void protocol_update_state() {
  // Jelenleg nincs bonyolult állapot-szinkron – teszt üzem miatt.
  proto_log("protocol_update_state() hivva");
}

// --- Volume UI helpers ---

bool protocol_get_current_volume_percent_lr(uint8_t* outL, uint8_t* outR) {
  if (!g_last_vol_valid) return false;
  if (outL) *outL = g_last_vol_pct_l;
  if (outR) *outR = g_last_vol_pct_r;
  return true;
}

static uint8_t db_to_40(float db) {
  // 1..40 skála: 1 => 46 dB, 40 => 85 dB (step = round(db) - 45)
  if (!isfinite(db)) return 0;
  int step = (int)lroundf(db) - 45;
  if (step < 1) step = 1;
  if (step > 40) step = 40;
  return (uint8_t)step;
}

uint8_t protocol_get_current_volume_40() {
  if (!g_last_vol_db_valid) return 0;
  float m = (g_last_vol_db_l > g_last_vol_db_r) ? g_last_vol_db_l : g_last_vol_db_r;
  return db_to_40(m);
}

// --- Master volume UI (1..40) ---
void protocol_set_master_volume_40(uint8_t v40) {
  if (v40 < 1) v40 = 1;
  if (v40 > 40) v40 = 40;

  if (!g_session_active || g_session_block_num < 1 || g_session_block_num > 20) {
    // UI szerint tréning közben használjuk; ha nincs aktív blokk, nem állítunk.
    return;
  }

  int idx = state_get_active_client_idx();
  if (idx < 0) return;

  AitClient client;
  if (!state_get_client((size_t)idx, client)) return;

  TrainingLog log;
  state_load_training_log(client.id, log);

  const Session& s = client.sessions[(uint8_t)(g_session_block_num - 1)];
  float baseMaster = (s.vl > s.vr) ? s.vl : s.vr;
  float targetMaster = 45.0f + (float)v40; // 46..85
  float off = targetMaster - baseMaster;

  int new_off_x10 = (int)lroundf(off * 10.0f);
  log.volume_offset_db_x10 = (int16_t)new_off_x10;
    // DEFERRED: save only when the UI volume overlay disappears
    g_pending_vol_dirty = true;
    g_pending_vol_client_id = client.id;
    g_pending_vol_off_x10 = (int16_t)new_off_x10;
    g_pending_vol_last_change_ms = millis();


  // Azonnali érvényesítés
  apply_session_audio_from_plan(client, log, (uint8_t)g_session_block_num);

  Serial.printf("[PROTO] master volume set: v40=%u => target %.1f dB, base %.1f dB, off %.1f dB (x10=%d)\n",
                (unsigned)v40, targetMaster, baseMaster, off, new_off_x10);
}

void protocol_adjust_master_volume_40(int delta) {
  if (delta == 0) return;

  uint8_t curr = protocol_get_current_volume_40();
  if (curr == 0) curr = 20; // fallback
  int next = (int)curr + delta;
  if (next < 1) next = 1;
  if (next > 40) next = 40;
  protocol_set_master_volume_40((uint8_t)next);
}
static int seconds_until_tomorrow_local(time_t now) {
  struct tm lt;
  localtime_r(&now, &lt);
  lt.tm_hour = 0;
  lt.tm_min  = 0;
  lt.tm_sec  = 0;
  lt.tm_mday += 1; // holnap 00:00 (helyi idő)
  time_t tmr = mktime(&lt);
  if (tmr <= now) return 0;
  return (int)difftime(tmr, now);
}




void protocol_commit_pending_volume(bool force) {
  if (!g_pending_vol_dirty) return;

  // Debounce flash writes: csak akkor mentsük, ha a felhasználó már nem tekeri
  // aktívan a hangerőt. (Flash írás + WiFi + SD + audio együtt könnyen instabil.)
  const uint32_t now = millis();
  if (!force && (uint32_t)(now - g_pending_vol_last_change_ms) < 3000) {
    return;
  }

  // load current log (or defaults) and persist the last requested offset once
  TrainingLog log;
  // state_load_training_log() expects a reference (not a pointer).
  state_load_training_log(g_pending_vol_client_id, log);
  log.volume_offset_db_x10 = g_pending_vol_off_x10;

  state_save_training_log(g_pending_vol_client_id, log);
  Serial.printf("[PROTO] volume offset committed: client=%s off_x10=%d\n",
                g_pending_vol_client_id.c_str(), (int)g_pending_vol_off_x10);

  g_pending_vol_dirty = false;
}
