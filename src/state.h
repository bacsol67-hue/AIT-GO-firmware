#pragma once

#include <Arduino.h>
#include <stdint.h>

// Device-level configuration loaded from /config.json.
struct DeviceConfig {
    String trainer_ssid;
    String trainer_pass;
    String client_ssid;
    String client_pass;
    String bt_name;
    String bt_local_name;
    String bt_addr;
    String mqtt_host;
    uint16_t mqtt_port;
    String mqtt_user;
    String mqtt_pass;
    String mqtt_base;
    int mqtt_tls;
    String mqtt_ca_path;
    String mode;
};

// Client diagnostic flags used by UI and protocol logic.
struct Diagnostics {
    bool asd = false;
    bool stuttering = false;
    bool has_audiogram = false;
};

// One training block configuration.
struct Session {
    bool active = true;
    bool f[6] = {false, false, false, false, false, false};
    float vl = 0.0f;  // Left ear target level in dB
    float vr = 0.0f;  // Right ear target level in dB
};

// Main client record.
struct AitClient {
    String id;
    String name;
    String dob;
    Diagnostics diagnostics;
    bool active = false;
    int16_t gain_l_db_x10 = 0;
    int16_t gain_r_db_x10 = 0;

    // Audiogram points for 11 frequencies.
    int8_t audiogram_l[11] = {0};
    int8_t audiogram_r[11] = {0};
    bool has_audiogram = false;

    Session sessions[20];
};

// Per-client training log stored in /logs/<id>.json.
struct TrainingLog {
    // Schema version:
    // 0/1 = legacy firmware wrote the log at block start.
    // 2   = current format writes the log at block completion.
    uint8_t schema_version = 2;
    int last_completed_block = 0;
    time_t last_block_timestamp = 0;
    int blocks_on_last_day = 0;
    int16_t volume_offset_db_x10 = 0;
};

// Headphone-linked calibration point.
struct CalibrationPoint {
    float db = 0.0f;
    float percent = 0.0f;
};

// Short metadata entry stored in the calibration index.
struct CalibrationProfileMeta {
    String unit_id;
    String brand;
    String model;
    time_t updated_at = 0;
};

// Full calibration profile for a specific headphone unit.
struct CalibrationProfile {
    uint8_t schema_version = 1;
    String unit_id;
    String brand;
    String model;
    String notes;
    time_t created_at = 0;
    time_t updated_at = 0;
    CalibrationPoint points[32];
    int point_count = 0;
    bool valid = false;
};

// Global calibration index that tracks known profiles and the active one.
struct CalibrationIndex {
    uint8_t schema_version = 1;
    String active_unit_id;
    CalibrationProfileMeta profiles[16];
    int profile_count = 0;
};


// Calibration: convert target dB to output percent (0..100).
float state_db_to_percent(float target_db);

// Invalidate cached calibration data after calibration.json changes.
void state_calibration_invalidate();

bool state_begin();
const DeviceConfig& state_get_config();

size_t state_get_client_count();
bool state_get_client(size_t index, AitClient& out);
int state_find_client_index_by_id(const String& id);
bool state_add_or_update_client(const AitClient& client);
bool state_delete_client(const String& client_id);

int state_get_active_client_idx();
bool state_set_active_client(int index);

bool state_load_training_log(const String& client_id, TrainingLog& out);
bool state_save_training_log(const String& client_id, const TrainingLog& log);

bool state_reload_clients();
bool state_reload_active_index();


bool state_calibration_index_load(CalibrationIndex& out);
bool state_calibration_index_save(const CalibrationIndex& in);

bool state_calibration_load_profile(const String& unit_id, CalibrationProfile& out);
bool state_calibration_save_profile(const CalibrationProfile& profile);

bool state_calibration_set_active_profile(const String& unit_id);
String state_calibration_get_active_unit_id();
bool state_calibration_get_active_profile(CalibrationProfile& out);
