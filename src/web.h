#pragma once

#include <ESPAsyncWebServer.h>

#include "wifi_manager.h"

// Web behavior by role:
// - TRAINER: full setup UI and API.
// - CLIENT: restricted status-only surface.
// - OFFLINE: no meaningful web functionality.
void web_begin(AsyncWebServer* server);
void web_set_role(NetworkRole role);
void web_loop();
