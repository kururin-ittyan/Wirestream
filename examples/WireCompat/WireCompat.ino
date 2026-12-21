// Opt-in TwoWire-style API backed by Wirestream's runtime raw transfers.
#include <WirestreamWireCompat.h>

wirestream::WireCompat<> wireCompat;

void setup() {
  Serial.begin(115200);
  if (wireCompat.begin() != wirestream::Status::Ok) {
    Serial.println("I2C bus initialization failed");
    return;
  }
  if (wireCompat.setClock(100000) != wirestream::Status::Ok) {
    Serial.println("Unsupported I2C clock");
    return;
  }

  // Select PCA9685 MODE1, then read it using a Repeated START.
  wireCompat.beginTransmission(0x40);
  wireCompat.write((uint8_t)0x00);
  const uint8_t txStatus = wireCompat.endTransmission(false);
  if (txStatus != 0) {
    Serial.print("I2C transmit error: ");
    Serial.println(txStatus);
    return;
  }

  if (wireCompat.requestFrom(0x40, 1) != 1) {
    Serial.print("I2C read error: ");
    Serial.println((uint8_t)wireCompat.lastStatus());
    return;
  }
  Serial.print("PCA9685 MODE1: 0x");
  Serial.println((uint8_t)wireCompat.read(), HEX);
}

void loop() {}
