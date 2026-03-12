// web.h
#pragma once
#include <ESPAsyncWebServer.h>
#include "wifi_manager.h"

// A webszerver minden esetben fut, de:
//  - TRAINER módban teljes beállító UI érhető el (LittleFS static tartalom).
//  - CLIENT módban csak minimális /api/status (a szülő otthon ne férjen a setuphoz).
//  - OFFLINE módban gyakorlatilag semmi érdemi.
//
// main.cpp hívja:
//   web_begin(&server);
//   web_set_role(role);                // ha wifi_manager-ben változik a szerep
//   web_loop();                        // tick, tréner presence timeout
void web_begin(AsyncWebServer* server);
void web_set_role(NetworkRole role);
void web_loop();
void web_refresh_audio_cache(); // SD fájllista cache újratöltése
