// Two devices share one bus while their Device traits select different SCL rates.
// Hardware operation has not been verified on a physical board.
#include <Wirestream.h>

using SharedBus = wirestream::Bus<400000>;

struct Bme280Traits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
  static constexpr uint32_t maxSclHz = 100000;
};
using Bme280 = wirestream::Device<wirestream::Addr7<0x76>, Bme280Traits,
                                  SharedBus>;

struct Pca9685Traits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 400000;
  static constexpr uint32_t maxSclHz = 400000;
};
using Pca9685 = wirestream::Device<wirestream::Addr7<0x40>, Pca9685Traits,
                                   SharedBus>;

static const uint8_t BME280_CHIP_ID_REG = 0xD0;
static const uint8_t BME280_CHIP_ID = 0x60;
static const uint8_t PCA9685_MODE1_REG = 0x00;

const char *statusName(wirestream::Status status) {
  switch (status) {
  case wirestream::Status::Ok:
    return "Ok";
  case wirestream::Status::AddrNack:
    return "AddrNack";
  case wirestream::Status::DataNack:
    return "DataNack";
  case wirestream::Status::Timeout:
    return "Timeout";
  case wirestream::Status::BusStuck:
    return "BusStuck";
  case wirestream::Status::ArbitrationLost:
    return "ArbitrationLost";
  case wirestream::Status::InvalidArg:
    return "InvalidArg";
  }
  return "Unknown";
}

void reportStatus(const char *operation, wirestream::Status status) {
  Serial.print(operation);
  Serial.print(": ");
  Serial.println(statusName(status));
}

void setup() {
  Serial.begin(115200);

  wirestream::Status status = SharedBus::begin();
  if (status != wirestream::Status::Ok) {
    reportStatus("Bus begin failed", status);
    return;
  }

  uint8_t chipId = 0;
  status = Bme280::readReg(BME280_CHIP_ID_REG, chipId);
  if (status != wirestream::Status::Ok) {
    reportStatus("BME280 chip-ID read failed", status);
    return;
  }
  if (chipId != BME280_CHIP_ID) {
    Serial.print("Unexpected BME280 chip ID: 0x");
    Serial.println(chipId, HEX);
    return;
  }
  Serial.println("BME280 chip ID: 0x60 (read at 100 kHz)");

  status = Pca9685::writeReg(PCA9685_MODE1_REG, 0x20);
  if (status != wirestream::Status::Ok) {
    reportStatus("PCA9685 MODE1 write failed", status);
    return;
  }
  Serial.println("PCA9685 MODE1 write succeeded (400 kHz)");
}

void loop() {}
