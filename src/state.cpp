// state.cpp - JAVÍTOTT, Arduino String és egységes diagnostics/session tagokkal

#include "state.h"
#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <vector>
#include <algorithm>


// --- Kalibráció (dB <-> % görbe) ---------------------------------------------
// Formátum: /calibration.json = [ { "db": 55, "percent": 35 }, ... ]
struct CalibPoint {
  float db = 0.0f;
  float percent = 0.0f;
};

static CalibPoint g_calib_pts[32];
static int        g_calib_n = 0;
// true csak akkor, ha SIKERESEN be lett töltve a görbe.
static bool       g_calib_loaded = false;

static void calib_clear() {
  g_calib_n = 0;
  g_calib_loaded = false;
}

static bool calib_load_from_fs() {
  // Csak akkor jelöljük betöltöttnek, ha tényleg sikerült.
  g_calib_n = 0;
  g_calib_loaded = false;

  // LittleFS-t a firmware már mountolja state_begin() során.
  // Itt csak olvasunk és létezésre ellenőrzünk, hogy ne dobáljon VFS hibát hiányzó fájlnál.
  if (!LittleFS.exists("/calibration.json")) return false;
  File f = LittleFS.open("/calibration.json", "r");
  if (!f) return false;

  String body = f.readString();
  f.close();
  if (!body.length()) return false;

  DynamicJsonDocument doc(2048);
  auto err = deserializeJson(doc, body);
  if (err) return false;
  if (!doc.is<JsonArray>()) return false;

  JsonArray arr = doc.as<JsonArray>();
  for (JsonVariant v : arr) {
    if (!v.is<JsonObject>()) continue;
    float db = v["db"] | NAN;
    float pc = v["percent"] | NAN;
    if (!isfinite(db) || !isfinite(pc)) continue;
    if (g_calib_n >= (int)(sizeof(g_calib_pts) / sizeof(g_calib_pts[0]))) break;
    if (pc < 0) pc = 0;
    if (pc > 100) pc = 100;
    g_calib_pts[g_calib_n].db = db;
    g_calib_pts[g_calib_n].percent = pc;
    g_calib_n++;
  }

  if (g_calib_n <= 0) return false;

  std::sort(g_calib_pts, g_calib_pts + g_calib_n,
            [](const CalibPoint& a, const CalibPoint& b){ return a.db < b.db; });

  g_calib_loaded = true;
  return true;
}

// dB -> százalék (0..100) lineáris interpolációval; ha nincs kalibráció: fallback 40..85 dB -> 0..100%
bool state_calibration_ready() {
  if (!g_calib_loaded) {
    (void)calib_load_from_fs();
  }
  return g_calib_loaded && g_calib_n > 0;
}

float state_db_to_percent(float targetDb) {
  if (!isfinite(targetDb)) return NAN;

  // === 85 dB KEMÉNY BIZTONSÁGI KORLÁT ===
  // A fejhallgatóban soha nem szabad 85 dB felett lejátszani.
  // Ez firmware szinten van érvényesítve, nem csak UI ellenőrzés.
  const float DB_SAFETY_MAX = 85.0f;
  if (targetDb > DB_SAFETY_MAX) {
    Serial.printf("[SAFETY] dB korlat: %.1f dB > 85 dB -> levagva 85 dB-re!\n", targetDb);
    targetDb = DB_SAFETY_MAX;
  }

  // Lusta betöltés: első híváskor próbáljuk meg a fájlból betölteni.
  if (!g_calib_loaded) {
    (void)calib_load_from_fs();
  }

  if (g_calib_n <= 0) {
    const float MIN_DB = 40.0f;
    const float MAX_DB = 85.0f;
    if (targetDb <= MIN_DB) return 0.0f;
    if (targetDb >= MAX_DB) return 100.0f;
    return (targetDb - MIN_DB) * 100.0f / (MAX_DB - MIN_DB);
  }

  if (targetDb <= g_calib_pts[0].db) return g_calib_pts[0].percent;
  if (targetDb >= g_calib_pts[g_calib_n - 1].db) return g_calib_pts[g_calib_n - 1].percent;

  for (int i = 0; i < g_calib_n - 1; ++i) {
    const CalibPoint& p1 = g_calib_pts[i];
    const CalibPoint& p2 = g_calib_pts[i + 1];
    if (targetDb >= p1.db && targetDb <= p2.db) {
      float ratio = (targetDb - p1.db) / (p2.db - p1.db);
      return p1.percent + ratio * (p2.percent - p1.percent);
    }
  }

  return g_calib_pts[g_calib_n - 1].percent;
}

void state_calibration_invalidate() {
  // Következő state_db_to_percent() hívás újratölti a fájlt.
  calib_clear();
}


// --- LittleFS fájlnevek ----------------------------------------------------
static const char* CONFIG_FILE      = "/config.json";
static const char* CLIENTS_FILE     = "/clients.json";
static const char* ACTIVE_IDX_FILE  = "/active.txt";
static const char* LOG_DIR          = "/logs";

// --- Globális RAM állapot ---------------------------------------------------
static DeviceConfig            g_cfg;
static std::vector<AitClient>  g_clients;
static int                     g_active_client_idx = -1;

// --- config.json betöltése --------------------------------------------------
static bool load_config() {
    g_cfg = DeviceConfig(); // alap üres

    if (!LittleFS.exists(CONFIG_FILE)) {
        Serial.println("[STATE] Nincs config.json, üres alapértékek.");
        return false;
    }

    File f = LittleFS.open(CONFIG_FILE, "r");
    if (!f) {
        Serial.println("[STATE] config.json megnyitási hiba!");
        return false;
    }

    DynamicJsonDocument doc(2048);
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) {
        Serial.printf("[STATE] config.json JSON hiba: %s\n", err.c_str());
        return false;
    }

    g_cfg.trainer_ssid   = doc["trainer_ssid"]   | "";
    g_cfg.trainer_pass   = doc["trainer_pass"]   | "";
    g_cfg.client_ssid    = doc["client_ssid"]    | "";
    g_cfg.client_pass    = doc["client_pass"]    | "";

    g_cfg.bt_name        = doc["bt_name"]        | "";
    g_cfg.bt_local_name  = doc["bt_local_name"]  | "";
    g_cfg.bt_addr        = doc["bt_addr"]        | "";

    g_cfg.mqtt_host      = doc["mqtt_host"]      | "";
    g_cfg.mqtt_port      = doc["mqtt_port"]      | 1883;
    g_cfg.mqtt_user      = doc["mqtt_user"]      | "";
    g_cfg.mqtt_pass      = doc["mqtt_pass"]      | "";
    g_cfg.mqtt_base      = doc["mqtt_base"]      | "";

    g_cfg.mqtt_tls       = doc["mqtt_tls"]       | 0;
    g_cfg.mqtt_ca_path   = doc["mqtt_ca_path"]   | "";

    g_cfg.mode           = doc["mode"]           | "trainer";

    Serial.println("[STATE] config.json betöltve.");
    return true;
}

// --- clients.json betöltése --------------------------------------------------
static bool load_clients() {
    g_clients.clear();

    if (!LittleFS.exists(CLIENTS_FILE)) {
        Serial.println("[STATE] Nincs clients.json, üres klienslista.");
        return false;
    }

    File f = LittleFS.open(CLIENTS_FILE, "r");
    if (!f) {
        Serial.println("[STATE] clients.json megnyitási hiba!");
        return false;
    }

    DynamicJsonDocument doc(32768);
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) {
        Serial.printf("[STATE] clients.json JSON hiba: %s\n", err.c_str());
        return false;
    }

    if (!doc.is<JsonArray>()) {
        Serial.println("[STATE] clients.json nem tömb?");
        return false;
    }

    for (JsonObject obj : doc.as<JsonArray>()) {
        AitClient c;

        // --- ID: lehet szám vagy string → mindig Stringgé alakítjuk ---
        if (obj.containsKey("id")) {
            JsonVariant vId = obj["id"];
            if (vId.is<int>() || vId.is<long>() ||
                vId.is<unsigned int>() || vId.is<unsigned long>()) {
                long n = vId.as<long>();
                c.id = String(n);              // pl. 1 → "1"
            } else if (vId.is<const char*>()) {
                const char* s = vId.as<const char*>();
                c.id = s ? String(s) : String("");
            } else {
                c.id = vId.as<String>();       // fallback
            }
        } else {
            c.id = "";
        }

        c.name          = obj["name"]           | "";
        c.dob           = obj["dob"]            | "";
        c.active        = obj["active"]         | false;

        // diagnostics
        c.diagnostics.asd = false;
        c.diagnostics.stuttering = false;
        c.diagnostics.has_audiogram = false;
        if (obj.containsKey("diagnostics") && obj["diagnostics"].is<JsonObject>()) {
            JsonObject d = obj["diagnostics"];
            c.diagnostics.asd = d["asd"] | false;
            c.diagnostics.stuttering = d["stuttering"] | false;
            c.diagnostics.has_audiogram = d["hasAudiogram"] | false;
        }

        // audiogram
        for (int i = 0; i < 11; ++i) { c.audiogram_l[i] = 0; c.audiogram_r[i] = 0; }
        if (obj.containsKey("audiogram") && obj["audiogram"].is<JsonObject>()) {
            JsonObject ag = obj["audiogram"];
            JsonArray L = ag["l"];
            JsonArray R = ag["r"];
            for (int i = 0; i < 11; ++i) {
                int lv = L[i] | 0;
                int rv = R[i] | 0;
                if (lv < -128) lv = -128; if (lv > 127) lv = 127;
                if (rv < -128) rv = -128; if (rv > 127) rv = 127;
                c.audiogram_l[i] = (int8_t)lv;
                c.audiogram_r[i] = (int8_t)rv;
            }
            if (!c.diagnostics.has_audiogram) c.diagnostics.has_audiogram = true;
            c.has_audiogram = c.diagnostics.has_audiogram;
        }

        // trainings (20 blokk)
        for (int i = 0; i < 20; ++i) {
            c.sessions[i].vl = 0;
            c.sessions[i].vr = 0;
            for (int k = 0; k < 7; ++k) c.sessions[i].f[k] = false;
        }
        if (obj.containsKey("trainings") && obj["trainings"].is<JsonArray>()) {
            JsonArray t = obj["trainings"];
            for (int i = 0; i < 20 && i < (int)t.size(); ++i) {
                JsonObject s = t[i];
                c.sessions[i].vl = s["vl"] | c.sessions[i].vl;
                c.sessions[i].vr = s["vr"] | c.sessions[i].vr;
                if (s["f"].is<JsonArray>()) {
                    JsonArray ff = s["f"];
                    for (int k = 0; k < 7 && k < (int)ff.size(); ++k) {
                        c.sessions[i].f[k] = ff[k] | c.sessions[i].f[k];
                    }
                }
            }
        }

        g_clients.push_back(c);
    }

    Serial.printf("[STATE] clients.json betöltve, %u kliens.\n",
                  (unsigned)g_clients.size());
    return true;
}

// --- clients.json mentése ----------------------------------------------------
static bool save_clients() {
    DynamicJsonDocument doc(32768);
    JsonArray arr = doc.to<JsonArray>();

    for (const auto& c : g_clients) {
        JsonObject o = arr.createNestedObject();
        o["id"]             = c.id;
        o["name"]           = c.name;
        o["dob"]            = c.dob;
        o["active"]         = c.active;
        // diagnostics
        {
            JsonObject d = o.createNestedObject("diagnostics");
            d["asd"] = c.diagnostics.asd;
            d["stuttering"] = c.diagnostics.stuttering;
            d["hasAudiogram"] = c.diagnostics.has_audiogram;
        }
        // audiogram
        {
            JsonObject ag = o.createNestedObject("audiogram");
            JsonArray L = ag.createNestedArray("l");
            JsonArray R = ag.createNestedArray("r");
            for (int i=0;i<11;i++) { L.add((int)c.audiogram_l[i]); R.add((int)c.audiogram_r[i]); }
        }
        // trainings (20)
        {
            JsonArray t = o.createNestedArray("trainings");
            for (int i=0;i<20;i++) {
                JsonObject s = t.createNestedObject();
                s["vl"] = c.sessions[i].vl;
                s["vr"] = c.sessions[i].vr;
                JsonArray ff = s.createNestedArray("f");
                for (int k=0;k<7;k++) ff.add(c.sessions[i].f[k]);
            }
        }
    }

    File f = LittleFS.open(CLIENTS_FILE, "w");
    if (!f) {
        Serial.println("[STATE] clients.json mentési hiba!");
        return false;
    }
    size_t n = serializeJson(doc, f);
    f.close();

    Serial.printf("[STATE] clients.json mentve (%u byte).\n", (unsigned)n);
    return true;
}

// --- active.txt (aktív kliens index) betöltése ------------------------------
static bool load_active_index() {
    g_active_client_idx = -1;

    if (!LittleFS.exists(ACTIVE_IDX_FILE)) {
        Serial.println("[STATE] Nincs active.txt, nincs aktív kliens.");
        return false;
    }
    File f = LittleFS.open(ACTIVE_IDX_FILE, "r");
    if (!f) {
        Serial.println("[STATE] active.txt megnyitási hiba!");
        return false;
    }
    String s = f.readStringUntil('\n');
    f.close();

    g_active_client_idx = s.toInt();
    Serial.printf("[STATE] Aktív kliens index: %d\n", g_active_client_idx);
    return true;
}

static bool save_active_index() {
    File f = LittleFS.open(ACTIVE_IDX_FILE, "w");
    if (!f) {
        Serial.println("[STATE] active.txt mentési hiba!");
        return false;
    }
    f.printf("%d\n", g_active_client_idx);
    f.close();
    Serial.printf("[STATE] Aktív kliens index mentve: %d\n", g_active_client_idx);
    return true;
}

// --- naplófájl útvonala egy klienshez --------------------------------------
static String log_path_for(const String& client_id) {
    String p = LOG_DIR;
    if (!p.endsWith("/")) p += "/";
    p += client_id;
    p += ".json";
    return p;
}

// --- PUBLIC API -------------------------------------------------------------
bool state_begin() {
  calib_clear();

    if (!LittleFS.begin(true)) {
        Serial.println("[STATE] LittleFS mount FAIL!");
        return false;
    }
    Serial.println("[STATE] LittleFS mount OK.");

    // legyen /logs könyvtár
    if (!LittleFS.exists(LOG_DIR)) {
        LittleFS.mkdir(LOG_DIR);
    }

    load_config();
    load_clients();
    load_active_index();
    return true;
}

const DeviceConfig& state_get_config() {
    return g_cfg;
}

size_t state_get_client_count() {
    return g_clients.size();
}

bool state_get_client(size_t index, AitClient& out) {
    if (index >= g_clients.size()) {
        return false;
    }
    out = g_clients[index];
    return true;
}

int state_find_client_index_by_id(const String& id) {
    // 1) Első körben: pontos szöveges egyezés
    for (size_t i = 0; i < g_clients.size(); ++i) {
        if (g_clients[i].id == id) {
            return (int)i;
        }
    }

    // 2) Ha az ID számnak tűnik, próbáljuk numerikusan is
    if (id.length() > 0) {
        long n = id.toInt();
        if (n != 0 || id == "0") {
            for (size_t i = 0; i < g_clients.size(); ++i) {
                if (g_clients[i].id.toInt() == n) {
                    return (int)i;
                }
            }
        }
    }

    return -1;
}

bool state_add_or_update_client(const AitClient& client) {
    int idx = state_find_client_index_by_id(client.id);
    const bool is_new = (idx < 0);

    if (idx >= 0) {
        g_clients[idx] = client;
    } else {
        g_clients.push_back(client);
    }

    bool ok = save_clients();
    if (ok && is_new) {
        // Fresh per-client log so a newly created client always starts from block 1.
        TrainingLog fresh;
        fresh.schema_version        = 2;
        fresh.last_completed_block  = 0;
        fresh.last_block_timestamp  = 0;
        fresh.blocks_on_last_day    = 0;
        fresh.volume_offset_db_x10  = 0;
        state_save_training_log(client.id, fresh);
    }
    return ok;
}

bool state_delete_client(const String& client_id) {
    for (size_t i = 0; i < g_clients.size(); ++i) {
        if (g_clients[i].id == client_id) {
            // Remove per-client log
            LittleFS.remove(log_path_for(client_id));

            g_clients.erase(g_clients.begin() + i);

            if (g_active_client_idx == (int)i) {
                g_active_client_idx = -1;
                save_active_index();
            } else if (g_active_client_idx > (int)i) {
                // Keep active index consistent after erase
                g_active_client_idx--;
                save_active_index();
            }

            return save_clients();
        }
    }
    return false;
}

int state_get_active_client_idx() {
    return g_active_client_idx;
}

bool state_set_active_client(int index) {
    if (index < -1) return false;
    if (index >= (int)g_clients.size()) return false;

    g_active_client_idx = index;

    // Keep per-client 'active' flag in sync (useful for UI/debug).
    for (size_t i = 0; i < g_clients.size(); ++i) {
        g_clients[i].active = ((int)i == index);
    }

    // Persist both active index and updated clients.json.
    save_clients();
    return save_active_index();
}

// --- napló be/ki ------------------------------------------------------------
bool state_load_training_log(const String& client_id, TrainingLog& out) {
    // Defaults (brand new client)
    out.schema_version       = 2;
    out.last_completed_block = 0;
    out.last_block_timestamp = 0;
    out.blocks_on_last_day   = 0;
    out.volume_offset_db_x10 = 0;

    const String pth = log_path_for(client_id);

    // Avoid repeated noisy VFS errors if the file is missing: create an initial log once.
    File f = LittleFS.open(pth, "r");
    if (!f) {
        // Create default log for this client so subsequent reads are clean.
        state_save_training_log(client_id, out);
        return true;
    }

    DynamicJsonDocument doc(1024);
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) {
        Serial.printf("[STATE] Log JSON hiba: %s\n", err.c_str());
        return false;
    }

    uint8_t ver = doc["schema_version"] | 0;

    out.last_completed_block = doc["last_completed_block"] | 0;
    out.last_block_timestamp = doc["last_block_timestamp"] | 0;
    out.blocks_on_last_day   = doc["blocks_on_last_day"]   | 0;
    out.volume_offset_db_x10 = doc["volume_offset_db_x10"] | 0;
    out.activated_epoch      = doc["activated_epoch"]      | 0;

    // V0/V1 -> V2 migráció (óvatos): régi/átmeneti firmware-ek a blokk INDÍTÁSAKOR írták a logot.
    // Ez reboot után blokk-ugrást okozhatott (1 indítás után 2/20). Itt konzervatívan korrigálunk:
    // - last_completed_block-- (hogy ne ugorjon át egy blokkot)
    // - napi számláló + timestamp nullázása (szabályok újraindulnak)
    // - volume_offset megmarad
    if (ver < 2) {
        if (out.last_completed_block > 0) out.last_completed_block -= 1;
        out.blocks_on_last_day   = 0;
        out.last_block_timestamp = 0;
        out.schema_version       = 2;
        state_save_training_log(client_id, out);
    } else {
        out.schema_version = ver;
    }

    return true;
}


bool state_save_training_log(const String& client_id, const TrainingLog& log) {
    String p = log_path_for(client_id);
    File f = LittleFS.open(p, "w");
    if (!f) {
        Serial.printf("[STATE] Log mentési hiba %s\n", p.c_str());
        return false;
    }

    DynamicJsonDocument doc(1024);
    // V3.0: mindig a V2 sémát írjuk ki.
    doc["schema_version"]      = (uint8_t)2;
    doc["last_completed_block"] = log.last_completed_block;
    doc["last_block_timestamp"] = log.last_block_timestamp;
    doc["blocks_on_last_day"]   = log.blocks_on_last_day;
    doc["volume_offset_db_x10"] = log.volume_offset_db_x10;
    doc["activated_epoch"]      = log.activated_epoch;

    size_t n = serializeJson(doc, f);
    f.close();
    Serial.printf("[STATE] Log mentve (%u byte): %s\n", (unsigned)n, p.c_str());
    return true;
}

bool state_reload_clients() {
    return load_clients();
}

bool state_reload_active_index() {
    return load_active_index();
}
