#pragma once
#include <stdint.h>

// =============================================================================
// Kétbuszos I2C architektúra – M5Stack Core2
// =============================================================================
//
//  Wire  (port 0, SDA=21, SCL=22)  → RENDSZER busz
//    AXP192  (0x34)  tápkezelés, speaker amp GPIO2
//    FT6336U (0x38)  érintőképernyő
//    BM8563  (0x51)  RTC
//    → M5Unified kizárólag ezt használja
//    → loop() / CORE0 hívja (M5.update, setBrightness, Power, stb.)
//
//  Wire1 (port 1, SDA=32, SCL=33)  → AUDIO busz
//    ES8388  (0x10)  audio codec (M5Module-Audio)
//    STM32   (0x33)  fejhallgató jack detektálás (M144 protokoll)
//    → audioTask / CORE1 kizárólag ezen kommunikál
//    → loop()-ból NEM szabad hívni
//
// Következmény: a két mutex EGYMÁSTÓL FÜGGETLEN.
// Az audioTask soha nem foglalja a rendszer buszt,
// a loop() soha nem foglalja az audio buszt → nincsenek ütközések.
// =============================================================================

// ---------------------------------------------------------------------------
// RENDSZER busz (Wire, port 0) – AXP192, FT6336, RTC, M5Unified
// ---------------------------------------------------------------------------
void     i2c_bus_init();
bool     i2c_lock(uint32_t timeout_ms);
void     i2c_unlock();
bool     i2c_recover_bus(uint32_t cooldown_ms = 200);
int      i2c_last_owner_core();
uint32_t i2c_last_owner_ms();

// ---------------------------------------------------------------------------
// AUDIO busz (Wire1, port 1) – ES8388 codec, STM32 hp-detect
// ---------------------------------------------------------------------------
void     i2c_audio_bus_init();
bool     i2c_audio_lock(uint32_t timeout_ms);
void     i2c_audio_unlock();
bool     i2c_audio_recover_bus(uint32_t cooldown_ms = 200);

// ---- Megosztott SPI busz arbiter (VSPI: SD kártya + Display) ----
// Az SD kártya (Arduino SPIClass) és a Display (M5GFX/ESP-IDF SPI) ugyanazon
// az SPI3 (VSPI) hardveren osztoznak. Egyidejű hozzáférés regiszter-korrupciót
// okoz -> lefagyás. Ez a mutex serialzálja: audioTask (SD olvasás) és loop()
// (display írás) egymást kizárva veszik a buszt igénybe.
void spi_bus_lock_init();
bool spi_bus_lock(uint32_t timeout_ms = 200);
void spi_bus_unlock();
int      i2c_audio_last_owner_core();
uint32_t i2c_audio_last_owner_ms();
