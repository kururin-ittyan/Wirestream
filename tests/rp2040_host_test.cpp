// RP2040/RP2350 host tests using a peripheral-register mock.
#include "mock_i2c_rp2040.h"
#include "../src/Wirestream.h"
#include "../src/WirestreamWireCompat.h"

#include <stdio.h>

static int failures = 0;
#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
      failures++;                                                              \
    }                                                                          \
  } while (0)

using namespace wirestream;
typedef Device<Addr7<0x40> > Pca;
typedef Device<Addr7<0x41> > PcaOther;
typedef Device<Addr10<0x1A3> > TenBitDevice;

struct I2c1Pins {
  static constexpr int16_t sdaPin = 14;
  static constexpr int16_t sclPin = 15;
};
typedef Bus<100000, 5000, 1, I2c1Pins> I2c1Bus;
typedef Device<Addr7<0x40>, DefaultTraits, I2c1Bus> I2c1Device;
typedef Bus<400000, 0> ImmediateTimeoutBus;
typedef Device<Addr7<0x40>, DefaultTraits, ImmediateTimeoutBus>
    ImmediateTimeoutDevice;
typedef Bus<1000000> FastPlusBus;

struct FastPlusTraits : DefaultTraits {
  static constexpr uint32_t sclHz = 1000000;
  static constexpr uint32_t maxSclHz = 1000000;
};
typedef Device<Addr7<0x40>, FastPlusTraits, FastPlusBus> FastPlusDevice;

static void resetBus(uint8_t busNo, const uint8_t *script = 0,
                     uint8_t scriptLength = 0) {
  mockrp2040::State &s = mockrp2040::state(busNo);
  s.reset();
  if (script) {
    for (uint8_t i = 0; i < scriptLength; ++i) s.script[i] = script[i];
    s.scriptLength = scriptLength;
  }
}

int main() {
  static_assert(WIRESTREAM_BACKEND_ID == 3, "RP2040 backend expected");
  static_assert(Addr10<0x1A3>::value == 0x1A3, "");
  static_assert(detail::speedConfig(400000).valid, "");
  static_assert(detail::speedConfig(400000).actualHz <= 400000, "");
  static_assert(detail::speedConfig(100000).valid, "");
  static_assert(detail::speedConfig(10000).valid, "");
  static_assert(!detail::speedConfig(1000).valid, "");
  static_assert(detail::speedConfig(1000000).valid, "");
  static_assert(detail::speedConfig(1000000).twbr == 63, "");
  static_assert(detail::speedConfig(1000000).actualHz == 992063, "");
  static_assert(!detail::speedConfig(1000001).valid, "");
  static_assert(FastPlusBus::speed.valid, "Bus<1MHz> must compile");
  static_assert(FastPlusDevice::speed.valid,
                "Device traits may opt in to 1 MHz");
  static_assert(detail::timeoutLoops(5000) > detail::timeoutLoops(1000), "");
  static_assert(detail::timeoutLoops(0) == 1, "");

  // Default variant pins and direct I2C register initialization.
  resetBus(0);
  CHECK(Bus<400000>::begin() == Status::Ok);
  CHECK(mockrp2040::sdaPin() == 4);
  CHECK(mockrp2040::sclPin() == 5);
  CHECK((uint32_t)mockrp2040::i2c0().enable == 1);
  CHECK((uint32_t)mockrp2040::i2c0().fs_scl_hcnt ==
        (detail::speedConfig(400000).twbr * 4U) / 5U);
  CHECK(((uint32_t)mockrp2040::i2c0().con & 0x01) != 0);

  // Fast-mode Plus uses the FS timing registers with clock-derived counts.
  resetBus(0);
  CHECK(FastPlusBus::begin() == Status::Ok);
  CHECK((uint32_t)mockrp2040::i2c0().fs_scl_hcnt == 50);
  CHECK((uint32_t)mockrp2040::i2c0().fs_scl_lcnt == 76);

  // Write sends only payload bytes; address and STOP are controller commands.
  {
    const uint8_t script[] = {0, 0};
    resetBus(0, script, 2);
    CHECK(Pca::writeReg(0x06, 0xA5) == Status::Ok);
    mockrp2040::State &s = mockrp2040::state(0);
    CHECK(s.registers[mockrp2040::Tar] == 0x40);
    CHECK(s.sentCount == 2);
    CHECK(s.sent[0] == 0x06 && s.sent[1] == 0xA5);
    CHECK(s.commandCount == 2);
    CHECK((s.command[0] & 0x200) == 0);
    CHECK((s.command[1] & 0x200) != 0);
  }

  // Register read requests a repeated START and ends with a STOP.
  {
    const uint8_t script[] = {0, 0};
    resetBus(0, script, 2);
    mockrp2040::state(0).received = 0x5A;
    uint8_t out = 0;
    CHECK(Pca::readReg(0x75, out) == Status::Ok);
    CHECK(out == 0x5A);
    mockrp2040::State &s = mockrp2040::state(0);
    CHECK((s.command[0] & 0x400) == 0);
    CHECK((s.command[1] & 0x500) == 0x500);
    CHECK((s.command[1] & 0x200) != 0);
  }

  // Stop::No chains transfers, including a repeated START to a new target.
  {
    const uint8_t script[] = {0, 0, 0, 0};
    resetBus(0, script, 4);
    CHECK(Pca::writeReg(0x01, 0x11, Stop::No) == Status::Ok);
    CHECK(PcaOther::writeReg(0x02, 0x22) == Status::Ok);
    mockrp2040::State &s = mockrp2040::state(0);
    CHECK(s.registers[mockrp2040::Tar] == 0x41);
    CHECK((s.command[0] & 0x200) == 0);
    CHECK((s.command[1] & 0x200) == 0);
    CHECK((s.command[2] & 0x400) != 0);
    CHECK((s.command[3] & 0x200) != 0);
  }

  // STOP::No keeps the selected timing until a same-speed STOP completes.
  {
    const uint8_t script[] = {0, 0};
    const uint8_t payload[] = {0x5A};
    resetBus(0, script, 2);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::No, 100000) ==
          Status::Ok);
    const uint16_t commandsBeforeMismatch =
        mockrp2040::state(0).commandCount;
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 400000) ==
          Status::InvalidArg);
    CHECK(mockrp2040::state(0).commandCount == commandsBeforeMismatch);
    CHECK(Bus<>::begin() == Status::InvalidArg);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 100000) ==
          Status::Ok);
    CHECK(mockrp2040::state(0).commandCount == commandsBeforeMismatch + 1);
    CHECK((mockrp2040::state(0).command[commandsBeforeMismatch] & 0x200) != 0);
  }

  // The RP I2C controller emits the complete 10-bit address sequence.
  {
    const uint8_t script[] = {0, 0};
    resetBus(0, script, 2);
    CHECK(TenBitDevice::writeReg(0x10, 0xC3) == Status::Ok);
    mockrp2040::State &s = mockrp2040::state(0);
    CHECK(s.registers[mockrp2040::Tar] == 0x1A3);
    CHECK((s.registers[mockrp2040::Con] & 0x10) != 0);
    CHECK(s.sentCount == 2 && s.sent[0] == 0x10 && s.sent[1] == 0xC3);
  }
  {
    const uint8_t script[] = {0, 0};
    resetBus(0, script, 2);
    mockrp2040::state(0).received = 0x77;
    uint8_t out = 0;
    CHECK(TenBitDevice::readReg(0x10, out) == Status::Ok);
    CHECK(out == 0x77);
    mockrp2040::State &s = mockrp2040::state(0);
    CHECK(s.registers[mockrp2040::Tar] == 0x1A3);
    CHECK((s.registers[mockrp2040::Con] & 0x10) != 0);
    CHECK((s.command[1] & 0x500) == 0x500);
  }

  // Address NACK, data NACK and an incomplete FIFO command stay distinct.
  {
    const uint8_t script[] = {1};
    resetBus(0, script, 1);
    CHECK(Pca::probe() == Status::AddrNack);
  }
  {
    const uint8_t script[] = {0, 2};
    resetBus(0, script, 2);
    CHECK(Pca::writeReg(0x06, 0xA5) == Status::DataNack);
  }
  {
    const uint8_t script[] = {0};
    const uint8_t payload[] = {0x5A};
    resetBus(0, script, 1);
    mockrp2040::state(0).stopTimedOut = true;
    CHECK(ImmediateTimeoutDevice::writeRaw(payload, 1) == Status::Timeout);
    CHECK((uint32_t)mockrp2040::i2c0().enable == 1);
    CHECK(!detail::transactionActive());
  }
  {
    const uint8_t payload[] = {0x5A};
    resetBus(0);
    mockrp2040::state(0).txFifoNotReady = true;
    CHECK(ImmediateTimeoutDevice::writeRaw(payload, 1) == Status::Timeout);
    CHECK(mockrp2040::state(0).statusReads == 1);
  }
  {
    const uint8_t script[] = {3};
    resetBus(0, script, 1);
    CHECK(Pca::writeReg(0x06, 0xA5) == Status::Timeout);
  }

  // Recovery pulses SCL at most nine times and restores the I2C function.
  {
    resetBus(0);
    mockrp2040::state(0).sdaStuck = true;
    CHECK(Bus<400000>::recover() == Status::Ok);
    CHECK(mockrp2040::state(0).sclPulses >= 3);
    CHECK(!mockrp2040::state(0).sdaStuck);
    CHECK(mockrp2040::sdaFunction() == GPIO_FUNC_I2C);
  }
  {
    resetBus(0);
    mockrp2040::state(0).sdaStuck = true;
    mockrp2040::state(0).pulsesToRelease = 100;
    CHECK(Bus<400000>::recover() == Status::BusStuck);
    CHECK(mockrp2040::state(0).sclPulses == 9);
  }

  // I2C1 and its custom pin traits select the second hardware peripheral.
  {
    resetBus(0);
    uint8_t out = 0;
    CHECK(runtime::probe(0x80) == Status::InvalidArg);
    CHECK(runtime::writeReg(0x100, 0, 0) == Status::InvalidArg);
    CHECK(runtime::readReg(0x100, 0, out) == Status::InvalidArg);
    CHECK(mockrp2040::state(0).commandCount == 0);
  }
  {
    mockrp2040::state(0).sdaStuck = false;
    resetBus(1);
    CHECK(I2c1Bus::begin() == Status::Ok);
    CHECK(mockrp2040::sdaPin() == 14);
    CHECK(mockrp2040::sclPin() == 15);
    const uint8_t script[] = {0};
    resetBus(1, script, 1);
    CHECK(I2c1Device::probe() == Status::Ok);
    CHECK(mockrp2040::state(1).registers[mockrp2040::Tar] == 0x40);
    CHECK(mockrp2040::state(1).commandCount == 1);
    CHECK((mockrp2040::state(1).command[0] & 0x300) == 0x300);
  }
  {
    const uint8_t script[] = {0, 0, 0};
    resetBus(0, script, 3);
    mockrp2040::state(0).received = 0x9C;
    WireCompat<> compat;
    CHECK(compat.begin() == Status::Ok);
    CHECK(compat.setClock(100000) == Status::Ok);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission(0) == 0);
    CHECK(compat.requestFrom(0x40, 1, 0) == 1);
    CHECK(compat.read() == 0x9C);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x02) == 1);
    CHECK(compat.endTransmission() == 0);
    const mockrp2040::State &s = mockrp2040::state(0);
    CHECK(s.commandCount == 3);
    CHECK((s.command[0] & 0x200) == 0);
    CHECK((s.command[1] & 0x400) != 0 && (s.command[1] & 0x200) == 0);
    CHECK((s.command[2] & 0x400) != 0 && (s.command[2] & 0x200) != 0);
  }

  if (failures == 0) {
    printf("rp2040_host_test: all checks passed\n");
    return 0;
  }
  printf("rp2040_host_test: %d failure(s)\n", failures);
  return 1;
}
