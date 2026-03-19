#include "state.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>
#include <LittleFS.h>

#include <algorithm>
#include <vector>

// -----------------------------------------------------------------------------
// Calibration cache
// -----------------------------------------------------------------------------
// /calibration.json format:
// [ { "db": 55, "percent": 35 }, ... ]

struct CalibPoint {
    float db = 0.0f;
    float percent = 0.0f;
};

static CalibPoint g_calib_pts[32];
static int g_calib_n = 0;
static bool g_calib_loaded = false;

static void calib_clear() {
    g_calib_n = 0;
    g_calib_loaded = false;
}

static bool calib_load_from_fs() {
    g_calib_n = 0;
    g_calib_loaded = false;

    if (!LittleFS.exists("/calibration.json")) {
        return false;
    }

    File f = LittleFS.open("/calibration.json", "r");
    if (!f) {
        return false;
    }

    String body = f.readString();
    f.close();

    if (!body.length()) {
        return false;
    }

    DynamicJsonDocument doc(2048);
    auto err = deserializeJson(doc, body);
    if (err || !doc.is<JsonArray>()) {
        return false;
    }

    JsonArray arr = doc.as<JsonArray>();
    for (JsonVariant v : arr) {
        if (!v.is<JsonObject>()) {
            continue;
        }

        float db = v["db"] | NAN;
        float pc = v["percent"] | NAN;
        if (!isfinite(db) || !isfinite(pc)) {
            continue;
        }

        if (g_calib_n >= static_cast<int>(sizeof(g_calib_pts) / sizeof(g_calib_pts[0]))) {
            break;
        }

        if (pc < 0.0f) pc = 0.0f;
        if (pc > 100.0f) pc = 100.0f;

        g_calib_pts[g_calib_n].db = db;
        g_calib_pts[g_calib_n].percent = pc;
        ++g_calib_n;
    }

    if (g_calib_n <= 0) {
        return false;
    }

    std::sort(
        g_calib_pts,
        g_calib_pts + g_calib_n,
        [](const CalibPoint& a, const CalibPoint& b) { return a.db < b.db; }
    );

    g_calib_loaded = true;
    return true;
}

float state_db_to_percent(float target_db) {
    if (!isfinite(target_db)) {
        return NAN;
    }

    if (!g_calib_loaded) {
        (void)calib_load_from_fs();
    }

    if (g_calib_n <= 0) {
        const float kMinDb = 40.0f;
        const float kMaxDb = 85.0f;

        if (target_db <= kMinDb) return 0.0f;
        if (target_db >= kMaxDb) return 100.0f;

        return (target_db - kMinDb) * 100.0f / (kMaxDb - kMinDb);
    }

    if (target_db <= g_calib_pts[0].db) {
        return g_calib_pts[0].percent;
    }

    if (target_db >= g_calib_pts[g_calib_n - 1].db) {
        return g_calib_pts[g_calib_n - 1].percent;
    }

    for (int i = 0; i < g_calib_n - 1; ++i) {
        const CalibPoint& p1 = g_calib_pts[i];
        const CalibPoint& p2 = g_calib_pts[i + 1];
        if (target_db >= p1.db && target_db <= p2.db) {
            float ratio = (target_db - p1.db) / (p2.db - p1.db);
            return p1.percent + ratio * (p2.percent - p1.percent);
        }
    }

    return g_calib_pts[g_calib_n - 1].percent;
}

void state_calibration_invalidate() {
    calib_clear();
}

// -----------------------------------------------------------------------------
// Calibration session state (A8.1)
// -----------------------------------------------------------------------------

static CalibrationSessionState g_cal_session;

// -----------------------------------------------------------------------------
// Filesystem paths
// -----------------------------------------------------------------------------

static const char* CONFIG_FILE = "/config.json";
static const char* CLIENTS_FILE = "/clients.json";
static const char* ACTIVE_IDX_FILE = "/active.txt";
static const char* LOG_DIR = "/logs";

// -----------------------------------------------------------------------------
// In-memory state
// -----------------------------------------------------------------------------

static DeviceConfig g_cfg;
static std::vector<AitClient> g_clients;
static int g_active_client_idx = -1;

// -----------------------------------------------------------------------------
// Config loading
// -----------------------------------------------------------------------------

static bool load_config() {
    g_cfg = DeviceConfig();

    if (!LittleFS.exists(CONFIG_FILE)) {
        Serial.println("[STATE] Missing config.json, using empty defaults.");
        return false;
    }

    File f = LittleFS.open(CONFIG_FILE, "r");
    if (!f) {
        Serial.println("[STATE] Failed to open config.json.");
        return false;
    }

    DynamicJsonDocument doc(2048);
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err) {
        Serial.printf("[STATE] config.json JSON error: %s\n", err.c_str());
        return false;
    }

    g_cfg.trainer_ssid = doc["trainer_ssid"] | "";
    g_cfg.trainer_pass = doc["trainer_pass"] | "";
    g_cfg.client_ssid = doc["client_ssid"] | "";
    g_cfg.client_pass = doc["client_pass"] | "";

    g_cfg.bt_name = doc["bt_name"] | "";
    g_cfg.bt_local_name = doc["bt_local_name"] | "";
    g_cfg.bt_addr = doc["bt_addr"] | "";

    g_cfg.mqtt_host = doc["mqtt_host"] | "";
    g_cfg.mqtt_port = doc["mqtt_port"] | 1883;
    g_cfg.mqtt_user = doc["mqtt_user"] | "";
    g_cfg.mqtt_pass = doc["mqtt_pass"] | "";
    g_cfg.mqtt_base = doc["mqtt_base"] | "";
    g_cfg.mqtt_tls = doc["mqtt_tls"] | 0;
    g_cfg.mqtt_ca_path = doc["mqtt_ca_path"] | "";

    g_cfg.mode = doc["mode"] | "trainer";

    Serial.println("[STATE] config.json loaded.");
    return true;
}

// -----------------------------------------------------------------------------
// Client database loading / saving
// -----------------------------------------------------------------------------

static bool load_clients() {
    g_clients.clear();

    if (!LittleFS.exists(CLIENTS_FILE)) {
        Serial.println("[STATE] Missing clients.json, using empty client list.");
        return false;
    }

    File f = LittleFS.open(CLIENTS_FILE, "r");
    if (!f) {
        Serial.println("[STATE] Failed to open clients.json.");
        return false;
    }

    DynamicJsonDocument doc(32768);
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err) {
        Serial.printf("[STATE] clients.json JSON error: %s\n", err.c_str());
        return false;
    }

    if (!doc.is<JsonArray>()) {
        Serial.println("[STATE] clients.json is not an array.");
        return false;
    }

    for (JsonObject obj : doc.as<JsonArray>()) {
        AitClient c;

        if (obj.containsKey("id")) {
            JsonVariant v_id = obj["id"];
            if (v_id.is<int>() || v_id.is<long>() || v_id.is<unsigned int>() || v_id.is<unsigned long>()) {
                c.id = String(v_id.as<long>());
            } else if (v_id.is<const char*>()) {
                const char* s = v_id.as<const char*>();
                c.id = s ? String(s) : String("");
            } else {
                c.id = v_id.as<String>();
            }
        } else {
            c.id = "";
        }

        c.name = obj["name"] | "";
        c.dob = obj["dob"] | "";
        c.active = obj["active"] | false;

        c.diagnostics.asd = false;
        c.diagnostics.stuttering = false;
        c.diagnostics.has_audiogram = false;

        if (obj.containsKey("diagnostics") && obj["diagnostics"].is<JsonObject>()) {
            JsonObject d = obj["diagnostics"];
            c.diagnostics.asd = d["asd"] | false;
            c.diagnostics.stuttering = d["stuttering"] | false;
            c.diagnostics.has_audiogram = d["hasAudiogram"] | false;
        }

        for (int i = 0; i < 11; ++i) {
            c.audiogram_l[i] = 0;
            c.audiogram_r[i] = 0;
        }

        if (obj.containsKey("audiogram") && obj["audiogram"].is<JsonObject>()) {
            JsonObject ag = obj["audiogram"];
            JsonArray left = ag["l"];
            JsonArray right = ag["r"];

            for (int i = 0; i < 11; ++i) {
                int lv = left[i] | 0;
                int rv = right[i] | 0;

                if (lv < -128) lv = -128;
                if (lv > 127) lv = 127;
                if (rv < -128) rv = -128;
                if (rv > 127) rv = 127;

                c.audiogram_l[i] = static_cast<int8_t>(lv);
                c.audiogram_r[i] = static_cast<int8_t>(rv);
            }

            if (!c.diagnostics.has_audiogram) {
                c.diagnostics.has_audiogram = true;
            }
            c.has_audiogram = c.diagnostics.has_audiogram;
        }

        for (int i = 0; i < 20; ++i) {
            c.sessions[i].vl = 0.0f;
            c.sessions[i].vr = 0.0f;
            for (int k = 0; k < 6; ++k) {
                c.sessions[i].f[k] = false;
            }
        }

        if (obj.containsKey("trainings") && obj["trainings"].is<JsonArray>()) {
            JsonArray t = obj["trainings"];
            for (int i = 0; i < 20 && i < static_cast<int>(t.size()); ++i) {
                JsonObject s = t[i];
                c.sessions[i].vl = s["vl"] | c.sessions[i].vl;
                c.sessions[i].vr = s["vr"] | c.sessions[i].vr;

                if (s["f"].is<JsonArray>()) {
                    JsonArray ff = s["f"];
                    for (int k = 0; k < 6 && k < static_cast<int>(ff.size()); ++k) {
                        c.sessions[i].f[k] = ff[k] | c.sessions[i].f[k];
                    }
                }
            }
        }

        g_clients.push_back(c);
    }

    Serial.printf("[STATE] clients.json loaded, %u clients.\n", static_cast<unsigned>(g_clients.size()));
    return true;
}

static bool save_clients() {
    DynamicJsonDocument doc(32768);
    JsonArray arr = doc.to<JsonArray>();

    for (const auto& c : g_clients) {
        JsonObject o = arr.createNestedObject();
        o["id"] = c.id;
        o["name"] = c.name;
        o["dob"] = c.dob;
        o["active"] = c.active;

        {
            JsonObject d = o.createNestedObject("diagnostics");
            d["asd"] = c.diagnostics.asd;
            d["stuttering"] = c.diagnostics.stuttering;
            d["hasAudiogram"] = c.diagnostics.has_audiogram;
        }

        {
            JsonObject ag = o.createNestedObject("audiogram");
            JsonArray left = ag.createNestedArray("l");
            JsonArray right = ag.createNestedArray("r");
            for (int i = 0; i < 11; ++i) {
                left.add(static_cast<int>(c.audiogram_l[i]));
                right.add(static_cast<int>(c.audiogram_r[i]));
            }
        }

        {
            JsonArray t = o.createNestedArray("trainings");
            for (int i = 0; i < 20; ++i) {
                JsonObject s = t.createNestedObject();
                s["vl"] = c.sessions[i].vl;
                s["vr"] = c.sessions[i].vr;
                JsonArray ff = s.createNestedArray("f");
                for (int k = 0; k < 6; ++k) {
                    ff.add(c.sessions[i].f[k]);
                }
            }
        }
    }

    File f = LittleFS.open(CLIENTS_FILE, "w");
    if (!f) {
        Serial.println("[STATE] Failed to save clients.json.");
        return false;
    }

    size_t n = serializeJson(doc, f);
    f.close();

    Serial.printf("[STATE] clients.json saved (%u bytes).\n", static_cast<unsigned>(n));
    return true;
}

// -----------------------------------------------------------------------------
// Active client index persistence
// -----------------------------------------------------------------------------

static bool load_active_index() {
    g_active_client_idx = -1;

    if (!LittleFS.exists(ACTIVE_IDX_FILE)) {
        Serial.println("[STATE] Missing active.txt, no active client.");
        return false;
    }

    File f = LittleFS.open(ACTIVE_IDX_FILE, "r");
    if (!f) {
        Serial.println("[STATE] Failed to open active.txt.");
        return false;
    }

    String s = f.readStringUntil('\n');
    f.close();

    g_active_client_idx = s.toInt();
    Serial.printf("[STATE] Active client index: %d\n", g_active_client_idx);
    return true;
}

static bool save_active_index() {
    File f = LittleFS.open(ACTIVE_IDX_FILE, "w");
    if (!f) {
        Serial.println("[STATE] Failed to save active.txt.");
        return false;
    }

    f.printf("%d\n", g_active_client_idx);
    f.close();

    Serial.printf("[STATE] Active client index saved: %d\n", g_active_client_idx);
    return true;
}

// -----------------------------------------------------------------------------
// Per-client training log helpers
// -----------------------------------------------------------------------------

static String log_path_for(const String& client_id) {
    String path = LOG_DIR;
    if (!path.endsWith("/")) {
        path += "/";
    }
    path += client_id;
    path += ".json";
    return path;
}

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

bool state_begin() {
    calib_clear();

    if (!LittleFS.begin(true)) {
        Serial.println("[STATE] LittleFS mount FAIL.");
        return false;
    }

    Serial.println("[STATE] LittleFS mount OK.");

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
    for (size_t i = 0; i < g_clients.size(); ++i) {
        if (g_clients[i].id == id) {
            return static_cast<int>(i);
        }
    }

    if (id.length() > 0) {
        long n = id.toInt();
        if (n != 0 || id == "0") {
            for (size_t i = 0; i < g_clients.size(); ++i) {
                if (g_clients[i].id.toInt() == n) {
                    return static_cast<int>(i);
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
        TrainingLog fresh;
        fresh.schema_version = 2;
        fresh.last_completed_block = 0;
        fresh.last_block_timestamp = 0;
        fresh.blocks_on_last_day = 0;
        fresh.volume_offset_db_x10 = 0;
        state_save_training_log(client.id, fresh);
    }

    return ok;
}

bool state_delete_client(const String& client_id) {
    for (size_t i = 0; i < g_clients.size(); ++i) {
        if (g_clients[i].id == client_id) {
            LittleFS.remove(log_path_for(client_id));
            g_clients.erase(g_clients.begin() + static_cast<long>(i));

            if (g_active_client_idx == static_cast<int>(i)) {
                g_active_client_idx = -1;
                save_active_index();
            } else if (g_active_client_idx > static_cast<int>(i)) {
                --g_active_client_idx;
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
    if (index < -1) {
        return false;
    }
    if (index >= static_cast<int>(g_clients.size())) {
        return false;
    }

    g_active_client_idx = index;
    return save_active_index();
}

bool state_load_training_log(const String& client_id, TrainingLog& out) {
    out.schema_version = 2;
    out.last_completed_block = 0;
    out.last_block_timestamp = 0;
    out.blocks_on_last_day = 0;
    out.volume_offset_db_x10 = 0;

    const String path = log_path_for(client_id);
    File f = LittleFS.open(path, "r");
    if (!f) {
        state_save_training_log(client_id, out);
        return true;
    }

    DynamicJsonDocument doc(1024);
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err) {
        Serial.printf("[STATE] Training log JSON error: %s\n", err.c_str());
        return false;
    }

    uint8_t ver = doc["schema_version"] | 0;
    out.last_completed_block = doc["last_completed_block"] | 0;
    out.last_block_timestamp = doc["last_block_timestamp"] | 0;
    out.blocks_on_last_day = doc["blocks_on_last_day"] | 0;
    out.volume_offset_db_x10 = doc["volume_offset_db_x10"] | 0;

    // Migrate legacy logs that were written at block start instead of completion.
    if (ver < 2) {
        if (out.last_completed_block > 0) {
            --out.last_completed_block;
        }
        out.blocks_on_last_day = 0;
        out.last_block_timestamp = 0;
        out.schema_version = 2;
        state_save_training_log(client_id, out);
    } else {
        out.schema_version = ver;
    }

    return true;
}

bool state_save_training_log(const String& client_id, const TrainingLog& log) {
    String path = log_path_for(client_id);
    File f = LittleFS.open(path, "w");
    if (!f) {
        Serial.printf("[STATE] Failed to save training log: %s\n", path.c_str());
        return false;
    }

    DynamicJsonDocument doc(1024);
    doc["schema_version"] = static_cast<uint8_t>(2);
    doc["last_completed_block"] = log.last_completed_block;
    doc["last_block_timestamp"] = log.last_block_timestamp;
    doc["blocks_on_last_day"] = log.blocks_on_last_day;
    doc["volume_offset_db_x10"] = log.volume_offset_db_x10;

    size_t n = serializeJson(doc, f);
    f.close();

    Serial.printf("[STATE] Training log saved (%u bytes): %s\n", static_cast<unsigned>(n), path.c_str());
    return true;
}

bool state_reload_clients() {
    return load_clients();
}

bool state_reload_active_index() {
    return load_active_index();
}

const CalibrationSessionState& state_get_calibration_session() {
    return g_cal_session;
}

void state_set_calibration_active(bool active) {
    g_cal_session.active = active;
    if (!active) {
        g_cal_session.mode = CalibrationMode::Off;
        g_cal_session.step_index = -1;
        g_cal_session.noise_playing = false;
    }
}

void state_set_calibration_mode(CalibrationMode mode) {
    g_cal_session.mode = mode;
}

void state_set_calibration_step(int step) {
    g_cal_session.step_index = step;
}

void state_set_calibration_noise(bool playing) {
    g_cal_session.noise_playing = playing;
}

void state_set_calibration_preview(float db, uint8_t percent) {
    g_cal_session.preview_target_db = db;
    g_cal_session.preview_percent = percent;
}

void state_reset_calibration_session() {
    g_cal_session = CalibrationSessionState();
}