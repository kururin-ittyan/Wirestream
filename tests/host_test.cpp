// Wirestream host tests (register mock). Build via tests/run_host_tests.sh.
#include "mock_twi.h"
#include "../src/Wirestream.h"
#include "../src/WirestreamStream.h"
#include "../src/WirestreamWireCompat.h"

#include <stdio.h>
#include <string.h>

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
typedef Device<Addr10<0x1A3> > Dev10;
typedef Bus<400000, 0> NoWaitBus;
typedef Device<Addr7<0x40>, DefaultTraits, NoWaitBus> NoWaitDevice;
typedef WireCompat<Bus<>, 2> SmallWireCompat;
typedef WireCompat<NoWaitBus, 2> NoWaitWireCompat;

struct EepromTraits : DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
  static constexpr uint32_t maxSclHz = 400000;
  static constexpr uint8_t regBytes = 2;
};
typedef Device<Addr7<0x50>, EepromTraits> Eeprom;

static void resetMock(const uint8_t *script, int n) {
  mocktwi::state().reset();
  if (script) mocktwi::state().script(script, n);
}

int main() {
  // Backend / version guards.
  static_assert(WIRESTREAM_BACKEND_ID == 1, "AVR backend expected");
  static_assert(WIRESTREAM_VERSION_MAJOR == 1 &&
                    WIRESTREAM_VERSION_MINOR == 9 &&
                    WIRESTREAM_VERSION_PATCH == 3,
                "version mismatch");

  // Compile-time address constants.
  static_assert(Addr7<0x40>::slaW == 0x80, "");
  static_assert(Addr7<0x40>::slaR == 0x81, "");
  static_assert(Addr10<0x1A3>::headerW == 0xF2, "");
  static_assert(Addr10<0x1A3>::headerR == 0xF3, "");
  static_assert(Addr10<0x1A3>::low == 0xA3, "");
  static_assert(Addr10<0x1A3>::packed == 0xF2A3, "");
  static_assert(Addr10<0x000>::headerW == 0xF0, "");
  static_assert(Addr10<0x3FF>::headerW == 0xF6, "");
  static_assert(sizeof(Stream<Pca>) == 1, "Stream must not contain a buffer");
  static_assert(sizeof(PendingWrite<Pca>) == sizeof(uint64_t),
                "pending write stores only its register address");

  // Compile-time speed config (F_CPU = 16MHz).
  static_assert(detail::speedConfig(400000).twbr == 12, "");
  static_assert(detail::speedConfig(400000).prescalerBits == 0, "");
  static_assert(detail::speedConfig(400000).actualHz == 400000, "");
  static_assert(detail::speedConfig(100000).twbr == 72, "");
  static_assert(detail::speedConfig(100000).actualHz == 100000, "");
  static_assert(detail::speedConfig(10000).actualHz == 10000, "");
  static_assert(detail::speedConfig(10000).valid, "");
  static_assert(!detail::speedConfig(800000).valid, "TWBR<10 must be invalid");
  static_assert(!detail::speedConfig(1000000).valid, "");
  static_assert(!detail::speedConfig(0).valid, "zero SCL speed is invalid");
  static_assert(!detail::speedConfig(268435946UL).valid,
                "large SCL requests must not overflow AVR speed math");
  // Actual speed never exceeds the request.
  static_assert(detail::speedConfig(350000).actualHz <= 350000, "");
  static_assert(detail::speedConfig(123456).actualHz <= 123456, "");

  // Timeout conversion is monotonic and sane.
  static_assert(detail::timeoutLoops(5000) > detail::timeoutLoops(1000), "");
  static_assert(detail::timeoutLoops(0) == 1, "");
  static_assert(detail::timeoutLoops(0xFFFFFFFFUL) == 0xFFFFFFFFUL,
                "timeout loop conversion must saturate instead of wrapping");
  static_assert(detail::advanceElapsed(0xFFFFFF00UL, 0x200UL, 0xFFFFFFFFUL) ==
                    0xFFFFFFFFUL,
                "ACK-poll elapsed time must saturate instead of wrapping");

  // writeReg success.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28};
    resetMock(script, 4);
    CHECK(Bus<>::begin() == Status::Ok);
    CHECK(mocktwi::state().twbr == 12);
    CHECK(Pca::writeReg(0x00, 0x20) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 3);
    CHECK(mocktwi::state().sent[0] == 0x80);
    CHECK(mocktwi::state().sent[1] == 0x00);
    CHECK(mocktwi::state().sent[2] == 0x20);
    CHECK(mocktwi::state().stopCount == 1);
  }

  // Address NACK.
  {
    const uint8_t script[] = {0x08, 0x20};
    resetMock(script, 2);
    CHECK(Pca::writeReg(0x00, 0x20) == Status::AddrNack);
    CHECK(mocktwi::state().stopCount == 1);
  }

  // Data NACK.
  {
    const uint8_t script[] = {0x08, 0x18, 0x30};
    resetMock(script, 3);
    CHECK(Pca::writeReg(0x00, 0x20) == Status::DataNack);
  }

  // readReg with Repeated START.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x40, 0x58};
    const uint8_t recv[] = {0xAB};
    resetMock(script, 6);
    mocktwi::state().recv(recv, 1);
    uint8_t out = 0;
    CHECK(Pca::readReg(0x75, out) == Status::Ok);
    CHECK(out == 0xAB);
    CHECK(mocktwi::state().sent[2] == 0x81); // SLA+R after repeated start
    CHECK(mocktwi::state().startCount == 2);
  }

  // Burst read ACK/NACK sequence.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x40,
                              0x50, 0x50, 0x58};
    const uint8_t recv[] = {1, 2, 3};
    resetMock(script, 8);
    mocktwi::state().recv(recv, 3);
    uint8_t buf[3] = {0, 0, 0};
    CHECK(Pca::read(0x06, buf, 3) == Status::Ok);
    CHECK(buf[0] == 1 && buf[1] == 2 && buf[2] == 3);
  }

  // 10-bit write: header, low byte, register, value.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x28};
    resetMock(script, 5);
    CHECK(Dev10::writeReg(0x10, 0x5A) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 4);
    CHECK(mocktwi::state().sent[0] == 0xF2);
    CHECK(mocktwi::state().sent[1] == 0xA3);
    CHECK(mocktwi::state().sent[2] == 0x10);
    CHECK(mocktwi::state().sent[3] == 0x5A);
  }

  // 10-bit readReg: headerW, low, reg, Repeated START, headerR, data.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x10, 0x40, 0x58};
    const uint8_t recv[] = {0x77};
    resetMock(script, 7);
    mocktwi::state().recv(recv, 1);
    uint8_t out = 0;
    CHECK(Dev10::readReg(0x10, out) == Status::Ok);
    CHECK(out == 0x77);
    CHECK(mocktwi::state().sent[0] == 0xF2);
    CHECK(mocktwi::state().sent[1] == 0xA3);
    CHECK(mocktwi::state().sent[2] == 0x10);
    CHECK(mocktwi::state().sent[3] == 0xF3);
  }

  // Issue #9: a NACK on the second 10-bit address byte is an address
  // NACK, not a data NACK (the byte travels the data path on AVR).
  {
    const uint8_t script[] = {0x08, 0x18, 0x30};
    resetMock(script, 3);
    CHECK(Dev10::writeReg(0x10, 0x5A) == Status::AddrNack);
    CHECK(mocktwi::state().sentLen == 2);
    CHECK(mocktwi::state().stopCount == 1);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x30};
    resetMock(script, 3);
    uint8_t buf[1] = {0};
    CHECK(Dev10::readRaw(buf, 1) == Status::AddrNack);
  }
  // A NACK after both address bytes is still a data NACK.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x30};
    resetMock(script, 4);
    CHECK(Dev10::writeReg(0x10, 0x5A) == Status::DataNack);
  }

  // 16-bit register address (EEPROM traits) + per-device speed switch.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x28};
    resetMock(script, 5);
    CHECK(Eeprom::writeReg(0x1234, 0x99) == Status::Ok);
    CHECK(mocktwi::state().sent[1] == 0x12);
    CHECK(mocktwi::state().sent[2] == 0x34);
    CHECK(mocktwi::state().twbr == 72); // 100kHz applied for this device
  }

  // 16-bit register values use the trait's default big-endian byte order.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x28, 0x28};
    resetMock(script, 6);
    CHECK(Eeprom::writeReg16(0x1234, 0xABCD) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 5);
    CHECK(mocktwi::state().sent[1] == 0x12);
    CHECK(mocktwi::state().sent[2] == 0x34);
    CHECK(mocktwi::state().sent[3] == 0xAB);
    CHECK(mocktwi::state().sent[4] == 0xCD);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x10, 0x40,
                              0x50, 0x58};
    const uint8_t recv[] = {0xAB, 0xCD};
    resetMock(script, 8);
    mocktwi::state().recv(recv, 2);
    uint16_t out = 0;
    CHECK(Eeprom::readReg16(0x1234, out) == Status::Ok);
    CHECK(out == 0xABCD);
  }

  // writeGen burst (no buffer).
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x28, 0x28, 0x28};
    resetMock(script, 7);
    struct Gen {
      uint8_t operator()(uint16_t i) const { return (uint8_t)(0xA0 + i); }
    };
    CHECK(Pca::writeGen(0x06, 4, Gen()) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 6);
    CHECK(mocktwi::state().sent[2] == 0xA0);
    CHECK(mocktwi::state().sent[5] == 0xA3);
  }

  // writeProgmem reads each source byte and sends it after the register.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28, 0x28};
    const uint8_t data[] = {0x12, 0x34};
    resetMock(script, 5);
    CHECK(Pca::writeProgmem(0x06, data, 2) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 4);
    CHECK(mocktwi::state().sent[1] == 0x06);
    CHECK(mocktwi::state().sent[2] == 0x12);
    CHECK(mocktwi::state().sent[3] == 0x34);
  }

  // Raw transfers omit the register-address phase.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28};
    const uint8_t data[] = {0x12, 0x34};
    resetMock(script, 4);
    CHECK(Pca::writeRaw(data, 2) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 3);
    CHECK(mocktwi::state().sent[1] == 0x12);
    CHECK(mocktwi::state().sent[2] == 0x34);
  }
  {
    const uint8_t script[] = {0x08, 0x40, 0x50, 0x58};
    const uint8_t recv[] = {0x56, 0x78};
    resetMock(script, 4);
    mocktwi::state().recv(recv, 2);
    uint8_t buf[2] = {0, 0};
    CHECK(Pca::readRaw(buf, 2) == Status::Ok);
    CHECK(buf[0] == 0x56 && buf[1] == 0x78);
    CHECK(mocktwi::state().sentLen == 1);
    CHECK(mocktwi::state().sent[0] == 0x81);
  }

  // Invalid arguments.
  {
    resetMock(0, 0);
    uint8_t buf[2] = {0, 0};
    CHECK(Pca::write(0x06, buf, 0) == Status::InvalidArg);
    CHECK(Pca::write(0x06, 0, 2) == Status::InvalidArg);
    CHECK(Pca::read(0x06, 0, 2) == Status::InvalidArg);
    CHECK(mocktwi::state().startCount == 0);
  }

  // Issue #4: regBytes == 1 must reject reg > 0xFF before any transfer
  // instead of silently truncating to the low byte (wrong register).
  {
    resetMock(0, 0);
    uint8_t buf[2] = {0, 0};
    uint8_t out = 0;
    uint16_t out16 = 0;
    struct Gen {
      uint8_t operator()(uint16_t i) const { return (uint8_t)i; }
    };
    CHECK(Pca::writeReg(0x100, 0x20) == Status::InvalidArg);
    CHECK(Pca::readReg(0x1FF, out) == Status::InvalidArg);
    CHECK(Pca::writeReg16(0x100, 0x1234) == Status::InvalidArg);
    CHECK(Pca::readReg16(0x100, out16) == Status::InvalidArg);
    CHECK(Pca::write(0x100, buf, 2) == Status::InvalidArg);
    CHECK(Pca::writeGen(0x100, 2, Gen()) == Status::InvalidArg);
    CHECK(Pca::writeProgmem(0x100, buf, 2) == Status::InvalidArg);
    CHECK(Pca::read(0x100, buf, 2) == Status::InvalidArg);
    // Stream syntax goes through writeReg/readReg, so it is covered too.
    CHECK((Stream<Pca>() << reg(0x100) << (uint8_t)0x20) ==
          Status::InvalidArg);
    CHECK((Stream<Pca>() >> reg(0x100) >> out) == Status::InvalidArg);
    // Issue #10: values wider than uint16_t must not truncate to a
    // valid register (0x10000 -> 0x00, 0x10040 -> 0x40) at the call
    // boundary, for either register width or the stream syntax.
    CHECK(Pca::writeReg(0x10000, 0x20) == Status::InvalidArg);
    CHECK(Pca::readReg(0x10040, out) == Status::InvalidArg);
    CHECK(Eeprom::writeReg(0x10000, 0x20) == Status::InvalidArg);
    CHECK(Eeprom::readReg(0x1FFFF, out) == Status::InvalidArg);
    CHECK(Eeprom::write(0x10000, buf, 2) == Status::InvalidArg);
    CHECK((Stream<Pca>() << reg(0x10000) << (uint8_t)0x20) ==
          Status::InvalidArg);
    CHECK((Stream<Pca>() >> reg(0x10040) >> out) == Status::InvalidArg);
    CHECK(mocktwi::state().startCount == 0);
    CHECK(mocktwi::state().sentLen == 0);
    // Boundary: 0xFF is still a valid 1-byte register address.
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28};
    resetMock(script, 4);
    CHECK(Pca::writeReg(0xFF, 0x20) == Status::Ok);
    CHECK(mocktwi::state().sent[1] == 0xFF);
  }

  // The maximum uint16_t transfer length does not wrap its index.
  {
    resetMock(0, 0);
    uint32_t generated = 0;
    struct CountingGen {
      uint32_t *calls;
      uint8_t operator()(uint16_t) const {
        ++*calls;
        return 0x5A;
      }
    };
    CHECK(Pca::writeGen(0x00, 0xFFFF, CountingGen{&generated}) == Status::Ok);
    CHECK(generated == 0xFFFFUL);
    CHECK(mocktwi::state().stopCount == 1);
  }

  // probe + waitReady (ACK polling: NACK, then ACK).
  {
    const uint8_t script[] = {0x08, 0x20, 0x08, 0x18};
    resetMock(script, 4);
    CHECK(Pca::waitReady(5000) == Status::Ok);
  }
  {
    const uint8_t script[] = {0x08, 0x20};
    resetMock(script, 2);
    CHECK(Pca::waitReady(0) == Status::Timeout);
    CHECK(mocktwi::state().startCount == 1);
  }
  {
    const uint8_t script[] = {0x08, 0x20, 0x08, 0x20, 0x08, 0x20,
                              0x08, 0x20, 0x08, 0x20, 0x08, 0x20};
    resetMock(script, 12);
    CHECK(Pca::waitReady(100) == Status::Timeout);
  }

  // Timeout when TWINT never sets.
  {
    const uint8_t script[] = {0x08};
    resetMock(script, 1);
    mocktwi::state().stuckInt = true;
    CHECK(Pca::writeReg(0x00, 0x20) == Status::Timeout);
  }
  {
    const uint8_t script[] = {0x08};
    resetMock(script, 1);
    mocktwi::state().stuckInt = true;
    CHECK(NoWaitDevice::probe() == Status::Timeout);
    CHECK(mocktwi::state().startCount == 1);
    CHECK(mocktwi::state().twcrReads == 1);
  }

  // Bus recovery: SDA stuck, released after 3 SCL pulses.
  {
    resetMock(0, 0);
    mocktwi::state().sdaStuck = true;
    CHECK(Bus<>::recover() == Status::Ok);
    CHECK(mocktwi::state().sclPulses >= 3);
    CHECK(!mocktwi::state().sdaStuck);
  }

  // Bus recovery failure: SDA never releases.
  {
    resetMock(0, 0);
    mocktwi::state().sdaStuck = true;
    mocktwi::state().pulsesToRelease = 100;
    CHECK(Bus<>::recover() == Status::BusStuck);
    CHECK(mocktwi::state().sclPulses == 9);
  }

  // Bus end disables the TWI peripheral.
  {
    resetMock(0, 0);
    Bus<>::end();
    CHECK((uint8_t)mocktwi::state().twcr == 0);
  }

  // General Call.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28};
    resetMock(script, 3);
    CHECK(Bus<>::generalCall(0x06) == Status::Ok);
    CHECK(mocktwi::state().sent[0] == 0x00);
    CHECK(mocktwi::state().sent[1] == 0x06);
  }

  // Runtime-address API.
  {
    resetMock(0, 0);
    uint8_t out = 0;
    CHECK(runtime::probe(0x80) == Status::InvalidArg);
    CHECK(runtime::writeReg(0x100, 0, 0) == Status::InvalidArg);
    CHECK(runtime::readReg(0x100, 0, out) == Status::InvalidArg);
    // Issue #10: a wide runtime register must not truncate to 0x00.
    CHECK(runtime::writeReg(0x40, 0x100, 0) == Status::InvalidArg);
    CHECK(runtime::readReg(0x40, 0x10040, out) == Status::InvalidArg);
    CHECK(mocktwi::state().startCount == 0);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28};
    resetMock(script, 4);
    CHECK(runtime::writeReg(0x40, 0x00, 0x20) == Status::Ok);
    CHECK(mocktwi::state().sent[0] == 0x80);
  }
  {
    const uint8_t script[] = {0x08, 0x18};
    resetMock(script, 2);
    CHECK(runtime::probe(0x40) == Status::Ok);
    CHECK(mocktwi::state().sentLen == 1);
    CHECK(mocktwi::state().sent[0] == 0x80);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x40, 0x58};
    const uint8_t recv[] = {0xA5};
    resetMock(script, 6);
    mocktwi::state().recv(recv, 1);
    uint8_t out = 0;
    CHECK(runtime::readReg(0x40, 0x21, out) == Status::Ok);
    CHECK(out == 0xA5);
    CHECK(mocktwi::state().sentLen == 3);
    CHECK(mocktwi::state().sent[0] == 0x80);
    CHECK(mocktwi::state().sent[1] == 0x21);
    CHECK(mocktwi::state().sent[2] == 0x81);
    CHECK(mocktwi::state().startCount == 2);
  }

  // STOP::No keeps the bus at its current speed until a STOP completes.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x18, 0x28};
    const uint8_t payload[] = {0x5A};
    resetMock(script, 6);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::No, 100000) ==
          Status::Ok);
    const int sentBeforeMismatch = mocktwi::state().sentLen;
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 400000) ==
          Status::InvalidArg);
    CHECK(mocktwi::state().sentLen == sentBeforeMismatch);
    CHECK(Bus<>::begin() == Status::InvalidArg);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 100000) ==
          Status::Ok);
    CHECK(mocktwi::state().stopCount == 1);
  }

  // The opt-in Wire-style shim buffers only its own bounded writes and
  // delegates each transfer to the runtime raw API.
  {
    SmallWireCompat compat;
    resetMock(0, 0);
    CHECK(compat.begin() == Status::Ok);
    CHECK(compat.setClock(100000) == Status::Ok);
    CHECK(compat.setClock(1000000) == Status::InvalidArg);
    CHECK(compat.setClock(100000) == Status::Ok);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x12) == 1);
    CHECK(compat.write((uint8_t)0x34) == 1);
    CHECK(compat.endTransmission() == 0);
    CHECK(compat.lastStatus() == Status::Ok);
    CHECK(mocktwi::state().twbr == 72);
    CHECK(mocktwi::state().sent[0] == 0x80);
    CHECK(mocktwi::state().sent[1] == 0x12);
    CHECK(mocktwi::state().sent[2] == 0x34);
    CHECK(mocktwi::state().stopCount == 1);

    resetMock(0, 0);
    compat.beginTransmission(0x40);
    const uint8_t tooMany[] = {1, 2, 3};
    CHECK(compat.write(tooMany, sizeof(tooMany)) == 2);
    CHECK(compat.endTransmission() == 4);
    CHECK(compat.lastStatus() == Status::InvalidArg);
    CHECK(mocktwi::state().startCount == 0);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28};
    resetMock(script, 3);
    SmallWireCompat compat;
    CHECK(compat.begin() == Status::Ok);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x12) == 1);
    CHECK(compat.begin() == Status::InvalidArg);
    CHECK(compat.lastStatus() == Status::InvalidArg);
    CHECK(compat.endTransmission() == 0);
    CHECK(mocktwi::state().sent[1] == 0x12);
  }
  {
    const uint8_t script[] = {0x08, 0x18};
    resetMock(script, 2);
    SmallWireCompat compat;
    compat.beginTransmission(0x40);
    CHECK(compat.endTransmission() == 0);
    CHECK(mocktwi::state().sentLen == 1);
    CHECK(mocktwi::state().stopCount == 1);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x40, 0x50, 0x58};
    const uint8_t recv[] = {0xA5, 0x5A};
    resetMock(script, 7);
    mocktwi::state().recv(recv, 2);
    SmallWireCompat compat;
    CHECK(compat.setClock(100000) == Status::Ok);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission(0) == 0);
    CHECK(mocktwi::state().stopCount == 0);
    CHECK(compat.begin() == Status::InvalidArg);
    CHECK(compat.setClock(200000) == Status::InvalidArg);
    CHECK(compat.requestFrom(0x40, 3) == 2);
    CHECK(mocktwi::state().startCount == 2);
    CHECK(mocktwi::state().stopCount == 1);
    CHECK(compat.available() == 2);
    CHECK(compat.peek() == 0xA5);
    CHECK(compat.read() == 0xA5);
    CHECK(compat.read() == 0x5A);
    CHECK(compat.read() == -1);
    CHECK(compat.available() == 0);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x40, 0x58};
    const uint8_t recv[] = {0xA5};
    resetMock(script, 6);
    mocktwi::state().recv(recv, 1);
    SmallWireCompat compat;
    CHECK(compat.setClock(100000) == Status::Ok);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission(0) == 0);

    compat.beginTransmission(0x80);
    CHECK(compat.endTransmission() == 4);
    CHECK(compat.lastStatus() == Status::InvalidArg);
    CHECK(compat.setClock(200000) == Status::InvalidArg);
    CHECK(compat.requestFrom(0x40, 1) == 1);
    CHECK(compat.read() == 0xA5);
    CHECK(mocktwi::state().stopCount == 1);
  }
  {
    const uint8_t addressNack[] = {0x08, 0x20};
    resetMock(addressNack, 2);
    SmallWireCompat compat;
    compat.beginTransmission(0x40);
    CHECK(compat.endTransmission() == 2);
    CHECK(compat.lastStatus() == Status::AddrNack);

    const uint8_t dataNack[] = {0x08, 0x18, 0x30};
    resetMock(dataNack, 3);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission() == 3);
    CHECK(compat.lastStatus() == Status::DataNack);

    resetMock(0, 0);
    compat.beginTransmission(0x80);
    CHECK(compat.endTransmission() == 4);
    CHECK(compat.lastStatus() == Status::InvalidArg);

    // Issue #10: a wide address must not truncate to a valid one
    // (0x10040 -> 0x40) and reach the wrong device.
    compat.beginTransmission(0x10040);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission() == 4);
    CHECK(compat.lastStatus() == Status::InvalidArg);
    CHECK(compat.requestFrom(0x10040, 1) == 0);
    CHECK(compat.lastStatus() == Status::InvalidArg);
    CHECK(mocktwi::state().startCount == 0);
  }
  {
    // A wide quantity clamps to the buffer size instead of
    // truncating (0x10001 -> 1).
    const uint8_t script[] = {0x08, 0x40, 0x50, 0x58};
    const uint8_t recv[] = {0xA5, 0x5A};
    resetMock(script, 4);
    mocktwi::state().recv(recv, 2);
    SmallWireCompat compat;
    CHECK(compat.requestFrom(0x40, 0x10001) == 2);
    CHECK(compat.read() == 0xA5);
    CHECK(compat.read() == 0x5A);
  }
  {
    resetMock(0, 0);
    mocktwi::state().stuckInt = true;
    NoWaitWireCompat compat;
    compat.beginTransmission(0x40);
    CHECK(compat.endTransmission() == 5);
    CHECK(compat.lastStatus() == Status::Timeout);
  }

  // Stream syntax writes the register and value in one transaction.
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x28};
    resetMock(script, 4);
    const Status status =
        Stream<Pca>() << reg(0x00) << (uint8_t)0x20;
    CHECK(status == Status::Ok);
    CHECK(mocktwi::state().startCount == 1);
    CHECK(mocktwi::state().stopCount == 1);
    CHECK(mocktwi::state().sentLen == 3);
    CHECK(mocktwi::state().sent[0] == 0x80);
    CHECK(mocktwi::state().sent[1] == 0x00);
    CHECK(mocktwi::state().sent[2] == 0x20);
  }
  {
    const uint8_t script[] = {0x08, 0x20};
    resetMock(script, 2);
    const Status status =
        Stream<Pca>() << reg(0x00) << (uint8_t)0x20;
    CHECK(status == Status::AddrNack);
    CHECK(mocktwi::state().stopCount == 1);
  }
  {
    const uint8_t script[] = {0x08, 0x18, 0x28, 0x10, 0x40, 0x58};
    const uint8_t recv[] = {0xA5};
    resetMock(script, 6);
    mocktwi::state().recv(recv, 1);
    uint8_t value = 0;
    const Status status = Stream<Pca>() >> reg(0x00) >> value;
    CHECK(status == Status::Ok);
    CHECK(value == 0xA5);
    CHECK(mocktwi::state().startCount == 2);
    CHECK(mocktwi::state().stopCount == 1);
  }

  if (failures == 0) {
    printf("host_test: all checks passed\n");
    return 0;
  }
  printf("host_test: %d failure(s)\n", failures);
  return 1;
}
