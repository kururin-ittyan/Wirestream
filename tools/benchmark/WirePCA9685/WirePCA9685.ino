#include <Wire.h>

static const uint8_t kPca9685Address = 0x40;
static const uint8_t kMode1Register = 0x00;
static const uint8_t kMode1Value = 0x20;

volatile uint8_t benchmarkReadback = 0;

void setup() {
  Wire.begin();
  Wire.setClock(100000UL);

  Wire.beginTransmission(kPca9685Address);
  Wire.write(kMode1Register);
  Wire.write(kMode1Value);
  if (Wire.endTransmission() != 0) return;

  Wire.beginTransmission(kPca9685Address);
  Wire.write(kMode1Register);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom(kPca9685Address, (uint8_t)1) == 1) {
    benchmarkReadback = (uint8_t)Wire.read();
  }
}

void loop() {}
