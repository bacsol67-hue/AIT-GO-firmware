#include "speaker_amp.h"

#include <Arduino.h>
#include <M5Unified.h>
#include "i2c_bus.h"

// AXP192 speaker amp vezérlés – M5Unified In_I2C API-n keresztül.
// Wire.h és Arduino TwoWire NEM szükséges: M5.In_I2C ugyanazt az ESP-IDF
// I2C drivert használja, mint M5Unified belső perifériái (FT6336, RTC).
// Az i2c_lock mutex védi a hozzáférést a loop()/audioTask konkurencia ellen.

namespace {
constexpr uint8_t AXP192_ADDR   = 0x34;
constexpr uint8_t REG_GPIO2_CTL = 0x94;
constexpr uint8_t GPIO2_BIT     = 0x04;

bool axp_read_u8(uint8_t reg, uint8_t &out)
{
  if (!i2c_lock(80)) return false;
  out = M5.In_I2C.readRegister8(AXP192_ADDR, reg, 400000);
  i2c_unlock();
  return true;
}

bool axp_write_u8(uint8_t reg, uint8_t val)
{
  if (!i2c_lock(80)) return false;
  bool ok = M5.In_I2C.writeRegister8(AXP192_ADDR, reg, val, 400000);
  i2c_unlock();
  return ok;
}

void axp192_set_speaker_en(bool on)
{
  uint8_t v = 0;
  if (!axp_read_u8(REG_GPIO2_CTL, v)) {
    // best effort
    uint8_t nv = on ? GPIO2_BIT : 0;
    axp_write_u8(REG_GPIO2_CTL, nv);
    return;
  }

  if (on) v |= GPIO2_BIT;
  else    v &= (uint8_t)~GPIO2_BIT;

  axp_write_u8(REG_GPIO2_CTL, v);
}
} // namespace

void speaker_amp_setup()
{
  // Wire init is done by M5.begin()
}

void speaker_amp_on()  { axp192_set_speaker_en(true); }
void speaker_amp_off() { axp192_set_speaker_en(false); }