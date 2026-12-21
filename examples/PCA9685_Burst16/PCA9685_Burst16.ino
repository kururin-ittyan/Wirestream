// Wirestream example: update all 16 PCA9685 channels in one I2C burst.
#include <Wirestream.h>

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
static const uint8_t MODE1_AI = 0x20;
static const uint8_t MODE1_SLEEP = 0x10;
static uint8_t channelData[16 * 4];
static bool ready = false;

static bool initializePca9685() {
  if (Pca9685::writeReg(REG_MODE1, MODE1_SLEEP | MODE1_AI) !=
      wirestream::Status::Ok) {
    return false;
  }
  // 50Hz: round(25MHz / (4096 * 50Hz)) - 1 = 121.
  if (Pca9685::writeReg(REG_PRESCALE, 121) != wirestream::Status::Ok) {
    return false;
  }
  if (Pca9685::writeReg(REG_MODE1, MODE1_AI) != wirestream::Status::Ok) {
    return false;
  }
  delay(1);
  return Pca9685::writeReg(REG_MODE1, 0x80 | MODE1_AI) ==
         wirestream::Status::Ok; // restart + auto-increment
}

static wirestream::Status writeAllChannels(uint16_t ticks) {
  for (uint8_t channel = 0; channel < 16; ++channel) {
    const uint8_t offset = (uint8_t)(channel * 4);
    channelData[offset] = 0;                         // ON_L
    channelData[offset + 1] = 0;                     // ON_H
    channelData[offset + 2] = (uint8_t)(ticks & 0xFF); // OFF_L
    channelData[offset + 3] = (uint8_t)(ticks >> 8);  // OFF_H
  }
  return Pca9685::write(REG_LED0_ON_L, channelData, sizeof(channelData));
}

void setup() {
  Serial.begin(115200);
  ready = wirestream::Bus<400000>::begin() == wirestream::Status::Ok &&
          initializePca9685();
  if (!ready) {
    Serial.println("PCA9685 initialization failed");
  }
}

void loop() {
  if (!ready) return;

  // Sweep all channels together from 1000us to 2000us at 50Hz.
  for (uint16_t us = 1000; us <= 2000; us += 10) {
    const uint16_t ticks = (uint16_t)((uint32_t)us * 4096UL / 20000UL);
    if (writeAllChannels(ticks) != wirestream::Status::Ok) {
      Serial.println("PCA9685 burst write failed");
      return;
    }
    delay(10);
  }
}
