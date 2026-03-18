#include "haptics.h"

#include <Arduino.h>
#include <M5Unified.h>

namespace {
static constexpr uint8_t HAPTIC_LEVEL = 255;
static constexpr uint32_t HAPTIC_MS = 30;
}

void haptics_begin() {
  M5.Power.setVibration(0);
  Serial.println("[HAPTIC] begin -> OFF");
}

void haptics_stop() {
  M5.Power.setVibration(0);
  Serial.println("[HAPTIC] stop -> OFF");
}

void haptics_click() {
  Serial.println("[HAPTIC] click -> ON");
  M5.Power.setVibration(HAPTIC_LEVEL);
  delay(HAPTIC_MS);
  M5.Power.setVibration(0);
  Serial.println("[HAPTIC] click -> OFF");
}
