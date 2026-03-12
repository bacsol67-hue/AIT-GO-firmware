// web.cpp
#include "web.h"
#include "runtime_state.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <math.h>
#include <vector>
#include <SD.h>
#include <ESPAsyncWebServer.h>
#include <M5Unified.h>
#include "wifi_manager.h"
#include "audio.h"
#include "ui.h"
#include "state.h"
#include "protocol.h" 

// -------------------------------------------------------------------
// Állapot
// -------------------------------------------------------------------
static AsyncWebServer* g_srv  = nullptr;
static NetworkRole     g_role = NETWORK_ROLE_OFFLINE;

#ifndef AITGO_FIRMWARE_VERSION
#define AITGO_FIRMWARE_VERSION "unknown"
#endif

static const char*     CLIENTS_FILE = "/clients.json";
static const char*     kLogDir      = "/logs";
// Kalibrációs fájlok létezésének cache-e, hogy ne kelljen
// minden /api/status hívásnál LittleFS-t piszkálni.
static bool g_calib_wired_exists = false;
static bool g_calib_bt_exists    = false;
// SD zenefájl lista cache – egyszer töltjük be bootkor, nem az async handler-ben
static std::vector<String> g_audio_files_cache;
static bool g_audio_files_cached = false;

// -------------------------------------------------------------------
// Logs / kliensváltás segédek
// -------------------------------------------------------------------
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
  AitClient c;
  size_t n = state_get_client_count();
  sigs.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    if (state_get_client(i, c)) {
      ClientSig s;
      s.id = c.id;
      s.name = c.name;
      s.dob = c.dob;
      sigs.push_back(s);
    }
  }
}

static const ClientSig* findSigById(const std::vector<ClientSig>& sigs, const String& id) {
  for (const auto& s : sigs) {
    if (s.id == id) return &s;
  }
  return nullptr;
}

// Ha egy kliens ID újra felhasználásra kerül, de a DOB eltér,
// akkor nagy valószínűséggel új személyről van szó -> töröljük a korábbi logot.
static void purgeReusedIdLogsIfDobChanged(const std::vector<ClientSig>& oldSigs,
                                         const std::vector<ClientSig>& newSigs) {
  for (const auto& ns : newSigs) {
    const ClientSig* os = findSigById(oldSigs, ns.id);
    if (!os) continue;
    if (os->dob.length() && ns.dob.length() && os->dob != ns.dob) {
      String p = logPathForId(ns.id);
      if (LittleFS.exists(p)) {
        LittleFS.remove(p);
      }
    }
  }
}

static void collectClientIds(std::vector<String>& ids) {
  ids.clear();
  AitClient c;
  size_t n = state_get_client_count();
  ids.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    if (state_get_client(i, c)) {
      ids.push_back(c.id);
    }
  }
}

static bool idInList(const std::vector<String>& ids, const String& id) {
  for (const auto& x : ids) {
    if (x == id) return true;
  }
  return false;
}

// /logs/* törlése (tréning progress / klienshez kötött naplók)
static void purgeAllLogs() {
  if (!LittleFS.exists(kLogDir)) return;
  File root = LittleFS.open(kLogDir);
  if (!root) return;

  File f = root.openNextFile();
  while (f) {
    const bool isDir = f.isDirectory();
    String p = f.name();
    f.close();

    // Csak fájlokat törlünk, könyvtárat nem (különben "remove(): bad arguments" lehet)
    if (!isDir && p.length()) {
      LittleFS.remove(p);
    }
    f = root.openNextFile();
  }
  root.close();
}

// Törli azokat a logokat, amelyek az új klienslistában már nem szerepelnek
static void purgeOrphanLogs(const std::vector<String>& oldIds, const std::vector<String>& newIds) {
  for (const auto& oid : oldIds) {
    if (!idInList(newIds, oid)) {
      String p = logPathForId(oid);
      if (LittleFS.exists(p)) {
        LittleFS.remove(p);
      }
    }
  }
}


// -------------------------------------------------------------------
// Segédek
// -------------------------------------------------------------------
static inline void addCors(AsyncWebServerResponse* resp) {
  resp->addHeader("Access-Control-Allow-Origin", "*");
  resp->addHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  resp->addHeader("Access-Control-Allow-Headers", "*");
}

static void sendJson(AsyncWebServerRequest* req, int code, const String& body) {
  auto* r = req->beginResponse(code, "application/json", body);
  addCors(r);
  req->send(r);
}

static String urlDecode(const String& in) {
  String out; out.reserve(in.length());
  for (size_t i = 0; i < in.length(); ++i) {
    char c = in[i];
    if (c == '%' && i + 2 < in.length()) {
      auto hex = [](char ch)->int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return 0;
      };
      char h = (char)((hex(in[i+1]) << 4) | hex(in[i+2]));
      out += h; i += 2;
    } else if (c == '+') {
      out += ' ';
    } else {
      out += c;
    }
  }
  return out;
}

static bool ensureTrainer(AsyncWebServerRequest* req) {
  if (g_role == NETWORK_ROLE_CLIENT) {
    sendJson(req, 403, "{\"error\":\"forbidden\"}");
    return false;
  }
  return true;
}

static bool endsWithAudio(const String& name) {
  String n = name; n.toLowerCase();
  return n.endsWith(".wav") || n.endsWith(".mp3") || n.endsWith(".m4a");
}

// SD fájlok rekurzív gyűjtése belső vektorba (bootkor hívjuk, nem async context-ben)
static void collectAudioFilesInternal(std::vector<String>& out, const String& base) {
  File root = SD.open(base);
  if (!root || !root.isDirectory()) return;
  File f = root.openNextFile();
  while (f) {
    String nm = f.name();
    if (f.isDirectory()) {
      String sub = nm.startsWith("/") ? nm : (String(base) + "/" + nm);
      collectAudioFilesInternal(out, sub);
    } else {
      String full = nm.startsWith("/") ? nm : (String(base) + "/" + nm);
      if (endsWithAudio(full)) out.push_back(full);
    }
    f = root.openNextFile();
  }
}

void web_refresh_audio_cache() {
  g_audio_files_cache.clear();
  collectAudioFilesInternal(g_audio_files_cache, "/musics");
  if (g_audio_files_cache.empty()) collectAudioFilesInternal(g_audio_files_cache, "/music");
  g_audio_files_cached = true;
  Serial.printf("[WEB] Audio cache: %d fajl betoltve\n", (int)g_audio_files_cache.size());
}

static void listAudioFiles(JsonArray out, const String& base) {
  File root = SD.open(base);
  if (!root || !root.isDirectory()) return;
  File f = root.openNextFile();
  while (f) {
    String nm = f.name();
    if (f.isDirectory()) {
      String sub = nm.startsWith("/") ? nm : (String(base) + "/" + nm);
      listAudioFiles(out, sub);
    } else {
      String full = nm.startsWith("/") ? nm : (String(base) + "/" + nm);
      if (endsWithAudio(full)) out.add(full);
    }
    f = root.openNextFile();
  }
}

// POST body gyűjtés helper (JSON-hoz)
struct BodyBuf {
  String data;
  void reset(){ data = ""; }
  void append(const uint8_t* d, size_t len){ data.concat((const char*)d, len); }
};

static const char* getCalibFileForCurrentOutput() {
  // V3: csak vezetékes jack, egységes kalibrációs fájl
  return "/calibration.json";
}

// -------------------------------------------------------------------
// Kliensek (terapeuta adatbázis) - LittleFS-en tárolva
// -------------------------------------------------------------------

static void handleClientsGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  File f = LittleFS.open(CLIENTS_FILE, "r");
  if (!f) {
    // Nincs még fájl -> üres lista
    sendJson(req, 200, "[]");
    return;
  }

  String body = f.readString();
  f.close();
  if (!body.length()) body = "[]";

  sendJson(req, 200, body);
}

static void handleClientsPost(AsyncWebServerRequest* req,
                              uint8_t* data, size_t len,
                              size_t index, size_t total) {
  if (!ensureTrainer(req)) return;

  static File wf;
  static std::vector<String> prevIds;
  static std::vector<ClientSig> prevSigs;

  if (index == 0) {
    // Snapshot: korábbi kliens adatok (árva logok + ID újrafelhasználás eset)
    collectClientSigs(prevSigs);
    collectClientIds(prevIds);

    wf = LittleFS.open(CLIENTS_FILE, "w");
    if (!wf) {
      sendJson(req, 500, "{\"error\":\"open\"}");
      return;
    }
  }

  if (!wf) {
    sendJson(req, 500, "{\"error\":\"open\"}");
    return;
  }

  // A bejövő JSON chunkot EGYSZER írjuk ki
  wf.write(data, len);

  if (index + len == total) {
    wf.close();

    // RAM-ban is frissítjük a klienslistát, hogy azonnal látszódjon
    state_reload_clients();

    // Új kliens ID-k / aláírások, majd log cleanup
    std::vector<String> newIds;
    std::vector<ClientSig> newSigs;
    collectClientIds(newIds);
    collectClientSigs(newSigs);

    purgeOrphanLogs(prevIds, newIds);
    purgeReusedIdLogsIfDobChanged(prevSigs, newSigs);

    // Aktív kliens index sanity: ha túlmutat az új listán, legyen -1
    int active = state_get_active_client_idx();
    if (active >= (int)state_get_client_count()) {
      state_set_active_client(-1);
    }

    // Ha üres klienslista jött fel → session stop + UI Idle
    if (state_get_client_count() == 0) {
      audio_stop_playback();
      // If a block is currently playing, stop it and return to READY state.
      audio_stop_playback();
      protocol_begin();
      state_set_active_client(-1);
      ui_update_training_info("", 0);
      ui_request_state(UI_IDLE);
    }

    sendJson(req, 200, "{\"ok\":true}");
  }
}

static void handleClientsDelete(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  // Futó session / audio azonnal álljon le
  audio_stop_playback();
  protocol_begin();

  // RAM + fájl állapot: nincs aktív kliens
  state_set_active_client(-1);

  // Kliens adatbázis törlése
  LittleFS.remove(CLIENTS_FILE);

  // Aktív kliens index fájl törlése (biztos wipe)
  LittleFS.remove("/active.txt");

  // Tréning logok törlése, hogy új kliensnél 1/20-ról induljon
  purgeAllLogs();

  // RAM frissítés
  state_reload_clients();
  state_reload_active_index();

  // UI visszaállítása IDLE-re
  ui_update_training_info("", 0);
  ui_request_state(UI_IDLE);

  sendJson(req, 200, "{\"ok\":true}");
}


// -------------------------------------------------------------------
// Végpontok
// -------------------------------------------------------------------
static void handleOptions(AsyncWebServerRequest* req) {
  auto* r = req->beginResponse(200);
  addCors(r);
  req->send(r);
}


// --- Device info helpers (FW/SN/MAC) ---
static String web_make_sn() {
  uint64_t efuse = ESP.getEfuseMac();
  uint32_t sn32 = (uint32_t)(efuse & 0xFFFFFFFFULL);
  char buf[12];
  snprintf(buf, sizeof(buf), "%08X", (unsigned)sn32);
  return String(buf);
}

static String web_make_mac() {
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(buf);
}

// Build date in yyyymmdd (same logic as UI boot screen)
static String web_build_yyyymmdd() {
  const char* d = __DATE__;
  if (!d || strlen(d) < 11) return String("00000000");
  char mon[4] = { d[0], d[1], d[2], 0 };
  int day  = atoi(d + 4);
  int year = atoi(d + 7);
  int m = 0;
  if (!strcmp(mon, "Jan")) m = 1;
  else if (!strcmp(mon, "Feb")) m = 2;
  else if (!strcmp(mon, "Mar")) m = 3;
  else if (!strcmp(mon, "Apr")) m = 4;
  else if (!strcmp(mon, "May")) m = 5;
  else if (!strcmp(mon, "Jun")) m = 6;
  else if (!strcmp(mon, "Jul")) m = 7;
  else if (!strcmp(mon, "Aug")) m = 8;
  else if (!strcmp(mon, "Sep")) m = 9;
  else if (!strcmp(mon, "Oct")) m = 10;
  else if (!strcmp(mon, "Nov")) m = 11;
  else if (!strcmp(mon, "Dec")) m = 12;
  char out[32];
  // Fordítás ideje is benne: YYYYMMDD-HHMMSS formátumban
  const char* t = __TIME__;  // "HH:MM:SS"
  char hhmm[7] = "000000";
  if (t && strlen(t) >= 8) {
    hhmm[0] = t[0]; hhmm[1] = t[1];  // HH
    hhmm[2] = t[3]; hhmm[3] = t[4];  // MM
    hhmm[4] = t[6]; hhmm[5] = t[7];  // SS
  }
  snprintf(out, sizeof(out), "%04d%02d%02d-%s", year, m, day, hhmm);
  return String(out);
}
static void handleStatus(AsyncWebServerRequest* req) {
  DynamicJsonDocument doc(1024);

  // Hálózati szerep (runtime_state-ből)
  WifiStatus ws;
  rt_get_wifi(&ws);
  doc["role"] = (ws.role == NETWORK_ROLE_TRAINER) ? "trainer"
                : (ws.role == NETWORK_ROLE_CLIENT ? "client" : "offline");

  // Aktív kliens (state-ből; web UI play ikon + ETA miatt)
  int activeIdx = state_get_active_client_idx();
  doc["active_idx"] = activeIdx;
  if (activeIdx >= 0) {
    AitClient ac;
    if (state_get_client((size_t)activeIdx, ac)) {
      doc["active_client_id"] = String(ac.id);
      doc["active_client_name"] = ac.name;
    }
  } else {
    doc["active_client_id"] = "";
    doc["active_client_name"] = "";
  }



  // Device identifiers
  doc["fw"]    = AITGO_FIRMWARE_VERSION;
  doc["build"] = web_build_yyyymmdd();
  doc["sn"]    = web_make_sn();
  doc["mac"]   = web_make_mac();
  // Fejhallgató / audió állapot (runtime_state-ből; web oldalon ne I2C-zgessünk)
  RuntimeAudioState as;
  rt_get_audio(&as);
  doc["bt_connected"] = false;
  doc["hp_inserted"]  = as.headphone_inserted;
  doc["hp_connected"] = as.headphone_inserted;
  doc["playing"]      = as.running;

  // Eszköz akkumulátor
  int  devLevel    = -1;
  bool devCharging = false;
  devLevel    = M5.Power.getBatteryLevel();
  devCharging = M5.Power.isCharging();
  doc["dev_batt"]     = devLevel;
  doc["dev_charging"] = devCharging;

  // --- KALIBRÁCIÓS FÁJLOK LÉTE ---
  doc["calib_wired"] = g_calib_wired_exists;
  doc["calib_bt"]    = false;
  // state_calibration_ready() betölti a görbét ha még nem volt betöltve,
  // és ellenőrzi hogy érvényes pontok vannak-e benne.
  doc["calib_ready"] = state_calibration_ready();

  String out;
  serializeJson(doc, out);
  sendJson(req, 200, out);
}


static void handleDeviceInfo(AsyncWebServerRequest* req) {
  DynamicJsonDocument doc(256);
  doc["fw"]    = AITGO_FIRMWARE_VERSION;
  doc["build"] = web_build_yyyymmdd();
  doc["sn"]    = web_make_sn();
  doc["mac"]   = web_make_mac();
  String out; serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handleFiles(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  DynamicJsonDocument doc(8192);
  JsonArray arr = doc.createNestedArray("files");

  // Zene könyvtár(ak)
  if (SD.begin()) {
    listAudioFiles(arr, "/musics");
    if (arr.size() == 0) listAudioFiles(arr, "/music");
  }

  String out; serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handlePlay(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  Serial.printf("[WEB] GET /api/play path=%s\n", req->hasParam("path") ? req->getParam("path")->value().c_str() : "(none)");

  String path;
  if (req->hasParam("path")) path = urlDecode(req->getParam("path")->value());

  if (path.isEmpty()) {
    // Ha nincs megadva, első fájl a listából
    // Cache-ből az első fájl – NEM blokkoló SD olvasás
    if (!g_audio_files_cached) web_refresh_audio_cache();
    if (!g_audio_files_cache.empty()) path = g_audio_files_cache[0];
  }

  if (path.isEmpty()) {
    sendJson(req, 404, "{\"error\":\"no_file\"}");
    return;
  }

  // Modul bekapcsolása ha szükséges (teszt lejátszás: protocol nem kapcsolja be)
  audio_module_power_up();

  bool ok = audio_start_playback(path.c_str());
  DynamicJsonDocument doc(256);
  doc["ok"]   = ok;
  doc["path"] = path;
  if (!ok) doc["error"] = "play_failed";
  String out; serializeJson(doc, out);
  sendJson(req, ok ? 200 : 409, out);
}


// --- NEW API: active client toggle (web UI <-> device) -----------------------
// NOTE: state.h-ben már megvan a kereső: state_find_client_index_by_id()

static void send_json_ok_active(AsyncWebServerRequest* request) {
  StaticJsonDocument<256> doc;
  int activeIdx = state_get_active_client_idx();
  String activeId;
  if (activeIdx >= 0) {
    AitClient c;
    if (state_get_client((size_t)activeIdx, c)) {
      activeId = c.id;
    }
  }
  doc["ok"] = true;
  doc["active_idx"] = activeIdx;
  doc["active_client_id"] = activeId;
  String out;
  serializeJson(doc, out);
  request->send(200, "application/json", out);
}

static void handleActiveSet(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, data, len);
  if (err || !doc.containsKey("client_id")) {
    request->send(400, "application/json", "{\"ok\":false,\"err\":\"bad_json\"}");
    return;
  }
  String id = doc["client_id"].as<String>();
  int idx = state_find_client_index_by_id(id);
  if (idx < 0) {
    request->send(404, "application/json", "{\"ok\":false,\"err\":\"not_found\"}");
    return;
  }

  // Set active flags (persist in clients.json)
  const size_t n = state_get_client_count();
  for (size_t i = 0; i < n; ++i) {
    AitClient c;
    if (!state_get_client(i, c)) continue;
    c.active = ((int)i == idx);
    state_add_or_update_client(c);
  }

  state_set_active_client(idx);

  // Record activation timestamp in the client's log (only once).
  // Used by the web UI to compute the expected finish date (10-day training).
  {
    TrainingLog log;
    if (!state_load_training_log(id, log)) {
      log = TrainingLog();
    }
    if (log.activated_epoch == 0) {
      log.activated_epoch = (uint32_t)time(nullptr);
      state_save_training_log(id, log);
    }
  }

  // UI handoff (do NOT restart protocol here; it causes desync/black screen)
  ui_update_training_status("", 0);
  ui_request_state(UI_TRAINER);

  send_json_ok_active(request);
}

static void handleActiveClear(AsyncWebServerRequest* request) {
  // Clear active flags (persist in clients.json)
  const size_t n = state_get_client_count();
  for (size_t i = 0; i < n; ++i) {
    AitClient c;
    if (!state_get_client(i, c)) continue;
    if (c.active) {
      c.active = false;
      state_add_or_update_client(c);
    }
  }

  state_set_active_client(-1);

  // Go back to idle UI (do NOT restart protocol here; it causes desync)
  ui_update_training_status("", 0);
  ui_request_state(UI_IDLE);

  send_json_ok_active(request);
}

// GET /api/log?id=<client_id>
static void handleLogGet(AsyncWebServerRequest* request) {
  if (!ensureTrainer(request)) return;

  String id = request->hasParam("id") ? request->getParam("id")->value() : String("");

  TrainingLog log;
  bool ok = false;
  if (!id.isEmpty()) {
    ok = state_load_training_log(id, log);
    if (!ok) {
      log = TrainingLog();
      ok = true;  // return defaults even if file missing
    }
  }

  StaticJsonDocument<384> doc;
  doc["ok"] = ok;
  doc["id"] = id;
  if (ok) {
    JsonObject l = doc.createNestedObject("log");
    l["last_completed_block"] = log.last_completed_block;
    l["last_block_timestamp"] = (uint32_t)log.last_block_timestamp;
    l["blocks_on_last_day"] = log.blocks_on_last_day;
    l["volume_offset_db_x10"] = log.volume_offset_db_x10;
    l["activated_epoch"] = log.activated_epoch;
    l["schema_version"] = log.schema_version;
  }

  String out;
  serializeJson(doc, out);
  request->send(200, "application/json", out);
}

// GET /api/logs/all – összes kliens tréning log + audio szűrő állapot egy kérésben
// A Napló oldal ezt használja az összes kliens haladásának megjelenítéséhez.
static void handleLogsAll(AsyncWebServerRequest* request) {
  if (!ensureTrainer(request)) return;

  DynamicJsonDocument doc(4096);
  doc["ok"] = true;

  // Aktív kliens
  int activeIdx = state_get_active_client_idx();
  doc["active_idx"] = activeIdx;
  if (activeIdx >= 0) {
    AitClient ac;
    if (state_get_client((size_t)activeIdx, ac)) {
      doc["active_client_id"] = String(ac.id);
      doc["active_client_name"] = ac.name;
    }
  }

  // Audio állapot (szűrők, hangerő)
  RuntimeAudioState ras;
  rt_get_audio(&ras);
  JsonObject audio = doc.createNestedObject("audio");
  audio["playing"]      = ras.running;
  audio["paused"]       = ras.paused;
  audio["vol_l"]        = ras.vol_l_percent;
  audio["vol_r"]        = ras.vol_r_percent;
  audio["hp_inserted"]  = ras.headphone_inserted;
  audio["alt_filter_enabled"] = audio_get_alt_filter_enabled();

  // Notch szűrők
  bool notchF[7];
  audio_get_notch_filters(notchF);
  JsonArray notchArr = audio.createNestedArray("notch_filters");
  for (int i = 0; i < 7; ++i) notchArr.add(notchF[i]);

  // Összes kliens tréning logja
  JsonArray clients = doc.createNestedArray("clients");
  size_t n = state_get_client_count();
  for (size_t i = 0; i < n; ++i) {
    AitClient c;
    if (!state_get_client(i, c)) continue;

    TrainingLog log;
    if (!state_load_training_log(c.id, log)) {
      log = TrainingLog();
    }

    JsonObject co = clients.createNestedObject();
    co["id"]   = String(c.id);
    co["name"] = String(c.name);
    co["dob"]  = String(c.dob);
    co["active"] = ((int)i == activeIdx);

    JsonObject lo = co.createNestedObject("log");
    lo["last_completed_block"]  = log.last_completed_block;
    lo["last_block_timestamp"]  = (uint32_t)log.last_block_timestamp;
    lo["blocks_on_last_day"]    = log.blocks_on_last_day;
    lo["volume_offset_db_x10"]  = log.volume_offset_db_x10;
    lo["activated_epoch"]       = log.activated_epoch;
  }

  String out;
  serializeJson(doc, out);
  request->send(200, "application/json", out);
}

// --- NEW API: therapist override for completed blocks ------------------------
static void handleLogOverride(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, data, len);
  if (err || !doc.containsKey("client_id") || !doc.containsKey("last_completed_block")) {
    request->send(400, "application/json", "{\"ok\":false,\"err\":\"bad_json\"}");
    return;
  }
  String id = doc["client_id"].as<String>();
  int blocks = doc["last_completed_block"].as<int>();
  if (blocks < 0) blocks = 0;
  if (blocks > 20) blocks = 20;

  TrainingLog log;
  state_load_training_log(id, log);
  log.last_completed_block = blocks;
  // Admin override: break 3h wait + daily counter so trainer can continue immediately.
  log.last_block_timestamp = 0;
  log.blocks_on_last_day   = 0;
  state_save_training_log(id, log);

  // If this is the active client, rebuild protocol/UI so the device continues correctly
  int activeIdx = state_get_active_client_idx();
  if (activeIdx >= 0) {
    AitClient ac;
    if (state_get_client((size_t)activeIdx, ac) && ac.id == id) {
      // If a block is currently playing, stop it and return to READY state.
      audio_stop_playback();
      protocol_begin();
      ui_update_training_status("", 0);
      ui_request_state(UI_TRAINER);
    }
  }

  request->send(200, "application/json", "{\"ok\":true}");
}

static void handleStop(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  audio_stop_playback();
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleOutput(AsyncWebServerRequest* req, uint8_t* data,
                         size_t len, size_t index, size_t total) {
  if (!ensureTrainer(req)) return;

  // Védelem: a kalibrációs oldal / teszt csúszka korábban oldalbetöltéskor is
  // küldhetett /api/output-ot, ami futó tréning alatt lenémította a hangot.
  // Alapesetben NEM engedjük a kimeneti hangerő állítást aktív lejátszás közben.
  // (A teszt mód a web UI-ból akkor küld, amikor tesztlejátszás indul.)
  RuntimeAudioState ras;
  rt_get_audio(&ras);

  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  // Opcionális mező: percent (0..100)
  int percent = doc["percent"] | -1;
  bool allowDuringPlayback = doc["allow_during_playback"] | false;

  // --- Hangerő beállítása 0..100% között ---
  if (percent >= 0 && percent <= 100) {
    if (ras.running && !allowDuringPlayback) {
      sendJson(req, 409, "{\"error\":\"playback_active\"}");
      return;
    }
    audio_set_volume_percent((uint8_t)percent, allowDuringPlayback);
  }

  // Válasz
  DynamicJsonDocument resp(256);
  resp["ok"]     = true;
  resp["output"] = (int)audio_get_output_type();
  if (percent >= 0 && percent <= 100) {
    resp["percent"] = percent;
  }

  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}

// -----------------------------------------------------------------------------
// /api/audiofilters – Berard LP/HP szűrő be/ki (web UI kompatibilitás)
// A POST most valóban propagálja az állapotot az audió pipeline-ba.
static void handleAudioFiltersGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  DynamicJsonDocument resp(128);
  resp["alt_filters_enabled"] = audio_get_alt_filter_enabled();
  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}

static void handleAudioFiltersPost(AsyncWebServerRequest* req, uint8_t* data,
                                  size_t len, size_t index, size_t total) {
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }
  if (doc.containsKey("alt_filters_enabled")) {
    bool en = (bool)doc["alt_filters_enabled"];
    audio_set_alt_filter_enabled(en);
    Serial.printf("[WEB] Berard LP/HP filter -> %s\n", en ? "ON" : "OFF");
  }
  handleAudioFiltersGet(req);
}


// /api/notch – valós idejű notch (lyuk) szűrő vezérlés weboldalról
// GET: visszaadja az aktuális 7 notch flag állapotát + frekvencia listát
// POST body: { "filters": [false,true,false,...] }  (7 elem, firmware index szerint)
//   VAGY:   { "hz": [2000, 3000] }  – frekvencia lista, a többi false lesz
static void handleNotchGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  bool f[7];
  audio_get_notch_filters(f);

  DynamicJsonDocument resp(256);
  JsonArray arr = resp.createNestedArray("filters");
  for (int i = 0; i < 7; ++i) arr.add(f[i]);

  // Frekvencia sorrend (firmware index)
  JsonArray freqs = resp.createNestedArray("freqs_hz");
  const float fqs[7] = {1000,1500,2000,3000,4000,8000,750};
  for (int i = 0; i < 7; ++i) freqs.add((int)fqs[i]);

  resp["notch_enabled"] = false;
  for (int i = 0; i < 7; ++i) if (f[i]) { resp["notch_enabled"] = true; break; }

  String out; serializeJson(resp, out);
  sendJson(req, 200, out);
}

static void handleNotchPost(AsyncWebServerRequest* req, uint8_t* data,
                            size_t len, size_t index, size_t total) {
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  bool filters[7] = {false};

  if (doc.containsKey("filters")) {
    // Közvetlen flag tömb (7 elem, firmware sorrend)
    JsonArray arr = doc["filters"].as<JsonArray>();
    int i = 0;
    for (JsonVariant v : arr) {
      if (i >= 7) break;
      filters[i++] = (bool)v;
    }
  } else if (doc.containsKey("hz")) {
    // Frekvencia lista -> mappelés firmware indexre
    const float fqs[7] = {1000,1500,2000,3000,4000,8000,750};
    JsonArray arr = doc["hz"].as<JsonArray>();
    for (JsonVariant v : arr) {
      int hz = (int)v;
      for (int i = 0; i < 7; ++i) {
        if ((int)fqs[i] == hz) { filters[i] = true; break; }
      }
    }
  } else {
    sendJson(req, 400, "{\"error\":\"missing filters or hz\"}");
    return;
  }

  audio_set_notch_filters(filters);

  // Log
  Serial.print("[WEB] Notch filters set: ");
  const float fqs[7] = {1000,1500,2000,3000,4000,8000,750};
  bool any = false;
  for (int i = 0; i < 7; ++i) if (filters[i]) {
    Serial.printf("%.0fHz ", fqs[i]); any = true;
  }
  if (!any) Serial.print("(none)");
  Serial.println();

  handleNotchGet(req);
}




// --- Kalibrációs adatok (wired / BT külön fájlban) ---
static void handleCalibGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  const char* calibFile = getCalibFileForCurrentOutput();
  File f = LittleFS.open(calibFile, "r");
  if (!f) { sendJson(req, 200, "[]"); return; }
  String body = f.readString();
  f.close();
  sendJson(req, 200, body);
}

static void handleCalibPost(AsyncWebServerRequest* req,
                            uint8_t* data, size_t len,
                            size_t index, size_t total) {
  if (!ensureTrainer(req)) return;

  static File   wf;
  static String s_path;

  if (index == 0) {
    const char* calibFile = getCalibFileForCurrentOutput();
    s_path = calibFile;
    Serial.printf("[CALIB] Saving calibration to %s ...\n", calibFile);

    wf = LittleFS.open(calibFile, "w");
    if (!wf) {
      Serial.println("[CALIB] open() for write FAILED");
      sendJson(req, 500, "{\"error\":\"open\"}");
      return;
    }
  }

  if (!wf) {
    sendJson(req, 500, "{\"error\":\"open\"}");
    return;
  }

    wf.write(data, len);

  if (index + len == total) {
    wf.close();
    Serial.printf("[CALIB] Calibration saved to %s, %u bytes.\n",
                  s_path.c_str(), (unsigned)total);

    // --- Kalibrációs cache frissítése (V3: egyetlen fájl) ---
    if (s_path == "/calibration.json") {
      g_calib_wired_exists = true;
      g_calib_bt_exists = false;
      // A dB->% konverzió cache-e innen olvas: érvénytelenítsük, hogy a friss görbét használja.
      state_calibration_invalidate();
    }

    sendJson(req, 200, "{\"ok\":true}");
  }
}



// --- /api/calibration/meta – fejhallgató adatok (típus, SN, megjegyzés) ---
static const char* CALIB_META_FILE = "/calibration_meta.json";

static void handleCalibMetaGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  File f = LittleFS.open(CALIB_META_FILE, "r");
  if (!f) { sendJson(req, 200, "{\"type\":\"\",\"serial\":\"\",\"notes\":\"\"}"); return; }
  String body = f.readString();
  f.close();
  sendJson(req, 200, body);
}

static void handleCalibMetaPost(AsyncWebServerRequest* req,
                                uint8_t* data, size_t len,
                                size_t index, size_t total) {
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  // Validálás: csak type/serial/notes mezőket fogadunk el
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}"); return;
  }
  DynamicJsonDocument out(512);
  out["type"]   = doc["type"]   | "";
  out["serial"] = doc["serial"] | "";
  out["notes"]  = doc["notes"]  | "";

  File f = LittleFS.open(CALIB_META_FILE, "w");
  if (!f) { sendJson(req, 500, "{\"error\":\"open\"}"); return; }
  serializeJson(out, f);
  f.close();

  Serial.printf("[CALIB] Meta saved: type='%s' serial='%s'\n",
                out["type"].as<const char*>(), out["serial"].as<const char*>());
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleCalibStart(AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
  if (index == 0) Serial.println("[CALIB] handleCalibStart POST received");
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  // Prioritásos keresés: az első létező fájlt játssza le
  static const char* NOISE_CANDIDATES[] = {
    "/pinknoise/band_limited_pink_noise_125_8000Hz_5min.wav",        // tényleges fájlnév
    "/pinknoise/band_limited_pink_noise_125_8000Hz_5min_matched.wav",
    "/pinknoise/pink_noise_5min.wav",
    "/pinknoise/white_noise_44k1_16bit_stereo_5min.wav",             // másik fájl az SD-n
    "/whitenoise/white_noise_5min.wav",
    "/whitenoise/white_noise.wav",
    nullptr
  };

  // Ha a kérésben explicit fájl van, azt próbálja először
  const char* chosenFile = nullptr;
  DynamicJsonDocument doc(256);
  if (buf.data.length() && deserializeJson(doc, buf.data) == DeserializationError::Ok) {
    const char* reqFile = doc["file"] | "";
    if (reqFile && strlen(reqFile) > 0 && LittleFS.exists(reqFile)) {
      chosenFile = reqFile;
    }
  }

  // Ha nincs explicit fájl vagy nem létezik, SD-n keresünk
  if (!chosenFile) {
    audio_sd_begin();  // SD mount szükséges SD.exists() hívás előtt
    for (int i = 0; NOISE_CANDIDATES[i] != nullptr; ++i) {
      if (SD.exists(NOISE_CANDIDATES[i])) {
        chosenFile = NOISE_CANDIDATES[i];
        Serial.printf("[CALIB] Noise file found: %s\n", chosenFile);
        break;
      }
    }
  }

  if (!chosenFile) {
    Serial.println("[CALIB] No noise file found on SD! Checked paths:");
    for (int i = 0; NOISE_CANDIDATES[i] != nullptr; ++i) {
      Serial.printf("  - %s\n", NOISE_CANDIDATES[i]);
    }
    sendJson(req, 404, "{\"error\":\"no_noise_file\"}");
    return;
  }

  // Modul bekapcsolása ha szükséges (teszt/kalibráció: protocol nem kapcsolja be)
  audio_module_power_up();

  Serial.printf("[CALIB] Starting playback: %s\n", chosenFile);
  bool ok = audio_start_playback(chosenFile);
  Serial.printf("[CALIB] audio_start_playback -> %s\n", ok ? "OK" : "FAIL (queue full?)");

  // ArduinoJson-nal biztonságos válasz (chosenFile pointer mindig érvényes itt)
  DynamicJsonDocument resp(256);
  resp["ok"]   = ok;
  resp["file"] = chosenFile;
  String out; serializeJson(resp, out);
  sendJson(req, ok ? 200 : 409, out);
}

static void handleCalibStop(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  audio_stop_playback();
  sendJson(req, 200, "{\"ok\":true}");
}

// Csatorna ellenőrző beep: szinuszos hang generálva, csatornánként
// { freq_hz: 1000, duration_ms: 1500, channel: "right"|"left"|"both" }
static void handleBeep(AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }

  uint16_t freq    = doc["freq_hz"]     | 1000;
  uint16_t dur     = doc["duration_ms"] | 1500;
  const char* ch   = doc["channel"]     | "both";

  uint8_t channel = 0;  // 0=both
  if (strcmp(ch, "left")  == 0) channel = 1;
  if (strcmp(ch, "right") == 0) channel = 2;

  // Biztonsági korlát: beep csak ha nincs aktív tréning
  if (protocol_is_session_active()) {
    sendJson(req, 409, "{\"error\":\"session_active\"}");
    return;
  }

  audio_module_power_up();
  audio_beep(freq, dur, channel);

  Serial.printf("[WEB] BEEP %uHz %ums ch=%s\n", freq, dur, ch);
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleCalibVolume(AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
    sendJson(req, 400, "{\"error\":\"bad_json\"}");
    return;
  }
  int percent = doc["percent"] | -1;
  if (percent < 0 || percent > 100) {
    sendJson(req, 400, "{\"error\":\"bad_percent\"}");
    return;
  }
  audio_set_volume_percent((uint8_t)percent);
  String out = String("{\"ok\":true,\"percent\":") + String(percent) + "}";
  sendJson(req, 200, out);
}

// --- Terápiás session indítása ---
// POST /api/session/start
// Body (opcionális, JSON):
//   {
//     "client_id": "C1",           // opcionális, ha nincs: aktív kliens
//     "block": 1,                  // 1..20, opcionális (ha nincs: napló alapján következő blokk)
//     "file": "/musics/xyz.wav",   // opcionális, ha nincs: alap fehérzaj
//     "percent": 50                // opcionális hangerő százalékban
//   }
static void handleSessionStart(AsyncWebServerRequest* req,
                               uint8_t* data, size_t len,
                               size_t index, size_t total) {
  if (!ensureTrainer(req)) return;

  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  DynamicJsonDocument doc(512);
  if (buf.data.length()) {
    if (deserializeJson(doc, buf.data) != DeserializationError::Ok) {
      sendJson(req, 400, "{\"error\":\"bad_json\"}");
      return;
    }
  }

  // --- Kliens kiválasztása ---
  String clientId = doc["client_id"].as<String>();
  int clientIdx = -1;

  if (clientId.length() > 0) {
    clientIdx = state_find_client_index_by_id(clientId);
  } else {
    clientIdx = state_get_active_client_idx();
  }

  AitClient client;
  if (clientIdx < 0 || !state_get_client((size_t)clientIdx, client)) {
    sendJson(req, 404, "{\"error\":\"no_client\"}");
    return;
  }

  // --- aktív kliens beállítása és mentése ---
  client.active = true;                  // jelöljük aktívnak
  state_add_or_update_client(client);    // clients.json frissítés
  state_set_active_client(clientIdx);    // active.txt frissítés

    // Tréning log betöltése
  TrainingLog log;
  state_load_training_log(client.id, log);

// --- Blokk meghatározása (1..20) ---
  int blockReq = doc["block"] | 0;
  uint8_t blockNo = 1; // 1-based
  if (blockReq >= 1 && blockReq <= 20) {
    blockNo = (uint8_t)blockReq;
  } else {
    if (log.last_completed_block >= 1 && log.last_completed_block < 20) {
      blockNo = (uint8_t)(log.last_completed_block + 1);
    } else if (log.last_completed_block >= 20) {
      blockNo = 20;
    }
  }
  uint8_t blockIndex = blockNo - 1;
  if (blockIndex > 19) blockIndex = 19;

  const Session& s = client.sessions[blockIndex];

  // --- Notch szűrők átadása az audiónak ---
  bool filters[7];
  for (int i = 0; i < 7; ++i) {
    filters[i] = s.f[i];
  }
  audio_set_notch_filters(filters);

  // --- Hangerő beállítás ---
  // 1) ha percentL/percentR jön: csatornánként
  // 2) ha csak percent jön (legacy): mindkét csatornára ugyanaz
  // 3) ha nincs explicit percent: tréningterv (vl/vr dB) + kalibráció -> % csatornánként
  int percent  = doc["percent"]  | -1;
  int percentL = doc["percentL"] | -1;
  int percentR = doc["percentR"] | -1;

  if (percentL >= 0 && percentL <= 100 && percentR >= 0 && percentR <= 100) {
  audio_set_volume_lr_percent((uint8_t)percentL, (uint8_t)percentR);
  Serial.printf("[WEB] session_start: client=%s block=%u percentLR=%d/%d\n",
                client.id.c_str(), (unsigned)blockNo, percentL, percentR);
  } else if (percent >= 0 && percent <= 100) {
  audio_set_volume_lr_percent((uint8_t)percent, (uint8_t)percent);
  Serial.printf("[WEB] session_start: client=%s block=%u percent=%d (legacy)\n",
                client.id.c_str(), (unsigned)blockNo, percent);
  } else {
  // Planból számoljuk (vl/vr dB + globális offset)
  float off = (float)log.volume_offset_db_x10 / 10.0f;
  float dbL = s.vl + off;
  float dbR = s.vr + off;
  float pLf = state_db_to_percent(dbL);
  float pRf = state_db_to_percent(dbR);
  if (!isfinite(pLf)) pLf = 0;
  if (!isfinite(pRf)) pRf = 0;
  int pL = (int)lroundf(pLf);
  int pR = (int)lroundf(pRf);
  if (pL < 0) pL = 0; if (pL > 100) pL = 100;
  if (pR < 0) pR = 0; if (pR > 100) pR = 100;

  audio_set_volume_lr_percent((uint8_t)pL, (uint8_t)pR);

  Serial.printf("[WEB] session_start: client=%s block=%u plan dB L=%.1f R=%.1f (off=%.1f) -> %% L=%d R=%d\n",
                client.id.c_str(), (unsigned)blockNo, s.vl, s.vr, off, pL, pR);
}

  // --- Fájlnév meghatározása (még NEM indítjuk el) ---
  String file = doc["file"] | "";
  if (file.isEmpty()) {
    // alap: fehérzaj, ugyanaz mint kalibrációnál
    file = "/whitenoise/white_noise_5min.wav";
  }

  // --- UI előkészítés ---
  // READY állapot: PLAY ikon, nincs visszaszámláló, és NEM indul el automatikusan a lejátszás.
  // (A tényleges indítás a készüléken a PLAY érintésre történik.)
  ui_update_training_info("", 0);

  // Kényszerített újrarajzolás: webes aktiváláskor nincs touch-event
  ui_set_state(UI_BOOTING);
  ui_set_state(UI_TRAINING);

  // --- Válasz a web UI-nak ---
  DynamicJsonDocument resp(512);
  resp["ok"]           = true;
  resp["client_id"]    = client.id;
  resp["client_name"]  = client.name;
  resp["client_index"] = clientIdx;
  resp["block"]        = blockNo;
  resp["file"]         = file;
  resp["percent"]      = percent;

  JsonArray notchArr = resp.createNestedArray("notch");
  for (int i = 0; i < 7; ++i) notchArr.add(filters[i]);

  String out;
  serializeJson(resp, out);
  sendJson(req, 200, out);
}



// -------------------------------------------------------------------
// Inicializálás / loop / szerep
// -------------------------------------------------------------------
void web_begin(AsyncWebServer* server) {
  g_srv = server;

  // CORS preflight minden /api útvonalra
  g_srv->on("/api/*", HTTP_OPTIONS, handleOptions);

  // Általános státusz
  g_srv->on("/api/status", HTTP_GET, handleStatus);

  // Device identity (FW/SN/MAC)
  g_srv->on("/api/deviceinfo", HTTP_GET, handleDeviceInfo);
  // Backward compatible alias
  g_srv->on("/api/info", HTTP_GET, handleDeviceInfo);

  // Activate/deactivate client on device
  g_srv->on("/api/active", HTTP_POST, [](AsyncWebServerRequest* request) {}, NULL, handleActiveSet);
  g_srv->on("/api/active", HTTP_DELETE, handleActiveClear);

  // Override completed blocks (therapist adjustment)
  g_srv->on("/api/log/override", HTTP_POST, [](AsyncWebServerRequest* request) {}, NULL, handleLogOverride);
  g_srv->on("/api/log", HTTP_GET, handleLogGet);
  g_srv->on("/api/logs/all", HTTP_GET, handleLogsAll);


  // Kliensek – eszközön tárolt adatbázis
  g_srv->on("/api/clients", HTTP_GET,  handleClientsGet);
  g_srv->on("/api/clients", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleClientsPost);
  g_srv->on("/api/clients", HTTP_DELETE, handleClientsDelete);

  // Fájlok, lejátszás, megállítás
  g_srv->on("/api/files", HTTP_GET, handleFiles);
  g_srv->on("/api/play",  HTTP_GET, handlePlay);
  g_srv->on("/api/stop",  HTTP_GET, handleStop);

  // Kimeneti hangerő
  g_srv->on("/api/output", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleOutput);

  // Audio filter kapcsoló (web UI kompatibilitás)
  g_srv->on("/api/audiofilters", HTTP_GET, handleAudioFiltersGet);
  g_srv->on("/api/audiofilters", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleAudioFiltersPost);

  // Notch (lyuk) szűrő valós idejű vezérlés
  g_srv->on("/api/notch", HTTP_GET, handleNotchGet);
  g_srv->on("/api/notch", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleNotchPost);

  // Kalibráció
  // FONTOS: a specifikusabb útvonalak ELŐBB legyenek regisztrálva!
  // Az ESPAsyncWebServer prefix-egyezést végez – ha /api/calibration előbb van,
  // elkapja a /api/calibration/start, /api/calibration/meta stb. kéréseket is.
  g_srv->on("/api/calibration/meta", HTTP_GET,  handleCalibMetaGet);
  g_srv->on("/api/calibration/meta", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibMetaPost);
  g_srv->on("/api/calibration/start", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibStart);
  g_srv->on("/api/calibration/stop",    HTTP_POST, handleCalibStop);
  g_srv->on("/api/beep", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleBeep);
  g_srv->on("/api/calibration/volume",  HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibVolume);
  // /api/calibration (exact) – UTOLJÁRA, hogy a /start /stop /meta ne essek ide
  g_srv->on("/api/calibration", HTTP_GET,  handleCalibGet);
  g_srv->on("/api/calibration", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibPost);

  // Terápiás session indítása
  g_srv->on("/api/session/start", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleSessionStart);

  // Trainer presence ping / leave – egyszerű OK válasz
  g_srv->on("/api/presence/ping", HTTP_GET,
            [](AsyncWebServerRequest* req){
              sendJson(req, 200, "{\"ok\":true}");
            });
  g_srv->on("/api/presence/ping", HTTP_POST,
            [](AsyncWebServerRequest* req){
              sendJson(req, 200, "{\"ok\":true}");
            });
  g_srv->on("/api/presence/leave", HTTP_POST,
            [](AsyncWebServerRequest* req){
              sendJson(req, 200, "{\"ok\":true}");
            });

  // **LittleFS + kalibrációs cache + statikus UI**
    // Kalibrációs fájlok létezésének egyszeri beolvasása
    g_calib_wired_exists = LittleFS.exists("/calibration.json");
    g_calib_bt_exists    = false;

      // Böngésző felől sok párhuzamos kérésnél a keep-alive könnyen elfogyasztja a socketeket.
  // Itt biztonsági okból lezárjuk a kapcsolatot minden válasz után.
  // Ne kényszerítsük a "Connection: close"-t globálisan.
  // Ez több párhuzamos statikus fájlkérésnél (app.js, css, képek) időtúllépést
  // és böngésző oldali "ERR_CONNECTION_RESET" jelenséget okozhat.
  // A webszerver maga kezeli a keep-alive-t, ezért hagyjuk alapértelmezetten.
  // DefaultHeaders::Instance().addHeader("Connection", "close");

// Statikus web UI kiszolgálása
  // app.js: no-cache hogy firmware frissítés után azonnal az új verzió töltődjön
  g_srv->serveStatic("/app.js", LittleFS, "/app.js")
       .setCacheControl("no-cache, no-store, must-revalidate");
  g_srv->serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  // SD fájllista cache feltöltése bootkor (blokkoló, de még nem async context)
  web_refresh_audio_cache();

  g_srv->begin();
  Serial.println("[WEB] Webszerver ELINDÍTVA.");
}

void web_set_role(NetworkRole role) {
  g_role = role;
}

void web_loop() {
  // jelenleg nincs időzített feladat
}
