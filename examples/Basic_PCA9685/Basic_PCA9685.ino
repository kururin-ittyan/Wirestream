// Wirestream example: drive a PCA9685 (16ch PWM) without Wire.h.
#include <Wirestream.h>

// Guard: prove a supported hardware I2C backend was selected.
#if WIRESTREAM_BACKEND_ID < 1 || WIRESTREAM_BACKEND_ID > 5
#error "Expected a supported Wirestream backend"
#endif
#if defined(ARDUINO_ARCH_RP2040) && WIRESTREAM_BACKEND_ID != 3
#error "Expected the RP2040/RP2350 register backend"
#endif
#if defined(ARDUINO_ARCH_ESP32) && WIRESTREAM_BACKEND_ID != 4
#error "Expected the ESP32 ESP-IDF master driver backend"
#endif
#if defined(ARDUINO_ARCH_RENESAS) && WIRESTREAM_BACKEND_ID != 5
#error "Expected the Renesas RA IIC backend"
#endif

struct Pca9685Traits : wirestream::DefaultTraits {
  static constexpr uint32_t maxSclHz = 1000000; // Fast-mode Plus
};
typedef wirestream::Device<wirestream::Addr7<0x40>, Pca9685Traits> Pca9685;

static const uint8_t REG_MODE1 = 0x00;
static const uint8_t REG_PRESCALE = 0xFE;
static const uint8_t REG_LED0_ON_L = 0x06;

void setup() {
  Serial.begin(115200);
  wirestream::Bus<400000>::begin();

  // Wake up with auto-increment enabled.
  if (Pca9685::writeReg(REG_MODE1, 0x20) != wirestream::Status::Ok) {
    Serial.println("PCA9685 not found");
    return;
  }
  // 50Hz: prescale = round(25MHz / (4096 * 50Hz)) - 1 = 121.
  Pca9685::writeReg(REG_MODE1, 0x10); // sleep
  Pca9685::writeReg(REG_PRESCALE, 121);
  Pca9685::writeReg(REG_MODE1, 0x20); // wake + auto-increment
  delay(1);
  Pca9685::writeReg(REG_MODE1, 0xA0); // restart + auto-increment
}

void loop() {
  // Sweep channel 0 between 1000us and 2000us (period 20000us).
  for (uint16_t us = 1000; us <= 2000; us += 10) {
    uint16_t ticks = (uint16_t)((uint32_t)us * 4096UL / 20000UL);
    uint8_t buf[4] = {0, 0, (uint8_t)(ticks & 0xFF),
                      (uint8_t)(ticks >> 8)};
    Pca9685::write(REG_LED0_ON_L, buf, 4);
    delay(10);
  }
}
