// Renesas RA IIC backend tests using the driver/register-operation mock.
#include "mock_iic_renesas.h"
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
typedef Device<Addr10<0x1A3> > TenBit;
typedef Bus<400000, 0> NoWaitBus;
typedef Device<Addr7<0x40>, DefaultTraits, NoWaitBus> NoWaitDevice;

struct CustomPins {
  static constexpr int16_t sdaPin = 8;
  static constexpr int16_t sclPin = 9;
};
typedef Bus<100000, 2500, 1, CustomPins> CustomBus;
typedef Device<Addr7<0x40>, DefaultTraits, CustomBus> CustomDevice;

struct OutOfRangePins {
  static constexpr int16_t sdaPin = 22; // == mock PINS_COUNT
  static constexpr int16_t sclPin = 9;
};
typedef Bus<100000, 2500, 2, OutOfRangePins> OutOfRangeBus;

static void clearEvents() { mockrenesas::state().eventCount = 0; }

static uint8_t findEvent(mockrenesas::EventType type, uint8_t from = 0) {
  mockrenesas::State &s = mockrenesas::state();
  for (uint8_t i = from; i < s.eventCount; ++i) {
    if (s.events[i].type == type) return i;
  }
  return 255;
}

static uint8_t findLastEvent(mockrenesas::EventType type) {
  mockrenesas::State &s = mockrenesas::state();
  for (uint8_t i = s.eventCount; i > 0; --i) {
    if (s.events[i - 1].type == type) return (uint8_t)(i - 1);
  }
  return 255;
}

int main() {
  static_assert(WIRESTREAM_BACKEND_ID == 5, "Renesas backend expected");
  static_assert(detail::speedConfig(100000).valid, "");
  static_assert(detail::speedConfig(400000).valid, "");
  static_assert(detail::speedConfig(400000).actualHz == 400000, "");
  static_assert(!detail::speedConfig(99999).valid, "");
  static_assert(!detail::speedConfig(400001).valid, "");
  static_assert(!detail::speedConfig(1000000).valid,
                "RA4M1 core disables Fast-mode Plus");
  static_assert(detail::timeoutLoops(5000) > detail::timeoutLoops(1000), "");
  static_assert(detail::timeoutLoops(0) == 1, "");
  static_assert(Addr10<0x1A3>::headerW == 0xF2, "");
  static_assert(Addr10<0x1A3>::headerR == 0xF3, "");

  mockrenesas::state().reset();
  CHECK(Bus<>::begin() == Status::Ok);
  CHECK(mockrenesas::state().busNo == 0);
  CHECK(mockrenesas::state().sdaPin == 18);
  CHECK(mockrenesas::state().sclPin == 19);
  CHECK(mockrenesas::state().speedHz == 400000);

  const uint8_t ensureCallsBeforeAbort = mockrenesas::state().ensureCalls;
  mockrenesas::state().nextWriteResult = mockrenesas::Timeout;
  CHECK(NoWaitDevice::writeRaw((const uint8_t *)"\x01", 1) ==
        Status::Timeout);
  CHECK(mockrenesas::state().lastLoops == 1);
  CHECK(findEvent(mockrenesas::Reset) != 255);
  CHECK(mockrenesas::state().ensureCalls == ensureCallsBeforeAbort + 2);

  clearEvents();
  const uint8_t ensureCallsBeforeReset = mockrenesas::state().ensureCalls;
  mockrenesas::state().ensureResult = mockrenesas::BusStuck;
  CHECK(detail::twiReset() == Status::BusStuck);
  CHECK(findEvent(mockrenesas::Reset) != 255);
  CHECK(mockrenesas::state().ensureCalls == ensureCallsBeforeReset + 1);
  mockrenesas::state().ensureResult = mockrenesas::Ok;
  CHECK(detail::twiReset() == Status::Ok);

  // The byte-stream path preserves one start, caller data, and a final stop.
  clearEvents();
  CHECK(Pca::writeReg(0x06, 0xA5) == Status::Ok);
  mockrenesas::State &s = mockrenesas::state();
  CHECK(s.events[0].type == mockrenesas::Start);
  CHECK(s.events[1].type == mockrenesas::Write);
  CHECK(s.events[1].value == 0x80 && s.events[1].flag);
  CHECK(s.events[2].value == 0x06 && !s.events[2].flag);
  CHECK(s.events[3].value == 0xA5 && !s.events[3].flag);
  CHECK(findEvent(mockrenesas::Stop) != 255);

  // Ten-bit addresses are emitted as the standard header and low byte.
  clearEvents();
  CHECK(TenBit::writeReg(0x10, 0xC3) == Status::Ok);
  CHECK(s.events[1].value == 0xF2);
  CHECK(s.events[2].value == 0xA3);
  CHECK(s.events[1].flag && s.events[2].flag);

  // Reads issue repeated START and write directly into the caller's buffer.
  clearEvents();
  uint8_t bytes[3] = {0, 0, 0};
  CHECK(Pca::read(0x20, bytes, 3) == Status::Ok);
  CHECK(bytes[0] == 0x5A && bytes[1] == 0x5B && bytes[2] == 0x5C);
  CHECK(s.events[0].type == mockrenesas::Start);
  CHECK(s.events[3].type == mockrenesas::Start);
  CHECK(s.events[3].flag);
  CHECK(findEvent(mockrenesas::Read) != 255);

  clearEvents();
  uint8_t tenBitValue = 0;
  CHECK(TenBit::readRaw(&tenBitValue, 1) == Status::Ok);
  CHECK(tenBitValue == 0x5A);
  CHECK(s.events[1].value == 0xF2 && s.events[2].value == 0xA3);
  CHECK(s.events[3].type == mockrenesas::Start && s.events[3].flag);
  CHECK(s.events[4].value == 0xF3);

  // Generator writes stay streaming; Stop::No chains with a repeated START.
  clearEvents();
  struct Generator {
    uint8_t operator()(uint16_t i) const { return (uint8_t)(0xA0 + i); }
  };
  CHECK(Pca::writeGen(0x30, 3, Generator(), Stop::No) == Status::Ok);
  CHECK(findEvent(mockrenesas::Stop) == 255);
  CHECK(Pca::writeRaw((const uint8_t *)"\x11", 1) == Status::Ok);
  CHECK(s.events[findLastEvent(mockrenesas::Start)].flag);

  // Address NACK and timeout are surfaced and timeout resets the peripheral.
  mockrenesas::state().nextWriteResult = mockrenesas::AddrNack;
  CHECK(Pca::writeRaw((const uint8_t *)"\x33", 1) == Status::AddrNack);
  mockrenesas::state().nextWriteResult = mockrenesas::Timeout;
  clearEvents();
  CHECK(Pca::writeRaw((const uint8_t *)"\x44", 1) == Status::Timeout);
  CHECK(findEvent(mockrenesas::Reset) != 255);

  clearEvents();
  mockrenesas::state().nextStopResult = mockrenesas::Timeout;
  CHECK(Pca::writeRaw((const uint8_t *)"\x55", 1) == Status::Timeout);
  CHECK(findEvent(mockrenesas::Reset) != 255);
  CHECK(!mockrenesas::state().active);

  clearEvents();
  uint8_t runtimeValue = 0;
  CHECK(runtime::probe(0x80) == Status::InvalidArg);
  CHECK(runtime::writeReg(0x100, 0, 0) == Status::InvalidArg);
  CHECK(runtime::readReg(0x100, 0, runtimeValue) == Status::InvalidArg);
  CHECK(mockrenesas::state().eventCount == 0);

  {
    const uint8_t payload[] = {0x5A};
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::No, 100000) ==
          Status::Ok);
    const uint8_t eventsBeforeMismatch = mockrenesas::state().eventCount;
    CHECK(mockrenesas::state().active);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 400000) ==
          Status::InvalidArg);
    CHECK(mockrenesas::state().eventCount == eventsBeforeMismatch);
    CHECK(Bus<>::begin() == Status::InvalidArg);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 100000) ==
          Status::Ok);
    CHECK(!mockrenesas::state().active);
    CHECK(findLastEvent(mockrenesas::Stop) != 255);
  }

  {
    WireCompat<> compat;
    CHECK(compat.begin() == Status::Ok);
    CHECK(compat.setClock(100000) == Status::Ok);
    clearEvents();
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission(0) == 0);
    CHECK(mockrenesas::state().active);
    CHECK(findEvent(mockrenesas::Stop) == 255);
    CHECK(compat.requestFrom(0x40, 1, 0) == 1);
    CHECK(compat.read() == 0x5A);
    CHECK(mockrenesas::state().active);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x02) == 1);
    CHECK(compat.endTransmission() == 0);
    CHECK(mockrenesas::state().events[findLastEvent(mockrenesas::Start)].flag);
    CHECK(findEvent(mockrenesas::Stop) != 255);
  }

  // Bus traits select alternative pins/channel and recovery is available.
  CHECK(CustomBus::begin() == Status::Ok);
  CHECK(s.busNo == 1 && s.sdaPin == 8 && s.sclPin == 9);
  CHECK(CustomDevice::writeReg(0x01, 0x02) == Status::Ok);
  s.pinHigh[8] = false;
  clearEvents();
  CHECK(CustomBus::recover() == Status::Ok);
  CHECK(findEvent(mockrenesas::Recover) != 255);

  // Pin range is a runtime check on Renesas (PINS_COUNT is not a
  // constant expression on renesas_uno), so begin() must reject it.
  CHECK(OutOfRangeBus::begin() == Status::InvalidArg);

  Bus<>::end();
  CHECK(findEvent(mockrenesas::Close) != 255);

  if (failures == 0) {
    printf("renesas_host_test: all checks passed\n");
    return 0;
  }
  printf("renesas_host_test: %d failure(s)\n", failures);
  return 1;
}
