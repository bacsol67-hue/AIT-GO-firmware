#include "speaker_amp.h"

#include <Arduino.h>
#include <Wire.h>

// M5Stack Core2
// Built-in speaker amplifier is controlled by AXP192 PMIC.
// AXP192 GPIO2 is wired to SPK_EN.
// Register 0x94 bit2 (0x04) controls GPIO2.

namespace {
constexpr uint8_t AXP192_ADDR = 0x34;
constexpr uint8_t REG_GPIO2_CTL = 0x94;
constexpr uint8_t GPIO2_BIT = 0x04;

bool axp_read_u8(uint8_t reg, uint8_t &out)
{
  Wire.beginTransmission(AXP192_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom((int)AXP192_ADDR, 1) != 1) {
    return false;
  }
  out = (uint8_t)Wire.read();
  return true;
}

bool axp_write_u8(uint8_t reg, uint8_t val)
{
  Wire.beginTransmission(AXP192_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

void axp192_set_speaker_en(bool on)
{
  uint8_t v = 0;
  if (!axp_read_u8(REG_GPIO2_CTL, v)) {
    // If we can't read, best effort: write only the desired bit.
    // This mirrors the older stable firmware's intent (enable speaker).
    v = on ? GPIO2_BIT : 0;
    axp_write_u8(REG_GPIO2_CTL, v);
    return;
  }

  if (on) v |= GPIO2_BIT;
  else v &= (uint8_t)~GPIO2_BIT;

  axp_write_u8(REG_GPIO2_CTL, v);
}
} // namespace

void speaker_amp_setup()
{
  // Nothing to init here; Wire should already be started by M5.begin().
}

void speaker_amp_on() { axp192_set_speaker_en(true); }

void speaker_amp_off() { axp192_set_speaker_en(false); }
