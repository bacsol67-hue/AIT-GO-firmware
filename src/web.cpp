// web.cpp
#include "web.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <vector>
#include <SD.h>
#include <ESPAsyncWebServer.h>
#include <M5Unified.h>
#include "wifi_manager.h"
#include "audio.h"
#include "ui.h"
#include "state.h"
#include "protocol.h" 
#include "storage.h"
#ifndef LOG_DIR
#define LOG_DIR "/logs"
#endif

// -------------------------------------------------------------------
// Állapot
// -------------------------------------------------------------------
static AsyncWebServer* g_srv  = nullptr;
static NetworkRole     g_role = NETWORK_ROLE_OFFLINE;
static const char*     CLIENTS_FILE = "/clients.json";

// Kalibrációs fájlok létezésének cache-e, hogy ne kelljen
// minden /api/status hívásnál LittleFS-t piszkálni.
static bool g_calib_wired_exists = false;
static bool g_calib_bt_exists    = false;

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
  if (!LittleFS.exists(LOG_DIR)) return;
  File root = LittleFS.open(LOG_DIR);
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
  AudioOutputType t = audio_get_output_type();
  if (t == OUTPUT_A2DP) {
    // Bluetooth fejhallgató kalibráció
    return "/calibration_bt.json";
  } else {
    // Vezetékes / I2S kalibráció
    return "/calibration_wired.json";
  }
}

// -------------------------------------------------------------------
// Kliensek (terapeuta adatbázis) - LittleFS-en tárolva
// -------------------------------------------------------------------

static void handleClientsGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;

  if (!LittleFS.begin()) {
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }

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
    if (!LittleFS.begin()) {
      sendJson(req, 500, "{\"error\":\"fs\"}");
      return;
    }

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
      protocol_begin();
      state_set_active_client(-1);
      ui_update_training_info("", 0);
      ui_set_state(UI_IDLE);
    }

    sendJson(req, 200, "{\"ok\":true}");
  }
}

static void handleClientsDelete(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;

  if (!LittleFS.begin()) {
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }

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
  ui_set_state(UI_IDLE);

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

static void handleStatus(AsyncWebServerRequest* req) {
  DynamicJsonDocument doc(1024);

  // Hálózati szerep
  doc["role"] = (g_role == NETWORK_ROLE_TRAINER) ? "trainer"
                : (g_role == NETWORK_ROLE_CLIENT ? "client" : "offline");

  // Fejhallgató állapot
  bool bt  = audio_is_bt_connected();
  bool hpw = audio_headphone_inserted();
  doc["bt_connected"] = bt;             // BT link
  doc["hp_inserted"]  = hpw;            // jack a Core2-ben
  doc["hp_connected"] = (bt || hpw);    // bármelyik jó
  doc["playing"]      = audio_is_running();

  // Eszköz akkumulátor
  int  devLevel    = -1;
  bool devCharging = false;
  devLevel    = M5.Power.getBatteryLevel();
  devCharging = M5.Power.isCharging();
  doc["dev_batt"]     = devLevel;
  doc["dev_charging"] = devCharging;

  // --- KALIBRÁCIÓS FÁJLOK LÉTE ---
  // Itt már NEM hívunk LittleFS.begin/exists-et minden státusz lekérésnél,
  // mert az flash I/O és akadozást okozhat az audióban.
  // Ehelyett a kalibrációs POST mentéskor frissített cache-t használjuk.
  doc["calib_wired"] = g_calib_wired_exists;
  doc["calib_bt"]    = g_calib_bt_exists;
  doc["calib_ready"] = (g_calib_wired_exists || g_calib_bt_exists);

  // Aktív kliens az eszközön
  int activeIdx = state_get_active_client_idx();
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
  if (!ensureTrainer(req)) return;
  DynamicJsonDocument doc(8192);
  JsonArray arr = doc.createNestedArray("files");

  // Zene könyvtár(ak)
  if (storage_sd_begin()) {
    listAudioFiles(arr, "/musics");
    if (arr.size() == 0) listAudioFiles(arr, "/music");
  }

  String out; serializeJson(doc, out);
  sendJson(req, 200, out);
}

static void handlePlay(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;

  String path;
  if (req->hasParam("path")) path = urlDecode(req->getParam("path")->value());

  if (path.isEmpty()) {
    // Ha nincs megadva, első fájl a listából
    DynamicJsonDocument tmp(8192);
    JsonArray arr = tmp.createNestedArray("files");
    if (storage_sd_begin()) {
      listAudioFiles(arr, "/musics");
      if (arr.size() == 0) listAudioFiles(arr, "/music");
    }
    if (arr.size() > 0) path = arr[0].as<String>();
  }

  if (path.isEmpty()) {
    sendJson(req, 404, "{\"error\":\"no_file\"}");
    return;
  }

  bool ok = audio_start_playback(path.c_str());
  DynamicJsonDocument doc(256);
  doc["ok"]   = ok;
  doc["path"] = path;
  if (!ok) doc["error"] = "play_failed";
  String out; serializeJson(doc, out);
  sendJson(req, ok ? 200 : 409, out);
}

static void handleStop(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  audio_stop_playback();
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleOutput(AsyncWebServerRequest* req, uint8_t* data,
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

  // Opcionális mezők: type (wired/bt/auto) és percent (0..100)
  bool        hasType = doc.containsKey("type");
  const char* outType = hasType ? doc["type"].as<const char*>() : nullptr;
  int         percent = doc["percent"] | -1;

  // --- Kimeneti mód váltása CSAK akkor, ha type mezőt kaptunk ---
  if (hasType && outType) {
    if (strcmp(outType, "wired") == 0) {
      // Vezetékes (I2S) kimenet kényszerítése
      audio_set_output_mode(OUTPUT_I2S);
    } else if (strcmp(outType, "bt") == 0) {
      // Bluetooth kimenet kényszerítése
      audio_set_output_mode(OUTPUT_A2DP);
    } else {
      // "auto" vagy ismeretlen string: jack érzékelés alapján döntünk
      if (audio_has_wired_output()) {
        audio_set_output_mode(OUTPUT_I2S);
      } else {
        audio_set_output_mode(OUTPUT_A2DP);
      }
    }
  }

  // --- Hangerő beállítása 0..100% között ---
  if (percent >= 0 && percent <= 100) {
    audio_set_volume_percent((uint8_t)percent);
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




// --- Kalibrációs adatok (wired / BT külön fájlban) ---
static void handleCalibGet(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  if (!LittleFS.begin()) {
    sendJson(req, 500, "{\"error\":\"fs\"}");
    return;
  }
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
    if (!LittleFS.begin()) {
      Serial.println("[CALIB] LittleFS.begin() FAIL");
      sendJson(req, 500, "{\"error\":\"fs\"}");
      return;
    }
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

    // --- Kalibrációs cache frissítése ---
    if (s_path == "/calibration_wired.json") {
      g_calib_wired_exists = true;
    } else if (s_path == "/calibration_bt.json") {
      g_calib_bt_exists = true;
    }

    sendJson(req, 200, "{\"ok\":true}");
  }
}



static void handleCalibStart(AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
  if (!ensureTrainer(req)) return;
  static BodyBuf buf;
  if (index == 0) buf.reset();
  buf.append(data, len);
  if (index + len != total) return;

  const char* defFile = "/whitenoise/white_noise_5min.wav";
  DynamicJsonDocument doc(256);
  if (buf.data.length() && deserializeJson(doc, buf.data) == DeserializationError::Ok) {
    const char* f = doc["file"] | defFile;
    bool ok = audio_start_playback(f);
    String out = String("{\"ok\":") + (ok ? "true" : "false") + ",\"file\":\"" + String(f) + "\"}";
    sendJson(req, ok ? 200 : 409, out);
  } else {
    bool ok = audio_start_playback(defFile);
    String out = String("{\"ok\":") + (ok ? "true" : "false") + ",\"file\":\"" + String(defFile) + "\"}";
    sendJson(req, ok ? 200 : 409, out);
  }
}

static void handleCalibStop(AsyncWebServerRequest* req) {
  if (!ensureTrainer(req)) return;
  audio_stop_playback();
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

  // --- Blokk meghatározása (1..20) ---
  int blockReq = doc["block"] | 0;
  uint8_t blockNo = 1; // 1-based
  if (blockReq >= 1 && blockReq <= 20) {
    blockNo = (uint8_t)blockReq;
  } else {
    TrainingLog log;
    if (state_load_training_log(client.id, log)) {
      if (log.last_completed_block >= 1 && log.last_completed_block < 20) {
        blockNo = (uint8_t)(log.last_completed_block + 1);
      } else if (log.last_completed_block >= 20) {
        blockNo = 20;
      }
    }
  }
  uint8_t blockIndex = blockNo - 1;
  if (blockIndex > 19) blockIndex = 19;

  const Session& s = client.sessions[blockIndex];

  // --- Notch szűrők átadása az audiónak ---
  bool filters[6];
  for (int i = 0; i < 6; ++i) {
    filters[i] = s.f[i];
  }
  audio_set_notch_filters(filters);

  // --- Hangerő beállítás (opcionális, percent) ---
  int percent = doc["percent"] | -1;
  if (percent >= 0 && percent <= 100) {
    audio_set_volume_percent((uint8_t)percent);
    Serial.printf("[WEB] session_start: client=%s block=%u percent=%d\n",
                  client.id.c_str(), (unsigned)blockNo, percent);
  } else {
    Serial.printf("[WEB] session_start: client=%s block=%u (no explicit percent)\n",
                  client.id.c_str(), (unsigned)blockNo);
  }

  // --- Fájlnév meghatározása (még NEM indítjuk el) ---
    // --- Fájlnév meghatározása (még NEM indítjuk el közvetlenül innen) ---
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
  for (int i = 0; i < 6; ++i) notchArr.add(filters[i]);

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

  // Kalibráció
  g_srv->on("/api/calibration", HTTP_GET,  handleCalibGet);
  g_srv->on("/api/calibration", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibPost);
  g_srv->on("/api/calibration/start", HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibStart);
  g_srv->on("/api/calibration/stop",    HTTP_POST, handleCalibStop);
  g_srv->on("/api/calibration/volume",  HTTP_POST,
            [](AsyncWebServerRequest* r){}, nullptr,
            handleCalibVolume);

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
  if (LittleFS.begin()) {
    // Kalibrációs fájlok létezésének egyszeri beolvasása
    g_calib_wired_exists = LittleFS.exists("/calibration_wired.json");
    g_calib_bt_exists    = LittleFS.exists("/calibration_bt.json");

    // Statikus web UI kiszolgálása
    g_srv->serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  }

  g_srv->begin();
  Serial.println("[WEB] Webszerver ELINDÍTVA.");
}

void web_set_role(NetworkRole role) {
  g_role = role;
}

void web_loop() {
  // jelenleg nincs időzített feladat
}
