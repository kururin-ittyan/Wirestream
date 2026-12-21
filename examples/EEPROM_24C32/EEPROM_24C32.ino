// Wirestream example: byte read/write on a 24C32 with ACK polling.
#include <Wirestream.h>

struct Eeprom24C32Traits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
  static constexpr uint32_t maxSclHz = 400000;
  static constexpr uint8_t regBytes = 2;
};

typedef wirestream::Device<wirestream::Addr7<0x50>, Eeprom24C32Traits>
    Eeprom24C32;

static const uint16_t MEMORY_ADDRESS = 0x1234;
static const uint8_t WRITE_VALUE = 0x5A;

void setup() {
  Serial.begin(115200);

  wirestream::Status status = wirestream::Bus<100000>::begin();
  if (status != wirestream::Status::Ok) {
    Serial.println("I2C bus initialization failed");
    return;
  }

  // regBytes=2 sends the memory address as 0x12, then 0x34.
  status = Eeprom24C32::writeReg(MEMORY_ADDRESS, WRITE_VALUE);
  if (status != wirestream::Status::Ok) {
    Serial.println("EEPROM write failed");
    return;
  }

  // Wait for the internal EEPROM write cycle: NACK while busy, ACK when ready.
  status = Eeprom24C32::waitReady(10000);
  if (status != wirestream::Status::Ok) {
    Serial.println("EEPROM write-cycle wait failed");
    return;
  }

  uint8_t value = 0;
  status = Eeprom24C32::readReg(MEMORY_ADDRESS, value);
  if (status != wirestream::Status::Ok) {
    Serial.println("EEPROM read failed");
    return;
  }

  Serial.print("Read back: 0x");
  Serial.println(value, HEX);
}

void loop() {}
