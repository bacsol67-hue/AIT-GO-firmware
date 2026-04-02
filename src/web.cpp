#include "web.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <M5Unified.h>
#include <SD.h>
#include <math.h>
#include <time.h>

#include <vector>

#include "audio.h"
#include "protocol.h"
#include "state.h"
#include "ui.h"
#include "wifi_manager.h"

#include <Preferences.h>
Preferences prefs;

String getStoredSN() {
  prefs.begin("device", true);
  String sn = prefs.getString("sn", "");
  prefs.end();
  return sn;
}

String generateSN() {
  uint64_t chipid = ESP.getEfuseMac();
  uint32_t shortid = (uint32_t)(chipid & 0xFFFFFF);
  char buf[10];
  sprintf(buf, "GO-%06X", shortid);
  return String(buf);
}

String ensureSN() {
  String sn = getStoredSN();
  if (sn.length() > 0) return sn;

  sn = generateSN();
  prefs.begin("device", false);
  prefs.putString("sn", sn);
  prefs.end();
  return sn;
}



// -----------------------------------------------------------------------------
// Module state
// -----------------------------------------------------------------------------

static AsyncWebServer* g_srv = nullptr;
static NetworkRole g_role = NETWORK_ROLE_OFFLINE;

static constexpr const char* kClientsFile = "/clients.json";
static constexpr const char* kLogDir = "/logs";

// Cache calibration file presence to avoid repeated flash I/O from /api/status.
static bool g_calib_wired_exists = false;
static bool g_calib_bt_exists = false;

// Cache SD music file scan to avoid repeated SD traversal from frequent /api/system/status polling.
static int g_music_files_cached = -1;
static bool g_music_scan_done = false;

// -----------------------------------------------------------------------------
// Client and log helpers
// -----------------------------------------------------------------------------

static String logPathForId(const String& id) {
  return String("/logs/") + id + ".json";
}

struct ClientSig {
  String id;
  String name;
  String dob;
};

static void collectClientSigs(std::vector<ClientSig>& sigs) {
  sigs.clear();

  AitClient client;
  const size_t count = state_get_client_count();
  sigs.reserve(count);

  for (size_t i = 0; i < count; ++i) {
    if (!state_get_client(i, client)) {
      continue;
    }

    ClientSig sig;
    sig.id = client.id;
    sig.name = client.name;
    sig.dob = client.dob;
    sigs.push_back(sig);
  }
}

static const ClientSig* findSigById(const std::vector<ClientSig>& sigs,
                                    const String& id) {
  for (const auto& sig : sigs) {
    if (sig.id == id) {
      return &sig;
    }
  }
  return nullptr;
}

// If a client ID is reused with a different DOB, treat it as a new person and
// remove the old training log bound to that reused ID.
static void purgeReusedIdLogsIfDobChanged(
    const std::vector<ClientSig>& oldSigs,
    const std::vector<ClientSig>& newSigs) {
  for (const auto& newSig : newSigs) {
    const ClientSig* oldSig = findSigById(oldSigs, newSig.id);
    if (oldSig == nullptr) {
      continue;
    }

    if (oldSig->dob.length() && newSig.dob.length() && oldSig->dob != newSig.dob) {
      const String path = logPathForId(newSig.id);
      if (LittleFS.exists(path)) {
        LittleFS.remove(path);
      }
    }
  }
}

static void collectClientIds(std::vector<String>& ids) {
  ids.clear();

  AitClient client;
  const size_t count = state_get_client_count();
  ids.reserve(count);

  for (size_t i = 0; i < count; ++i) {
    if (state_get_client(i, client)) {
      ids.push_back(client.id);
    }
  }
}

static bool idInList(const std::vector<String>& ids, const String& id) {
  for (const auto& value : ids) {
    if (value == id) {
      return true;
    }
  }
  return false;
}

// Remove all per-client logs under /logs.
static void purgeAllLogs() {
  if (!LittleFS.exists(kLogDir)) {
    return;
  }

  File root = LittleFS.open(kLogDir);
  if (!root) {
    return;
  }

  File file = root.openNextFile();
  while (file) {
    const bool isDir = file.isDirectory();
    const String path = file.name();
    file.close();

    if (!isDir && path.length()) {
      LittleFS.remove(path);
    }

    file = root.openNextFile();
  }

  root.close();
}

// Remove logs that no longer belong to any client in the current database.
static void purgeOrphanLogs(const std::vector<String>& oldIds,
                            const std::vector<String>& newIds) {
  for (const auto& oldId : oldIds) {
    if (idInList(newIds, oldId)) {
      continue;
    }

    const String path = logPathForId(oldId);
    if (LittleFS.exists(path)) {
      LittleFS.remove(path);
    }
  }
}

// -----------------------------------------------------------------------------
// Generic web helpers
// -----------------------------------------------------------------------------

static inline void addCors(AsyncWebServerResponse* response) {
  response->addHeader("Access-Control-Allow-Origin", "*");
  response->addHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  response->addHeader("Access-Control-Allow-Headers", "*");
}

static void sendJson(AsyncWebServerRequest* req, int code, const String& body) {
  auto* response = req->beginResponse(code, "application/json", body);
  addCors(response);
  req->send(response);
}

static String urlDecode(const String& in) {
  String out;
  out.reserve(in.length());

  auto hex = [](char ch) -> int {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return 0;
  };

  for (size_t i = 0; i < in.length(); ++i) {
    const char c = in[i];
    if (c == '%' && i + 2 < in.length()) {
      const char value = static_cast<char>((hex(in[i + 1]) << 4) | hex(in[i + 2]));
      out += value;
      i += 2;
    } else if (c == '+') {
      out += ' ';
    } else {
      out += c;
    }
  }

  return out;
}

// Client mode must not expose trainer administration endpoints.
static bool ensureTrainer(AsyncWebServerRequest* req) {
  if (g_role == NETWORK_ROLE_CLIENT) {
    sendJson(req, 403, "{\"error\":\"forbidden\"}");
    return false;
  }
  return true;
}

static bool endsWithAudio(const String& name) {
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".wav") || lower.endsWith(".mp3") || lower.endsWith(".m4a");
}

static void listAudioFiles(JsonArray out, const String& base) {
  File root = SD.open(base);
  if (!root || !root.isDirectory()) {
    return;
  }

  File file = root.openNextFile();
  while (file) {
    const String name = file.name();

    if (file.isDirectory()) {
      const String sub = name.startsWith("/") ? name : (String(base) + "/" + name);
      listAudioFiles(out, sub);
    } else {
      const String full = name.startsWith("/") ? name : (String(base) + "/" + name);
      if (endsWithAudio(full)) {
        out.add(full);
      }
    }

    file = root.openNextFile();
  }
}

// Helper used by chunked POST handlers.
struct BodyBuf {
  String data;

  void reset() { data = ""; }
  void append(const uint8_t* d, size_t len) { data.concat((const char*)d, len); }
};

static const char* getCalibFileForCurrentOutput() {
  // Current V3 hardware uses only the wired headphone path.
  return "/calibration.json";
}

// -----------------------------------------------------------------------------
// Client database handlers
// -----------------------------------------------------------------------------

static void handleClientsGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  if (!LittleFS.begin()) {
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }

  File file = LittleFS.open(kClientsFile, "r");
  if (!file) {
    sendJson(req, 200, "[]");
    return;
  }

  String body = file.readString();
  file.close();

  if (!body.length()) {
    body = "[]";
  }

  sendJson(req, 200, body);
}

static void handleClientsPost(AsyncWebServerRequest* req,
                              uint8_t* data,
                              size_t len,
                              size_t index,
                              size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static File writeFile;
  static std::vector<String> prevIds;
  static std::vector<ClientSig> prevSigs;

  if (index == 0) {
    if (!LittleFS.begin()) {
      sendJson(req, 500, "{\"error\":\"fs\"}");
      return;
    }

    collectClientSigs(prevSigs);
    collectClientIds(prevIds);

    writeFile = LittleFS.open(kClientsFile, "w");
    if (!writeFile) {
      sendJson(req, 500, "{\"error\":\"open\"}");
      return;
    }
  }

  if (!writeFile) {
    sendJson(req, 500, "{\"error\":\"open\"}");
    return;
  }

  writeFile.write(data, len);

  if (index + len != total) {
    return;
  }

  writeFile.close();

  // Refresh the in-memory client list immediately after saving the file.
  state_reload_clients();

  std::vector<String> newIds;
  std::vector<ClientSig> newSigs;
  collectClientIds(newIds);
  collectClientSigs(newSigs);

  purgeOrphanLogs(prevIds, newIds);
  purgeReusedIdLogsIfDobChanged(prevSigs, newSigs);

  const int active = state_get_active_client_idx();
  if (active >= static_cast<int>(state_get_client_count())) {
    state_set_active_client(-1);
  }

  if (state_get_client_count() == 0) {
    audio_stop_playback();
    protocol_begin();
    state_set_active_client(-1);
    ui_update_training_info("", 0);
    ui_set_state(UI_IDLE);
  }

  sendJson(req, 200, "{\"ok\":true}");
}

static void handleClientsDelete(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  if (!LittleFS.begin()) {
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }

  audio_stop_playback();
  protocol_begin();
  state_set_active_client(-1);

  LittleFS.remove(kClientsFile);
  LittleFS.remove("/active.txt");
  purgeAllLogs();

  state_reload_clients();
  state_reload_active_index();

  ui_update_training_info("", 0);
  ui_set_state(UI_IDLE);

  sendJson(req, 200, "{\"ok\":true}");
}

// -----------------------------------------------------------------------------
// Generic API handlers
// -----------------------------------------------------------------------------


static int countMusicFilesOnSdCached() {
  if (g_music_scan_done) {
    return g_music_files_cached;
  }

  auto countInDir = [](const char* dirPath) -> int {
    File dir = SD.open(dirPath);
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      return -2;
    }
    int count = 0;
    File f = dir.openNextFile();
    while (f) {
      if (!f.isDirectory()) count++;
      f.close();
      f = dir.openNextFile();
    }
    dir.close();
    return count;
  };

  int count = countInDir("/musics");
  if (count == -2) count = countInDir("/music");
  if (count == -2) count = -1;

  g_music_files_cached = count;
  g_music_scan_done = true;
  Serial.printf("[WEB] Cached music files on SD: %d\n", g_music_files_cached);
  return g_music_files_cached;
}

static void handleSystemStatus(AsyncWebServerRequest* req) {
  DynamicJsonDocument doc(768);

  doc["firmware"] = AITGO_FIRMWARE_VERSION;
  doc["serial_number"] = String("AIT-GO-") + ensureSN().substring(3);

  WifiStatus wifiSt = wifi_get_status();
  JsonObject wifi = doc.createNestedObject("wifi");
  const bool apMode = wifiSt.connected && wifiSt.ssid.startsWith("AIT-GO-");
  wifi["mode"] = !wifi_is_enabled() ? "OFF" : (apMode ? "AP" : "STA");
  wifi["connected"] = wifiSt.connected;
  wifi["ip"] = wifiSt.ip;
  wifi["ssid"] = wifiSt.ssid;

  const bool hpInserted = audio_headphone_inserted();
  doc["headphone"] = hpInserted;
  doc["battery"] = M5.Power.getBatteryLevel();

  const int musicFiles = countMusicFilesOnSdCached();
  if (musicFiles < 0) {
    doc["music_status"] = "no_sd";
    doc["music_files"] = 0;
  } else if (musicFiles == 0) {
    doc["music_status"] = "empty";
    doc["music_files"] = 0;
  } else {
    doc["music_status"] = "ok";
    doc["music_files"] = musicFiles;
  }

  String calibStatus = "Nincs";
  CalibrationProfile activeProfile;
  if (state_calibration_get_active_profile(activeProfile)) {
    calibStatus = (activeProfile.valid && activeProfile.point_count > 0) ? "Kész" : "Folyamatban";
  }
  doc["calibration"] = calibStatus;

  JsonObject ota = doc.createNestedObject("ota");
  ota["state"] = "not_checked";
  ota["update_available"] = false;
  ota["available_version"] = "";

  const int activeIdx = state_get_active_client_idx();
  if (activeIdx >= 0) {
    doc["active_client_id"] = activeIdx;
    AitClient client;
    if (state_get_client(static_cast<size_t>(activeIdx), client)) {
      doc["active_client_name"] = client.name;
    }
  }

  String out;
  serializeJson(doc, out);
  sendJson(req, 200, out);
}


static void handleOptions(AsyncWebServerRequest* req) {
  auto* response = req->beginResponse(200);
  addCors(response);
  req->send(response);
}

static bool g_status_hp_cached = false;
static uint32_t g_status_hp_cached_ms = 0;
static bool g_status_calib_ready_cached = false;
static uint32_t g_status_calib_ready_cached_ms = 0;
static constexpr uint32_t kStatusHpCacheMs = 250;
static constexpr uint32_t kStatusCalibCacheMs = 500;

static void handleStatus(AsyncWebServerRequest* req) {
  DynamicJsonDocument doc(1024);

  doc["role"] = (g_role == NETWORK_ROLE_TRAINER)
                    ? "trainer"
                    : (g_role == NETWORK_ROLE_CLIENT ? "client" : "offline");

  const uint32_t now = millis();
  bool hpInserted = g_status_hp_cached;
  if ((now - g_status_hp_cached_ms) > kStatusHpCacheMs) {
    hpInserted = audio_headphone_inserted();
    g_status_hp_cached = hpInserted;
    g_status_hp_cached_ms = now;
  }
  doc["bt_connected"] = false;
  doc["hp_inserted"] = hpInserted;
  doc["hp_connected"] = hpInserted;
  doc["playing"] = audio_is_running();

  doc["dev_batt"] = M5.Power.getBatteryLevel();
  doc["dev_charging"] = M5.Power.isCharging();

    // Fejhallgató-kalibráció állapotát az AKTÍV profil alapján adjuk vissza.
  // Így a UI helyesen mutatja, hogy a kiválasztott fejhallgatóhoz van-e görbe.
  bool calibReadyForActiveProfile = g_status_calib_ready_cached;
  if ((now - g_status_calib_ready_cached_ms) > kStatusCalibCacheMs) {
    calibReadyForActiveProfile = false;
    CalibrationProfile activeProfile;
    if (state_calibration_get_active_profile(activeProfile)) {
      calibReadyForActiveProfile =
          activeProfile.valid && (activeProfile.point_count > 0);
    }
    g_status_calib_ready_cached = calibReadyForActiveProfile;
    g_status_calib_ready_cached_ms = now;
  }

  // A wired/bt mezőket is ehhez igazítjuk, hogy a frontend ne globális,
  // hanem aktív fejhallgató-specifikus állapotot lásson.
  doc["calib_wired"] = calibReadyForActiveProfile;
  doc["calib_bt"] = false;
  doc["calib_ready"] = calibReadyForActiveProfile;

  WifiStatus wifiSt = wifi_get_status();
  doc["ap_ssid"] = String("AIT-GO-") + ensureSN().substring(3);
  doc["fw_version"] = AITGO_FIRMWARE_VERSION;
  doc["mac"] = WiFi.macAddress();
  {
    String macNoColon = WiFi.macAddress();
    macNoColon.replace(":", "");
    doc["serial_number"] = String("AIT-GO-") + ensureSN().substring(3);
  }

  const int activeIdx = state_get_active_client_idx();
  doc["active_idx"] = activeIdx;

  if (activeIdx >= 0) {
    AitClient client;
    if (state_get_client(activeIdx, client)) {
      doc["active_name"] = client.name;
    }
  }

  String out;
  serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handleFiles(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  DynamicJsonDocument doc(8192);
  JsonArray files = doc.createNestedArray("files");

  if (SD.begin()) {
    listAudioFiles(files, "/musics");
    if (files.size() == 0) {
      listAudioFiles(files, "/music");
    }
  }

  String out;
  serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handlePlay(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  String path;
  if (req->hasParam("path")) {
    path = urlDecode(req->getParam("path")->value());
  }

  if (path.isEmpty()) {
    DynamicJsonDocument tmp(8192);
    JsonArray files = tmp.createNestedArray("files");

    if (SD.begin()) {
      listAudioFiles(files, "/musics");
      if (files.size() == 0) {
        listAudioFiles(files, "/music");
      }
    }

    if (files.size() > 0) {
      path = files[0].as<String>();
    }
  }

  if (path.isEmpty()) {
    sendJson(req, 404, "{\"error\":\"no_file\"}");
    return;
  }

  Serial.printf("[WEB] /api/play path=%s t=%lu\n", path.c_str(), millis());
  const bool ok = audio_start_playback(path.c_str());

  DynamicJsonDocument doc(256);
  doc["ok"] = ok;
  doc["path"] = path;
  if (!ok) {
    doc["error"] = "play_failed";
  }

  String out;
  serializeJson(doc, out);
  sendJson(req, ok ? 200 : 409, out);
}

static void handleStop(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  Serial.printf("[WEB] /api/stop t=%lu\n", millis());
  audio_stop_playback();
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleOutput(AsyncWebServerRequest* req,
                         uint8_t* data,
                         size_t len,
                         size_t index,
                         size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  const int percent = doc["percent"] | -1;
  if (percent >= 0 && percent <= 100) {
    Serial.printf("[WEB] /api/output percent=%d t=%lu\n", percent, millis());
    audio_set_volume_percent(static_cast<uint8_t>(percent));
  }

  DynamicJsonDocument resp(256);
  resp["ok"] = true;
  resp["output"] = static_cast<int>(audio_get_output_type());
  if (percent >= 0 && percent <= 100) {
    resp["percent"] = percent;
  }

  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}

// -----------------------------------------------------------------------------
// Calibration handlers
// -----------------------------------------------------------------------------

static void handleCalibGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  if (!LittleFS.begin()) {
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }

  // 1) Elsőként az aktív fejhallgató-profilhoz tartozó görbét adjuk vissza
  CalibrationProfile activeProfile;
  if (state_calibration_get_active_profile(activeProfile)) {
    DynamicJsonDocument doc(4096);
    JsonArray arr = doc.to<JsonArray>();

    for (int i = 0; i < activeProfile.point_count; ++i) {
      JsonObject p = arr.createNestedObject();
      p["db"] = activeProfile.points[i].db;
      p["percent"] = activeProfile.points[i].percent;
    }

    String out;
    serializeJson(arr, out);

    Serial.printf("[CALIB] GET active profile %s -> %d point(s)\n",
                  activeProfile.unit_id.c_str(),
                  activeProfile.point_count);

    sendJson(req, 200, out);
    return;
  }

  // 2) Legacy fallback: ha nincs aktív profil, marad a régi működés
  const char* calibFile = getCalibFileForCurrentOutput();
  File file = LittleFS.open(calibFile, "r");
  if (!file) {
    Serial.printf("[CALIB] GET legacy file %s -> empty\n", calibFile);
    sendJson(req, 200, "[]");
    return;
  }

  String body = file.readString();
  file.close();

  Serial.printf("[CALIB] GET legacy file %s -> %u byte(s)\n",
                calibFile,
                static_cast<unsigned>(body.length()));

  sendJson(req, 200, body);
}

static void handleCalibPost(AsyncWebServerRequest* req,
                            uint8_t* data,
                            size_t len,
                            size_t index,
                            size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  DynamicJsonDocument doc(4096);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok || !doc.is<JsonArray>()) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  CalibrationProfile activeProfile;
  bool hasActiveProfile = state_calibration_get_active_profile(activeProfile);

  Serial.printf("[CALIB] active profile available -> %s\n", hasActiveProfile ? "YES" : "NO");
  if (hasActiveProfile) {
    Serial.printf("[CALIB] active profile id = %s\n", activeProfile.unit_id.c_str());
  }

  if (hasActiveProfile) {
    JsonArray arr = doc.as<JsonArray>();

    activeProfile.point_count = 0;
    activeProfile.valid = false;

    for (JsonVariant v : arr) {
      if (!v.is<JsonObject>()) {
        continue;
      }

      const float db = v["db"] | NAN;
      float pc = v["percent"] | NAN;
      if (!isfinite(db) || !isfinite(pc)) {
        continue;
      }

      if (activeProfile.point_count >= static_cast<int>(sizeof(activeProfile.points) / sizeof(activeProfile.points[0]))) {
        break;
      }

      if (pc < 0.0f) pc = 0.0f;
      if (pc > 100.0f) pc = 100.0f;

      activeProfile.points[activeProfile.point_count].db = db;
      activeProfile.points[activeProfile.point_count].percent = pc;
      ++activeProfile.point_count;
    }

    if (activeProfile.point_count > 0) {
      std::sort(
          activeProfile.points,
          activeProfile.points + activeProfile.point_count,
          [](const CalibrationPoint& a, const CalibrationPoint& b) { return a.db < b.db; });
      activeProfile.valid = true;
    } else {
      activeProfile.valid = false;
    }

    const time_t nowEpoch = time(nullptr);
    if (activeProfile.created_at <= 0) {
      activeProfile.created_at = nowEpoch;
    }
    activeProfile.updated_at = nowEpoch;

    bool save_ok = state_calibration_save_profile(activeProfile);
    Serial.printf("[CALIB] save active profile %s -> %s\n",
                  activeProfile.unit_id.c_str(),
                  save_ok ? "OK" : "FAIL");

    if (!save_ok) {
      sendJson(req, 500, "{\"error\":\"save_failed\"}");
      return;
    }

    g_calib_wired_exists = true;
    g_calib_bt_exists = false;
    state_calibration_invalidate();

    Serial.printf("[CALIB] Calibration saved to active profile %s, %u bytes.\n",
                  activeProfile.unit_id.c_str(),
                  static_cast<unsigned>(buf.data.length()));

    DynamicJsonDocument resp(256);
    resp["ok"] = true;
    resp["mode"] = "profile";
    resp["unit_id"] = activeProfile.unit_id;

    String out;
    serializeJson(resp, out);
    sendJson(req, 200, out);
    return;
  }

  // Legacy fallback: keep the old single-file calibration path when no active profile exists.
  if (!LittleFS.begin()) {
    Serial.println("[CALIB] LittleFS.begin() FAIL");
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }

  const char* calibFile = getCalibFileForCurrentOutput();
  Serial.printf("[CALIB] Saving calibration to %s ...\n", calibFile);

  File writeFile = LittleFS.open(calibFile, "w");
  if (!writeFile) {
    Serial.println("[CALIB] open() for write FAILED");
    sendJson(req, 500, "{\"error\":\"open\"}");
    return;
  }

  writeFile.print(buf.data);
  writeFile.close();

  Serial.printf("[CALIB] Calibration saved to %s, %u bytes.\n",
                calibFile,
                static_cast<unsigned>(buf.data.length()));

  if (String(calibFile) == "/calibration.json") {
    g_calib_wired_exists = true;
    g_calib_bt_exists = false;
    state_calibration_invalidate();
  }

  sendJson(req, 200, "{\"ok\":true,\"mode\":\"legacy\"}");
}

static void handleCalibStart(AsyncWebServerRequest* req,
                             uint8_t* data,
                             size_t len,
                             size_t index,
                             size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  static constexpr const char* kDefaultFile = "/whitenoise/white_noise_5min.wav";

  DynamicJsonDocument doc(256);
  const bool hasValidJson =
      buf.data.length() &&
      deserializeJson(doc, buf.data) == DeserializationError::Ok;

  const char* file = hasValidJson ? (doc["file"] | kDefaultFile) : kDefaultFile;
  Serial.printf("[WEB] /api/calibration/start file=%s t=%lu\n", file, millis());
  const bool ok = audio_start_playback(file);

  String out =
      String("{\"ok\":") + (ok ? "true" : "false") + ",\"file\":\"" + String(file) + "\"}";
  sendJson(req, ok ? 200 : 409, out);
}

static void handleCalibStop(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  audio_stop_playback();
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleCalibVolume(AsyncWebServerRequest* req,
                              uint8_t* data,
                              size_t len,
                              size_t index,
                              size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  const int percent = doc["percent"] | -1;
  if (percent < 0 || percent > 100) {
    sendJson(req, 400, "{\"error\":\"bad_percent\"}");
    return;
  }

  Serial.printf("[WEB] /api/calibration/volume percent=%d t=%lu\n", percent, millis());
  audio_set_volume_percent(static_cast<uint8_t>(percent));

  const String out = String("{\"ok\":true,\"percent\":") + String(percent) + "}";
  sendJson(req, 200, out);
}


// -----------------------------------------------------------------------------
// Calibration profile handlers
// -----------------------------------------------------------------------------

static void handleCalibProfilesGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  CalibrationIndex index;
  state_calibration_index_load(index);

  DynamicJsonDocument doc(4096);
  doc["ok"] = true;
  doc["active_unit_id"] = index.active_unit_id;

  JsonArray arr = doc.createNestedArray("profiles");
  for (int i = 0; i < index.profile_count; ++i) {
    const CalibrationProfileMeta& meta = index.profiles[i];
    JsonObject o = arr.createNestedObject();
    o["unit_id"] = meta.unit_id;
    o["brand"] = meta.brand;
    o["model"] = meta.model;
    o["updated_at"] = static_cast<long long>(meta.updated_at);
  }

  String out;
  serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handleCalibActiveProfileGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) {
    return;
  }

  CalibrationProfile profile;
  if (!state_calibration_get_active_profile(profile)) {
    sendJson(req, 404, "{\"error\":\"no_active_profile\"}");
    return;
  }

  DynamicJsonDocument doc(4096);
  doc["ok"] = true;
  doc["unit_id"] = profile.unit_id;
  doc["brand"] = profile.brand;
  doc["model"] = profile.model;
  doc["notes"] = profile.notes;
  doc["created_at"] = static_cast<long long>(profile.created_at);
  doc["updated_at"] = static_cast<long long>(profile.updated_at);

  JsonArray curve = doc.createNestedArray("curve");
  for (int i = 0; i < profile.point_count; ++i) {
    JsonObject p = curve.createNestedObject();
    p["db"] = profile.points[i].db;
    p["percent"] = profile.points[i].percent;
  }

  String out;
  serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handleCalibProfileSelect(AsyncWebServerRequest* req,
                                     uint8_t* data,
                                     size_t len,
                                     size_t index,
                                     size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  const String unit_id = doc["unit_id"] | "";
  if (unit_id.length() <= 0) {
    sendJson(req, 400, "{\"error\":\"missing_unit_id\"}");
    return;
  }

  if (!state_calibration_set_active_profile(unit_id)) {
    sendJson(req, 404, "{\"error\":\"profile_not_found\"}");
    return;
  }

  DynamicJsonDocument resp(256);
  resp["ok"] = true;
  resp["unit_id"] = unit_id;

  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}

static void handleCalibProfileCreate(AsyncWebServerRequest* req,
                                     uint8_t* data,
                                     size_t len,
                                     size_t index,
                                     size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  Serial.printf("[CALIB_PROFILE] chunk len=%u index=%u total=%u\n",
                static_cast<unsigned>(len),
                static_cast<unsigned>(index),
                static_cast<unsigned>(total));
  Serial.println("[CALIB_PROFILE] RAW BODY START");
  Serial.println(buf.data);
  Serial.println("[CALIB_PROFILE] RAW BODY END");

  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  CalibrationProfile profile;
  profile.unit_id = doc["unit_id"] | "";
  profile.brand = doc["brand"] | "";
  profile.model = doc["model"] | "";
  profile.notes = doc["notes"] | "";
  profile.schema_version = 1;
  profile.point_count = 0;
  profile.valid = false;

  if (profile.unit_id.length() <= 0) {
    sendJson(req, 400, "{\"error\":\"missing_unit_id\"}");
    return;
  }

  const time_t nowEpoch = time(nullptr);
  profile.created_at = nowEpoch;
  profile.updated_at = nowEpoch;

  if (!state_calibration_save_profile(profile)) {
    sendJson(req, 500, "{\"error\":\"save_failed\"}");
    return;
  }

  if (!state_calibration_set_active_profile(profile.unit_id)) {
    sendJson(req, 500, "{\"error\":\"activate_failed\"}");
    return;
  }

  DynamicJsonDocument resp(256);
  resp["ok"] = true;
  resp["unit_id"] = profile.unit_id;
  resp["brand"] = profile.brand;
  resp["model"] = profile.model;

  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}

// -----------------------------------------------------------------------------
// Therapy session activation
// -----------------------------------------------------------------------------

// POST /api/session/start
// Optional JSON body:
// {
//   "client_id": "C1",
//   "block": 1,
//   "file": "/musics/xyz.wav",
//   "percent": 50
// }
static void handleSessionStart(AsyncWebServerRequest* req,
                               uint8_t* data,
                               size_t len,
                               size_t index,
                               size_t total) {
  if (!ensureTrainer(req)) {
    return;
  }

  static BodyBuf buf;
  if (index == 0) {
    buf.reset();
  }
  buf.append(data, len);

  if (index + len != total) {
    return;
  }

  DynamicJsonDocument doc(512);
  if (buf.data.length()) {
    if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
      sendJson(req, 400, "{\"error\":\"bad_json\"}");
      return;
    }
  }

  String clientId = doc["client_id"].as<String>();
  int clientIdx = -1;

  if (clientId.length() > 0) {
    clientIdx = state_find_client_index_by_id(clientId);
  } else {
    clientIdx = state_get_active_client_idx();
  }

  AitClient client;
  if (clientIdx < 0 || !state_get_client(static_cast<size_t>(clientIdx), client)) {
    sendJson(req, 404, "{\"error\":\"no_client\"}");
    return;
  }

  client.active = true;
  state_add_or_update_client(client);
  state_set_active_client(clientIdx);

  TrainingLog log;
  state_load_training_log(client.id, log);

  int blockReq = doc["block"] | 0;
  uint8_t blockNo = 1;

  if (blockReq >= 1 && blockReq <= 20) {
    blockNo = static_cast<uint8_t>(blockReq);
  } else {
    if (log.last_completed_block >= 1 && log.last_completed_block < 20) {
      blockNo = static_cast<uint8_t>(log.last_completed_block + 1);
    } else if (log.last_completed_block >= 20) {
      blockNo = 20;
    }
  }

  uint8_t blockIndex = blockNo - 1;
  if (blockIndex > 19) {
    blockIndex = 19;
  }

  const Session& session = client.sessions[blockIndex];

  bool filters[6];
  for (int i = 0; i < 6; ++i) {
    filters[i] = session.f[i];
  }
  audio_set_notch_filters(filters);

  const int percent = doc["percent"] | -1;
  const int percentL = doc["percentL"] | -1;
  const int percentR = doc["percentR"] | -1;

  if (percentL >= 0 && percentL <= 100 && percentR >= 0 && percentR <= 100) {
    audio_set_volume_lr_percent(static_cast<uint8_t>(percentL),
                                static_cast<uint8_t>(percentR));
    Serial.printf("[WEB] session_start: client=%s block=%u percentLR=%d/%d\n",
                  client.id.c_str(),
                  static_cast<unsigned>(blockNo),
                  percentL,
                  percentR);
  } else if (percent >= 0 && percent <= 100) {
    audio_set_volume_lr_percent(static_cast<uint8_t>(percent),
                                static_cast<uint8_t>(percent));
    Serial.printf("[WEB] session_start: client=%s block=%u percent=%d (legacy)\n",
                  client.id.c_str(),
                  static_cast<unsigned>(blockNo),
                  percent);
  } else {
    const float offsetDb = static_cast<float>(log.volume_offset_db_x10) / 10.0f;
    const float dbL = session.vl + offsetDb;
    const float dbR = session.vr + offsetDb;

    float pLf = state_db_to_percent(dbL);
    float pRf = state_db_to_percent(dbR);

    if (!isfinite(pLf)) pLf = 0.0f;
    if (!isfinite(pRf)) pRf = 0.0f;

    int pL = static_cast<int>(lroundf(pLf));
    int pR = static_cast<int>(lroundf(pRf));

    if (pL < 0) pL = 0;
    if (pL > 100) pL = 100;
    if (pR < 0) pR = 0;
    if (pR > 100) pR = 100;

    audio_set_volume_lr_percent(static_cast<uint8_t>(pL), static_cast<uint8_t>(pR));

    Serial.printf(
        "[WEB] session_start: client=%s block=%u plan dB L=%.1f R=%.1f (off=%.1f) -> %% L=%d R=%d\n",
        client.id.c_str(),
        static_cast<unsigned>(blockNo),
        session.vl,
        session.vr,
        offsetDb,
        pL,
        pR);
  }

  String file = doc["file"] | "";
  if (file.isEmpty()) {
    file = "/whitenoise/white_noise_5min.wav";
  }

  // Activation from the web UI must not auto-start playback. The device enters
  // READY state and the client starts the session locally on the touchscreen.
  ui_update_training_info("", 0);
  ui_set_state(UI_BOOTING);
  ui_set_state(UI_TRAINING);

  DynamicJsonDocument resp(512);
  resp["ok"] = true;
  resp["client_id"] = client.id;
  resp["client_name"] = client.name;
  resp["client_index"] = clientIdx;
  resp["block"] = blockNo;
  resp["file"] = file;
  resp["percent"] = percent;

  JsonArray notchArr = resp.createNestedArray("notch");
  for (int i = 0; i < 6; ++i) {
    notchArr.add(filters[i]);
  }

  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

void web_begin(AsyncWebServer* server) {
  g_srv = server;

  // Scan SD music files once at web startup. Repeated scans from the polling
  // endpoint can stall async_tcp and trip the watchdog.
  countMusicFilesOnSdCached();

  g_srv->on("/api/*", HTTP_OPTIONS, handleOptions);
  g_srv->on("/api/status", HTTP_GET, handleStatus);
  g_srv->on("/api/system/status", HTTP_GET, handleSystemStatus);

  g_srv->on("/api/clients", HTTP_GET, handleClientsGet);
  g_srv->on("/api/clients",
            HTTP_POST,
            [](AsyncWebServerRequest* req) {},
            nullptr,
            handleClientsPost);
  g_srv->on("/api/clients", HTTP_DELETE, handleClientsDelete);

  g_srv->on("/api/files", HTTP_GET, handleFiles);
  g_srv->on("/api/play", HTTP_GET, handlePlay);
  g_srv->on("/api/stop", HTTP_GET, handleStop);

  g_srv->on("/api/output",
            HTTP_POST,
            [](AsyncWebServerRequest* req) {},
            nullptr,
            handleOutput);

g_srv->on("/api/calibration/profiles", HTTP_GET, handleCalibProfilesGet);
g_srv->on("/api/calibration/profile/active", HTTP_GET, handleCalibActiveProfileGet);
g_srv->on("/api/calibration/profile/select",
          HTTP_POST,
          [](AsyncWebServerRequest* req) {},
          nullptr,
          handleCalibProfileSelect);
g_srv->on("/api/calibration/profile",
          HTTP_POST,
          [](AsyncWebServerRequest* req) {},
          nullptr,
          handleCalibProfileCreate);
  g_srv->on("/api/calibration", HTTP_GET, handleCalibGet);
  g_srv->on("/api/calibration",
            HTTP_POST,
            [](AsyncWebServerRequest* req) {},
            nullptr,
            handleCalibPost);
  g_srv->on("/api/calibration/start",
            HTTP_POST,
            [](AsyncWebServerRequest* req) {},
            nullptr,
            handleCalibStart);
  g_srv->on("/api/calibration/stop", HTTP_POST, handleCalibStop);
  g_srv->on("/api/calibration/volume",
            HTTP_POST,
            [](AsyncWebServerRequest* req) {},
            nullptr,
            handleCalibVolume);

  g_srv->on("/api/session/start",
            HTTP_POST,
            [](AsyncWebServerRequest* req) {},
            nullptr,
            handleSessionStart);

  g_srv->on("/api/presence/ping",
            HTTP_GET,
            [](AsyncWebServerRequest* req) { sendJson(req, 200, "{\"ok\":true}"); });
  g_srv->on("/api/presence/ping",
            HTTP_POST,
            [](AsyncWebServerRequest* req) { sendJson(req, 200, "{\"ok\":true}"); });
  g_srv->on("/api/presence/leave",
            HTTP_POST,
            [](AsyncWebServerRequest* req) { sendJson(req, 200, "{\"ok\":true}"); });

  if (LittleFS.begin()) {
    g_calib_wired_exists = LittleFS.exists("/calibration.json");
    g_calib_bt_exists = false;

    g_srv->serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  }

  g_srv->begin();
  Serial.println("[WEB] Web server started.");
}

void web_set_role(NetworkRole role) {
  g_role = role;
}

void web_loop() {
  // No periodic web task at the moment.
}
