#include <Wirestream.h>

struct BenchmarkTraits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
};

typedef wirestream::Bus<100000, 5000> BenchmarkBus;
typedef wirestream::Device<wirestream::Addr7<0x40>, BenchmarkTraits,
                           BenchmarkBus>
    Pca9685;

static const uint8_t kMode1Register = 0x00;
static const uint8_t kMode1Value = 0x20;

volatile uint8_t benchmarkReadback = 0;

void setup() {
  if (BenchmarkBus::begin() != wirestream::Status::Ok) return;
  if (Pca9685::writeReg(kMode1Register, kMode1Value) !=
      wirestream::Status::Ok) {
    return;
  }

  uint8_t value = 0;
  if (Pca9685::readReg(kMode1Register, value) == wirestream::Status::Ok) {
    benchmarkReadback = value;
  }
}

void loop() {}
