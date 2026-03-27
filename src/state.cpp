#include "state.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>
#include <LittleFS.h>

#include <algorithm>
#include <vector>
#include <ctype.h>

static const char* CALIB_DIR = "/calibrations";
static const char* CALIB_INDEX_FILE = "/calibrations/index.json";

// -----------------------------------------------------------------------------
// Calibration profile helpers
// -----------------------------------------------------------------------------

static String sanitize_calibration_unit_id(const String& in) {
    String out;
    out.reserve(in.length());

    for (size_t i = 0; i < in.length(); ++i) {
        const char ch = in[i];
        if (isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_') {
            out += ch;
        } else if (ch == ' ' || ch == '.' || ch == '/') {
            out += '_';
        }
    }

    while (out.indexOf("__") >= 0) {
        out.replace("__", "_");
    }

    out.trim();
    return out;
}

static String calibration_profile_path_for(const String& unit_id) {
    String path = CALIB_DIR;
    if (!path.endsWith("/")) {
        path += "/";
    }
    path += sanitize_calibration_unit_id(unit_id);
    path += ".json";
    return path;
}

static bool calibration_profile_points_from_json(JsonArray arr, CalibrationProfile& out) {
    out.point_count = 0;
    out.valid = false;

    for (JsonVariant v : arr) {
        if (!v.is<JsonObject>()) {
            continue;
        }

        const float db = v["db"] | NAN;
        float pc = v["percent"] | NAN;
        if (!isfinite(db) || !isfinite(pc)) {
            continue;
        }

        if (out.point_count >= static_cast<int>(sizeof(out.points) / sizeof(out.points[0]))) {
            break;
        }

        if (pc < 0.0f) pc = 0.0f;
        if (pc > 100.0f) pc = 100.0f;

        out.points[out.point_count].db = db;
        out.points[out.point_count].percent = pc;
        ++out.point_count;
    }

    if (out.point_count > 0) {
        std::sort(
            out.points,
            out.points + out.point_count,
            [](const CalibrationPoint& a, const CalibrationPoint& b) { return a.db < b.db; }
        );
        out.valid = true;
    } else {
        out.valid = false;
    }

    // Üres curve esetén is sikeres betöltés:
    // a profil metaadatai ettől még érvényesek.
    return true;
}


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


static bool calib_load_from_active_profile() {
    CalibrationProfile profile;
    if (!state_calibration_get_active_profile(profile) || !profile.valid || profile.point_count <= 0) {
        return false;
    }

    g_calib_n = 0;
    g_calib_loaded = false;

    for (int i = 0;
         i < profile.point_count &&
         i < static_cast<int>(sizeof(g_calib_pts) / sizeof(g_calib_pts[0]));
         ++i) {
        g_calib_pts[g_calib_n].db = profile.points[i].db;
        g_calib_pts[g_calib_n].percent = profile.points[i].percent;
        ++g_calib_n;
    }

    if (g_calib_n <= 0) {
        return false;
    }

    std::sort(g_calib_pts, g_calib_pts + g_calib_n,
              [](const CalibPoint& a, const CalibPoint& b) { return a.db < b.db; });

    g_calib_loaded = true;
    return true;
}

static bool calib_load_best_available() {
    if (calib_load_from_active_profile()) {
        return true;
    }
    return calib_load_from_fs();
}


float state_db_to_percent(float target_db) {
    if (!isfinite(target_db)) {
        return NAN;
    }

    if (!g_calib_loaded) {
        (void)calib_load_best_available();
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

    // /logs könyvtár
    {
        File f = LittleFS.open("/logs", "r");
        if (f) {
            if (!f.isDirectory()) {
                Serial.println("[STATE] /logs exists but is FILE -> removing");
                f.close();
                LittleFS.remove("/logs");
            } else {
                Serial.println("[STATE] /logs directory already exists.");
                f.close();
            }
        }

        if (!LittleFS.exists("/logs")) {
            bool ok = LittleFS.mkdir("/logs");
            Serial.printf("[STATE] mkdir /logs -> %s\n", ok ? "OK" : "FAIL");
        }
    }

    // /calibrations könyvtár
    {
        File f = LittleFS.open("/calibrations", "r");
        if (f) {
            if (!f.isDirectory()) {
                Serial.println("[STATE] /calibrations exists but is FILE -> removing");
                f.close();
                LittleFS.remove("/calibrations");
            } else {
                Serial.println("[STATE] /calibrations directory already exists.");
                f.close();
            }
        }

        if (!LittleFS.exists("/calibrations")) {
            bool ok = LittleFS.mkdir("/calibrations");
            Serial.printf("[STATE] mkdir /calibrations -> %s\n", ok ? "OK" : "FAIL");
        }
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


bool state_calibration_index_load(CalibrationIndex& out) {
    out = CalibrationIndex();

    if (!LittleFS.exists(CALIB_INDEX_FILE)) {
        return false;
    }

    File f = LittleFS.open(CALIB_INDEX_FILE, "r");
    if (!f) {
        return false;
    }

    DynamicJsonDocument doc(4096);
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err || !doc.is<JsonObject>()) {
        return false;
    }

    JsonObject root = doc.as<JsonObject>();
    out.schema_version = root["schema_version"] | 1;
    out.active_unit_id = root["active_unit_id"] | "";

    if (root["profiles"].is<JsonArray>()) {
        JsonArray arr = root["profiles"].as<JsonArray>();
        for (JsonVariant v : arr) {
            if (!v.is<JsonObject>()) {
                continue;
            }
            if (out.profile_count >= static_cast<int>(sizeof(out.profiles) / sizeof(out.profiles[0]))) {
                break;
            }

            JsonObject o = v.as<JsonObject>();
            CalibrationProfileMeta& meta = out.profiles[out.profile_count];
            meta.unit_id = o["unit_id"] | "";
            meta.brand = o["brand"] | "";
            meta.model = o["model"] | "";
            meta.updated_at = o["updated_at"] | 0;

            if (meta.unit_id.length() > 0) {
                ++out.profile_count;
            }
        }
    }

    return true;
}

bool state_calibration_index_save(const CalibrationIndex& in) {
    DynamicJsonDocument doc(4096);
    JsonObject root = doc.to<JsonObject>();
    root["schema_version"] = in.schema_version;
    root["active_unit_id"] = in.active_unit_id;

    JsonArray arr = root.createNestedArray("profiles");
    for (int i = 0; i < in.profile_count; ++i) {
        const CalibrationProfileMeta& meta = in.profiles[i];
        if (meta.unit_id.length() <= 0) {
            continue;
        }

        JsonObject o = arr.createNestedObject();
        o["unit_id"] = meta.unit_id;
        o["brand"] = meta.brand;
        o["model"] = meta.model;
        o["updated_at"] = static_cast<long long>(meta.updated_at);
    }

    File f = LittleFS.open(CALIB_INDEX_FILE, "w");
    if (!f) {
        return false;
    }

    const size_t n = serializeJson(doc, f);
    f.close();
    return n > 0;
}

bool state_calibration_load_profile(const String& unit_id, CalibrationProfile& out) {
    out = CalibrationProfile();

    const String clean_id = sanitize_calibration_unit_id(unit_id);
    if (clean_id.length() <= 0) {
        return false;
    }

    const String path = calibration_profile_path_for(clean_id);
    if (!LittleFS.exists(path)) {
        return false;
    }

    File f = LittleFS.open(path, "r");
    if (!f) {
        return false;
    }

    DynamicJsonDocument doc(4096);
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err || !doc.is<JsonObject>()) {
        return false;
    }

    JsonObject root = doc.as<JsonObject>();
    out.schema_version = root["schema_version"] | 1;
    out.unit_id = root["unit_id"] | clean_id;
    out.brand = root["brand"] | "";
    out.model = root["model"] | "";
    out.notes = root["notes"] | "";
    out.created_at = root["created_at"] | 0;
    out.updated_at = root["updated_at"] | 0;

    if (!root["curve"].is<JsonArray>()) {
        return false;
    }

    return calibration_profile_points_from_json(root["curve"].as<JsonArray>(), out);
}

bool state_calibration_save_profile(const CalibrationProfile& profile) {
    const String clean_id = sanitize_calibration_unit_id(profile.unit_id);
    if (clean_id.length() <= 0) {
        return false;
    }

    CalibrationProfile to_save = profile;
    to_save.unit_id = clean_id;

    DynamicJsonDocument doc(4096);
    JsonObject root = doc.to<JsonObject>();
    root["schema_version"] = to_save.schema_version;
    root["unit_id"] = to_save.unit_id;
    root["brand"] = to_save.brand;
    root["model"] = to_save.model;
    root["notes"] = to_save.notes;
    root["created_at"] = static_cast<long long>(to_save.created_at);
    root["updated_at"] = static_cast<long long>(to_save.updated_at);

    JsonArray curve = root.createNestedArray("curve");
    for (int i = 0; i < to_save.point_count; ++i) {
        JsonObject p = curve.createNestedObject();
        p["db"] = to_save.points[i].db;
        p["percent"] = to_save.points[i].percent;
    }

    File f = LittleFS.open(calibration_profile_path_for(clean_id), "w");
    if (!f) {
        return false;
    }

    const size_t n = serializeJson(doc, f);
    f.close();
    if (n <= 0) {
        return false;
    }

    CalibrationIndex index;
    state_calibration_index_load(index);

    bool found = false;
    for (int i = 0; i < index.profile_count; ++i) {
        CalibrationProfileMeta& meta = index.profiles[i];
        if (meta.unit_id == clean_id) {
            meta.brand = to_save.brand;
            meta.model = to_save.model;
            meta.updated_at = to_save.updated_at;
            found = true;
            break;
        }
    }

    if (!found && index.profile_count < static_cast<int>(sizeof(index.profiles) / sizeof(index.profiles[0]))) {
        CalibrationProfileMeta& meta = index.profiles[index.profile_count++];
        meta.unit_id = clean_id;
        meta.brand = to_save.brand;
        meta.model = to_save.model;
        meta.updated_at = to_save.updated_at;
    }

    if (index.active_unit_id.length() <= 0) {
        index.active_unit_id = clean_id;
    }

    const bool ok = state_calibration_index_save(index);
    if (ok) {
        state_calibration_invalidate();
    }
    return ok;
}

bool state_calibration_set_active_profile(const String& unit_id) {
    const String clean_id = sanitize_calibration_unit_id(unit_id);
    if (clean_id.length() <= 0) {
        return false;
    }

    CalibrationProfile profile;
    if (!state_calibration_load_profile(clean_id, profile)) {
        return false;
    }

    CalibrationIndex index;
    state_calibration_index_load(index);
    index.active_unit_id = clean_id;

    bool found = false;
    for (int i = 0; i < index.profile_count; ++i) {
        if (index.profiles[i].unit_id == clean_id) {
            index.profiles[i].brand = profile.brand;
            index.profiles[i].model = profile.model;
            index.profiles[i].updated_at = profile.updated_at;
            found = true;
            break;
        }
    }

    if (!found && index.profile_count < static_cast<int>(sizeof(index.profiles) / sizeof(index.profiles[0]))) {
        CalibrationProfileMeta& meta = index.profiles[index.profile_count++];
        meta.unit_id = clean_id;
        meta.brand = profile.brand;
        meta.model = profile.model;
        meta.updated_at = profile.updated_at;
    }

    const bool ok = state_calibration_index_save(index);
    if (ok) {
        state_calibration_invalidate();
    }
    return ok;
}

String state_calibration_get_active_unit_id() {
    CalibrationIndex index;
    if (!state_calibration_index_load(index)) {
        return "";
    }
    return index.active_unit_id;
}

bool state_calibration_get_active_profile(CalibrationProfile& out) {
    const String active = state_calibration_get_active_unit_id();
    if (active.length() <= 0) {
        return false;
    }
    return state_calibration_load_profile(active, out);
}
