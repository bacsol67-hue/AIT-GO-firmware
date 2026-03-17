#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdint.h>

void i2c_bus_init();

// Returns true if the lock was acquired within the timeout window.
bool i2c_lock(uint32_t timeout_ms = 80);
void i2c_unlock();
