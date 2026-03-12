#include "i2c_bus.h"

#include <Arduino.h>
#include <Wire.h>   // Wire1 (audio busz, port 1)

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// =============================================================================
// RENDSZER busz (Wire, port 0, SDA=21, SCL=22)
// Használja: M5Unified (touch, AXP192, RTC), loop() / CORE0
// =============================================================================
static SemaphoreHandle_t g_sys_mutex       = nullptr;
static volatile int      g_sys_owner_core  = -1;
static volatile uint32_t g_sys_owner_ms    = 0;

void i2c_bus_init() {
  if (g_sys_mutex) return;
  g_sys_mutex = xSemaphoreCreateRecursiveMutex();
  if (!g_sys_mutex) {
    Serial.println("[I2C-SYS] ERROR: failed to create mutex");
    return;
  }
  Serial.println("[I2C-SYS] mutex init OK (Wire port 0, SDA=21 SCL=22)");
  // Wire.begin() NEM szükséges: az AXP192 elérése M5.In_I2C API-n keresztül
  // történik, amely M5Unified saját ESP-IDF I2C driverét használja.
  // Arduino TwoWire (Wire) objektumot egyáltalán nem használunk a rendszer buszon.
}

bool i2c_lock(uint32_t timeout_ms) {
  if (!g_sys_mutex) i2c_bus_init();
  if (!g_sys_mutex) return false;
  const bool ok = (xSemaphoreTakeRecursive(g_sys_mutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE);
  if (ok) { g_sys_owner_core = xPortGetCoreID(); g_sys_owner_ms = millis(); }
  return ok;
}

void i2c_unlock() {
  if (g_sys_mutex) xSemaphoreGiveRecursive(g_sys_mutex);
}

int      i2c_last_owner_core() { return (int)g_sys_owner_core; }
uint32_t i2c_last_owner_ms()   { return (uint32_t)g_sys_owner_ms; }

bool i2c_recover_bus(uint32_t cooldown_ms) {
  static uint32_t s_last_ms = 0;
  const uint32_t now = millis();
  if (cooldown_ms > 0 && (uint32_t)(now - s_last_ms) < cooldown_ms) return false;
  s_last_ms = now;

  if (!i2c_lock(200)) {
    Serial.printf("[I2C-SYS] recover: lock fail (owner core=%d age=%ums)\n",
                  i2c_last_owner_core(), (unsigned)(millis() - i2c_last_owner_ms()));
    return false;
  }

  // FONTOS: M5Unified owns Wire (port 0) – NEM hívunk Wire.end()/Wire.begin()-t!
  // Az újrainicializálás megöli az M5Unified belső ESP-IDF I2C driver lock-ját
  // és NULL TX buffer összeomlást okoz a következő Wire.write() hívásnál.
  //
  // Ehelyett csak az SCL-t pulzáljuk kézzel GPIO módban, hogy felszabadítsuk
  // az esetleg elakadt slave-et, majd visszaállítjuk INPUT_PULLUP-ra.
  // M5Unified ezután normálisan folytatja a kommunikációt.
  const int SDA = 21, SCL = 22;
  pinMode(SDA, INPUT_PULLUP);
  pinMode(SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(SCL, HIGH); delay(2);
  for (int i = 0; i < 9; i++) {
    digitalWrite(SCL, LOW);  delayMicroseconds(5);
    digitalWrite(SCL, HIGH); delayMicroseconds(5);
  }
  // STOP feltétel: SDA low -> high, miközben SCL high
  pinMode(SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(SDA, LOW);  delayMicroseconds(5);
  digitalWrite(SCL, HIGH); delayMicroseconds(5);
  digitalWrite(SDA, HIGH); delayMicroseconds(5);
  // SCL és SDA visszaállítás INPUT_PULLUP-ra – az M5Unified újra átveszi
  pinMode(SDA, INPUT_PULLUP);
  pinMode(SCL, INPUT_PULLUP);
  // Wire.end()/begin() szándékosan NINCS – M5Unified kezeli

  i2c_unlock();
  Serial.println("[I2C-SYS] bus recovery done (SCL pulse only, no Wire reinit)");
  return true;
}

// =============================================================================
// AUDIO busz (Wire1, port 1, SDA=32, SCL=33)
// Használja: ES8388 codec, STM32 hp-detect, audioTask / CORE1
// A loop() / CORE0 SOHA nem hívja ezeket → nincs cross-core versenyhelyzet.
// =============================================================================
static SemaphoreHandle_t g_audio_mutex       = nullptr;
static volatile int      g_audio_owner_core  = -1;
static volatile uint32_t g_audio_owner_ms    = 0;

void i2c_audio_bus_init() {
  if (g_audio_mutex) return;
  g_audio_mutex = xSemaphoreCreateRecursiveMutex();
  if (!g_audio_mutex) {
    Serial.println("[I2C-AUDIO] ERROR: failed to create mutex");
  } else {
    Serial.println("[I2C-AUDIO] mutex init OK (Wire1, port 1, SDA=32 SCL=33)");
  }
  Wire1.begin(32, 33);
  Wire1.setClock(50000);   // 50kHz: jobb zajvédelem a 100kHz-nél (STM32 hp-det glitch)
  Wire1.setTimeOut(10);   // 10ms: biztonságos minimum (5ms driver corruption okoz, 10ms OK)
  Serial.println("[I2C-AUDIO] Wire1 begin OK");
}

bool i2c_audio_lock(uint32_t timeout_ms) {
  if (!g_audio_mutex) i2c_audio_bus_init();
  if (!g_audio_mutex) return false;
  const bool ok = (xSemaphoreTakeRecursive(g_audio_mutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE);
  if (ok) { g_audio_owner_core = xPortGetCoreID(); g_audio_owner_ms = millis(); }
  return ok;
}

void i2c_audio_unlock() {
  if (g_audio_mutex) xSemaphoreGiveRecursive(g_audio_mutex);
}

int      i2c_audio_last_owner_core() { return (int)g_audio_owner_core; }
uint32_t i2c_audio_last_owner_ms()   { return (uint32_t)g_audio_owner_ms; }

bool i2c_audio_recover_bus(uint32_t cooldown_ms) {
  static uint32_t s_last_ms = 0;
  const uint32_t now = millis();
  if (cooldown_ms > 0 && (uint32_t)(now - s_last_ms) < cooldown_ms) return false;
  s_last_ms = now;

  if (!i2c_audio_lock(200)) {
    Serial.printf("[I2C-AUDIO] recover: lock fail (owner core=%d age=%ums)\n",
                  i2c_audio_last_owner_core(), (unsigned)(millis() - i2c_audio_last_owner_ms()));
    return false;
  }

  const int SDA = 32, SCL = 33;
  Wire1.end();
  pinMode(SDA, INPUT_PULLUP);
  pinMode(SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(SCL, HIGH); delay(2);
  for (int i = 0; i < 9; i++) {
    digitalWrite(SCL, LOW);  delayMicroseconds(5);
    digitalWrite(SCL, HIGH); delayMicroseconds(5);
  }
  pinMode(SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(SDA, LOW);  delayMicroseconds(5);
  digitalWrite(SCL, HIGH); delayMicroseconds(5);
  digitalWrite(SDA, HIGH); delayMicroseconds(5);
  Wire1.begin(SDA, SCL);
  Wire1.setClock(50000);   // 50kHz: jobb zajvédelem a 100kHz-nél (STM32 hp-det glitch)
  Wire1.setTimeOut(10);   // 10ms: biztonságos minimum (5ms driver corruption okoz, 10ms OK)
  pinMode(SDA, INPUT_PULLUP);
  pinMode(SCL, INPUT_PULLUP);

  i2c_audio_unlock();
  Serial.println("[I2C-AUDIO] bus recovery done");
  return true;
}

// ============================================================
// Megosztott SPI busz arbiter
// ============================================================
static SemaphoreHandle_t g_spi_mutex = nullptr;

void spi_bus_lock_init() {
  if (g_spi_mutex) return;
  g_spi_mutex = xSemaphoreCreateMutex();
  if (g_spi_mutex) {
    Serial.println("[SPI-BUS] mutex init OK (VSPI arbiter: SD + Display)");
  }
}

bool spi_bus_lock(uint32_t timeout_ms) {
  if (!g_spi_mutex) return true;  // nincs init -> szabad átmenet (fail-safe)
  return xSemaphoreTake(g_spi_mutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void spi_bus_unlock() {
  if (g_spi_mutex) xSemaphoreGive(g_spi_mutex);
}
