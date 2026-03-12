#pragma once
#include <Arduino.h>
#include <stdint.h>

/**
 * Globális konfiguráció a /config.json-ból.
 */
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
    int     mqtt_tls;
    String  mqtt_ca_path;
    String mode;
};

/**
 * Diagnosztikai köztes struktúra.
 */
struct Diagnostics {
    bool asd = false;
    bool stuttering = false;
    bool has_audiogram = false;
};

/**
 * Tréning szekció (blokk) adatai.
 */
struct Session {
    bool active = true;
    bool f[7] = {false, false, false, false, false, false, false};  // notch filters: 8k,4k,3k,2k,1.5k,1k,750
    float vl = 0;      // bal fül dB
    float vr = 0;      // jobb fül dB
};

/**
 * Egy kliens fő struktúrája.
 */
struct AitClient {
    String id;
    String name;
    String dob;
    Diagnostics diagnostics;
    bool active = false;
    int16_t gain_l_db_x10 = 0;
    int16_t gain_r_db_x10 = 0;
    // Audiogram (11 frekvenciapont, l=bal, r=jobb)
    int8_t audiogram_l[11] = {0};
    int8_t audiogram_r[11] = {0};
    bool has_audiogram = false;

    Session sessions[20];
    // Egyéb mezők...
};

/**
 * Per-kliens tréning napló (logs/<id>.json)
 */
struct TrainingLog {
    // 0/1 = legacy/átmeneti formátum: korábbi firmware-ek a blokk INDÍTÁSAKOR írták a logot.
    // 2   = jelenlegi (V3.0) formátum: a log a blokk BEFEJEZÉSEKOR frissül.
    //       (Így a napi limit és a 3 órás szünet szabály pontosan érvényesíthető.)
    uint8_t schema_version = 2;
    int last_completed_block = 0;
    time_t last_block_timestamp = 0;
    int blocks_on_last_day = 0;
    int16_t volume_offset_db_x10 = 0;
    uint32_t activated_epoch = 0; // trainer activation time (epoch), 0 if never
};

// ---- API ----

// Kalibráció: dB -> % (0..100)
float state_db_to_percent(float targetDb);
bool  state_calibration_ready();   // true ha van betoltott, ervenyes kalibracios gorbe

// Kalibrációs görbe cache érvénytelenítése (pl. calibration.json mentése után)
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