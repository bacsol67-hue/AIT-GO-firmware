#include "mqtt.h"
#include <Arduino.h>

// Ezek a "mentőöv" implementációk csak azért vannak,
// hogy mindig legyen VALAMI definíció linkeléskor.
// Ha a valódi (strong) definíciók megvannak a mqtt.cpp-ben,
// automatikusan azokat fogja használni a linker.

__attribute__((weak)) void mqtt_set_allow_cmds(bool /*allow*/) {
  // no-op
}

__attribute__((weak)) bool mqtt_is_connected() {
  return false;
}

__attribute__((weak)) bool mqtt_had_recent_activity(unsigned int /*window_ms*/) {
  return false;
}
