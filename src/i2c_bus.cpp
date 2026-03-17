#include "i2c_bus.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace {

// Recursive mutex allows safe re-entry from the same task.
SemaphoreHandle_t g_i2c_mutex = nullptr;

}  // namespace

void i2c_bus_init() {
  if (g_i2c_mutex) {
    return;
  }

  g_i2c_mutex = xSemaphoreCreateRecursiveMutex();
  if (!g_i2c_mutex) {
    Serial.println("[I2C] ERROR: failed to create recursive mutex");
  } else {
    Serial.println("[I2C] bus mutex init OK (recursive)");
  }
}

bool i2c_lock(uint32_t timeout_ms) {
  if (!g_i2c_mutex) {
    i2c_bus_init();
  }
  if (!g_i2c_mutex) {
    return false;
  }

  const TickType_t ticks = pdMS_TO_TICKS(timeout_ms);
  return xSemaphoreTakeRecursive(g_i2c_mutex, ticks) == pdTRUE;
}

void i2c_unlock() {
  if (!g_i2c_mutex) {
    return;
  }
  xSemaphoreGiveRecursive(g_i2c_mutex);
}
