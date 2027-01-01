// ESP32 backend tests using the ESP-IDF I2C master driver mock.
#include "mock_i2c_esp32.h"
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

struct SlowTraits : DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
  // The 0x1234 register cases below need a 2-byte register address;
  // with regBytes == 1 they are InvalidArg since 1.9.2 (Issue #4).
  static constexpr uint8_t regBytes = 2;
};
typedef Device<Addr7<0x50>, SlowTraits> SlowDevice;

struct CustomPins {
  static constexpr int16_t sdaPin = 8;
  static constexpr int16_t sclPin = 9;
};
typedef Bus<100000, 2500, 1, CustomPins> CustomBus;
typedef Device<Addr7<0x40>, DefaultTraits, CustomBus> CustomDevice;
typedef Bus<400000, 0> NoWaitBus;
typedef Device<Addr7<0x40>, DefaultTraits, NoWaitBus> NoWaitDevice;
typedef Bus<1000000, 0> FastPlusBus;

struct FastPlusTraits : DefaultTraits {
  static constexpr uint32_t sclHz = 1000000;
  static constexpr uint32_t maxSclHz = 1000000;
};
typedef Device<Addr7<0x40>, FastPlusTraits, FastPlusBus> FastPlusDevice;

static void resetMock() { mockesp32::reset(); }

int main() {
  static_assert(WIRESTREAM_BACKEND_ID == 4, "ESP32 backend expected");
  static_assert(detail::speedConfig(400000).valid, "");
  static_assert(detail::speedConfig(400000).actualHz == 400000, "");
  static_assert(detail::speedConfig(1000000).valid, "");
  static_assert(detail::speedConfig(1000000).actualHz == 1000000, "");
  static_assert(!detail::speedConfig(1000001).valid, "");
  static_assert(FastPlusBus::speed.valid, "Bus<1MHz> must compile");
  static_assert(detail::timeoutLoops(5000) > detail::timeoutLoops(1000), "");
  static_assert(detail::espTimeoutMs(2500) == 3, "");
  static_assert(detail::espTimeoutMs(0) == 0, "");
  static_assert(detail::timeoutLoops(0) == 1, "");

  resetMock();
  CHECK(Bus<>::begin() == Status::Ok);
  CHECK(mockesp32::state().busCreates == 1);
  CHECK(mockesp32::state().buses[0].config.sda_io_num == 21);
  CHECK(mockesp32::state().buses[0].config.scl_io_num == 22);
  CHECK(mockesp32::state().buses[0].config.flags.enable_internal_pullup == 0);

  // 7-bit writes use the caller's payload directly and produce a STOP.
  CHECK(Pca::writeReg(0x06, 0xA5) == Status::Ok);
  CHECK(mockesp32::state().deviceCreates == 1);
  CHECK(mockesp32::state().devices[0].config.device_address == 0x40);
  CHECK(mockesp32::state().devices[0].config.dev_addr_length ==
        I2C_ADDR_BIT_LEN_7);
  CHECK(mockesp32::state().devices[0].config.scl_speed_hz == 400000);
  CHECK(mockesp32::state().events[0].type == mockesp32::Start);
  CHECK(mockesp32::state().events[0].value == 0x40);
  CHECK(mockesp32::state().events[1].value == 0x06);
  CHECK(mockesp32::state().events[2].value == 0xA5);
  CHECK(mockesp32::state().events[3].type == mockesp32::Stop);

  // Register reads use a repeated START and NACK the final byte.
  {
    uint8_t bytes[2] = {0, 0};
    CHECK(Pca::read(0x20, bytes, 2) == Status::Ok);
    CHECK(bytes[0] == 0x5A && bytes[1] == 0x5A);
    mockesp32::State &s = mockesp32::state();
    const uint8_t n = s.eventCount;
    CHECK(s.events[n - 6].type == mockesp32::Start);
    CHECK(s.events[n - 5].type == mockesp32::Write);
    CHECK(s.events[n - 4].type == mockesp32::Start);
    CHECK(s.events[n - 3].type == mockesp32::Read);
    CHECK(s.events[n - 2].type == mockesp32::Read);
    CHECK(s.events[n - 2].value == I2C_NACK_VAL);
    CHECK(s.events[n - 2].count == 1);
    CHECK(s.events[n - 1].type == mockesp32::Stop);
  }

  // STOP::No omits the STOP command and 16-bit registers retain byte order.
  {
    const uint8_t data[] = {0xAA, 0xBB};
    CHECK(SlowDevice::write(0x1234, data, 2, Stop::No) == Status::Ok);
    mockesp32::State &s = mockesp32::state();
    CHECK(s.devices[1].config.scl_speed_hz == 100000);
    CHECK(s.events[s.eventCount - 1].type == mockesp32::Write);
    CHECK(s.events[s.eventCount - 1].value == 0xBB);
  }
  CHECK(SlowDevice::writeReg(0x1234, 0xCC) == Status::Ok);
  // Issue #4: regBytes == 1 rejects reg > 0xFF before any transfer.
  {
    const uint8_t before = mockesp32::state().eventCount;
    CHECK(Pca::writeReg(0x100, 0xCC) == Status::InvalidArg);
    // Issue #10: a wide register must not truncate to a valid one.
    CHECK(Pca::writeReg(0x10000, 0xCC) == Status::InvalidArg);
    CHECK(SlowDevice::writeReg(0x10000, 0xCC) == Status::InvalidArg);
    CHECK(mockesp32::state().eventCount == before);
  }

  // 10-bit address mode is configured natively by ESP-IDF.
  CHECK(TenBit::writeReg(0x10, 0xC3) == Status::Ok);
  CHECK(mockesp32::state().devices[2].config.device_address == 0x1A3);
  CHECK(mockesp32::state().devices[2].config.dev_addr_length ==
        I2C_ADDR_BIT_LEN_10);
  uint8_t tenBitValue = 0;
  CHECK(TenBit::readReg(0x10, tenBitValue) == Status::Ok);
  CHECK(tenBitValue == 0x5A);
  CHECK(TenBit::probe() == Status::Ok);
  CHECK(Pca::probe() == Status::Ok);

  // Generator and PROGMEM helpers retain the shared API.
  {
    struct Gen {
      uint8_t operator()(uint16_t i) const {
        return (uint8_t)(0x80 + i);
      }
    };
    CHECK(Pca::writeGen(0x30, 3, Gen()) == Status::Ok);
    const uint8_t before = mockesp32::state().eventCount;
    CHECK(Pca::writeGen(0x30, 257, Gen()) == Status::InvalidArg);
    CHECK(mockesp32::state().eventCount == before);
    const uint8_t data[] = {0x12, 0x34};
    CHECK(Pca::writeProgmem(0x30, data, 2) == Status::Ok);
  }

  // Driver timeout/NACK errors map to public statuses.
  const uint8_t resetsBeforeErrors = mockesp32::state().resetCount;
  mockesp32::state().nextError = ESP_ERR_TIMEOUT;
  CHECK(Pca::probe() == Status::Timeout);
  CHECK(mockesp32::state().resetCount == resetsBeforeErrors + 1);
  mockesp32::state().nextError = ESP_ERR_INVALID_RESPONSE;
  uint8_t val = 0;
  CHECK(Pca::readRaw(&val, 1) == Status::AddrNack);
  CHECK(mockesp32::state().resetCount == resetsBeforeErrors + 2);
  mockesp32::state().nextError = ESP_ERR_TIMEOUT;
  mockesp32::state().resetError = ESP_ERR_INVALID_STATE;
  CHECK(Pca::probe() == Status::BusStuck);
  mockesp32::state().resetError = ESP_OK;
  CHECK(runtime::probe<>(0x80) == Status::InvalidArg);
  const uint8_t eventsBeforeInvalidAddress = mockesp32::state().eventCount;
  CHECK(runtime::writeReg<>(0x100, 0, 0) == Status::InvalidArg);
  CHECK(runtime::readReg<>(0x100, 0, val) == Status::InvalidArg);
  CHECK(runtime::writeReg<>(0x40, 0x100, 0) == Status::InvalidArg);
  CHECK(runtime::readReg<>(0x40, 0x10040, val) == Status::InvalidArg);
  CHECK(mockesp32::state().eventCount == eventsBeforeInvalidAddress);

  // Runtime addressing explicitly transmits the 7-bit address.
  CHECK(runtime::writeReg<>(0x42, 0x01, 0x99) == Status::Ok);
  CHECK(mockesp32::state().events[mockesp32::state().eventCount - 4].value ==
        (0x42 << 1));
  {
    mockesp32::State &s = mockesp32::state();
    const uint8_t firstEvent = s.eventCount;
    uint8_t rawBytes[2] = {0, 0};
    CHECK(runtime::readRaw<>(0x45, rawBytes, 2) == Status::Ok);
    CHECK(rawBytes[0] == 0x5A && rawBytes[1] == 0x5A);
    CHECK(s.eventCount == firstEvent + 5);
    CHECK(s.events[firstEvent + 2].type == mockesp32::Read);
    CHECK(s.events[firstEvent + 2].value == I2C_ACK_VAL);
    CHECK(s.events[firstEvent + 2].count == 1);
    CHECK(s.events[firstEvent + 3].type == mockesp32::Read);
    CHECK(s.events[firstEvent + 3].value == I2C_NACK_VAL);
    CHECK(s.events[firstEvent + 3].count == 1);
  }
  {
    mockesp32::State &s = mockesp32::state();
    const uint8_t payload[] = {0x5A};
    s.eventCount = 0;
    const uint8_t firstEvent = s.eventCount;
    CHECK(runtime::writeRaw<>(0x46, payload, 1, Stop::No, 100000) ==
          Status::Ok);
    const uint8_t afterNoStop = s.eventCount;
    CHECK(afterNoStop > firstEvent);
    CHECK(runtime::writeRaw<>(0x46, payload, 1, Stop::Yes, 400000) ==
          Status::InvalidArg);
    CHECK(s.eventCount == afterNoStop);
    CHECK(Bus<>::begin() == Status::InvalidArg);
    CHECK(runtime::writeRaw<>(0x46, payload, 1, Stop::Yes, 100000) ==
          Status::Ok);
    CHECK(s.events[s.eventCount - 1].type == mockesp32::Stop);
  }
  {
    WireCompat<> compat;
    CHECK(compat.begin() == Status::Ok);
    CHECK(compat.setClock(100000) == Status::Ok);
    compat.beginTransmission(0x44);
    CHECK(compat.write((uint8_t)0x12) == 1);
    CHECK(compat.endTransmission(0) == 0);
    CHECK(mockesp32::state().devices[mockesp32::state().deviceCount - 1]
              .config.scl_speed_hz == 100000);
    CHECK(mockesp32::state().events[mockesp32::state().eventCount - 1].type ==
          mockesp32::Write);
    const uint8_t stopsBeforeRead = mockesp32::state().eventCount;
    CHECK(compat.requestFrom(0x44, 1) == 1);
    CHECK(compat.read() == 0x5A);
    CHECK(mockesp32::state().events[stopsBeforeRead].type == mockesp32::Start);
    CHECK(mockesp32::state().events[mockesp32::state().eventCount - 1].type ==
          mockesp32::Stop);
    const uint8_t twoByteReadStart = mockesp32::state().eventCount;
    CHECK(compat.requestFrom(0x44, 2) == 2);
    CHECK(compat.read() == 0x5A && compat.read() == 0x5A);
    CHECK(mockesp32::state().events[twoByteReadStart + 2].type ==
          mockesp32::Read);
    CHECK(mockesp32::state().events[twoByteReadStart + 2].value == I2C_ACK_VAL);
    CHECK(mockesp32::state().events[twoByteReadStart + 3].type ==
          mockesp32::Read);
    CHECK(mockesp32::state().events[twoByteReadStart + 3].value ==
          I2C_NACK_VAL);
  }

  // Pin traits, bus recovery and teardown.
  CHECK(CustomBus::begin(true) == Status::Ok);
  CHECK(mockesp32::state().buses[1].config.sda_io_num == 8);
  CHECK(mockesp32::state().buses[1].config.scl_io_num == 9);
  CHECK(mockesp32::state().buses[1].config.flags.enable_internal_pullup ==
        1);
  const uint8_t customDeviceIndex = mockesp32::state().deviceCount;
  CHECK(CustomDevice::writeReg(0x01, 0x02) == Status::Ok);
  CHECK(mockesp32::state().devices[customDeviceIndex].config.scl_speed_hz ==
        400000);
  CHECK(mockesp32::state().devices[customDeviceIndex].config.scl_wait_us ==
        2500);
  CHECK(NoWaitDevice::probe() == Status::Ok);
  CHECK(mockesp32::state().lastTimeoutMs == 0);
  // Issue #7: begin() with a different pull-up setting on an existing
  // bus must not silently keep the old setting; the bus is recreated
  // with the requested setting and devices are re-created lazily.
  {
    const uint8_t createsBefore = mockesp32::state().busCreates;
    const uint8_t deletionsBefore = mockesp32::state().deletions;
    const uint8_t deviceCreatesBefore = mockesp32::state().deviceCreates;
    CHECK(CustomBus::begin() == Status::Ok);
    CHECK(mockesp32::state().busCreates == createsBefore + 1);
    CHECK(mockesp32::state().deletions == deletionsBefore + 1);
    mockesp32::Bus &recreated =
        mockesp32::state().buses[mockesp32::state().busCreates - 1];
    CHECK(recreated.config.sda_io_num == 8);
    CHECK(recreated.config.scl_io_num == 9);
    CHECK(recreated.config.flags.enable_internal_pullup == 0);
    CHECK(CustomDevice::writeReg(0x01, 0x02) == Status::Ok);
    CHECK(mockesp32::state().deviceCreates == deviceCreatesBefore + 1);
    CHECK(mockesp32::state()
              .devices[mockesp32::state().deviceCount - 1]
              .bus == &recreated);
    // Same setting again: no recreation.
    CHECK(CustomBus::begin() == Status::Ok);
    CHECK(mockesp32::state().busCreates == createsBefore + 1);
    // recover(true) also applies the requested setting.
    CHECK(CustomBus::recover(true) == Status::Ok);
    CHECK(mockesp32::state().busCreates == createsBefore + 2);
    CHECK(mockesp32::state()
              .buses[mockesp32::state().busCreates - 1]
              .config.flags.enable_internal_pullup == 1);
    CHECK(CustomDevice::writeReg(0x01, 0x02) == Status::Ok);
  }
  const uint8_t resetsBeforeRecovery = mockesp32::state().resetCount;
  mockesp32::state().gpioHigh[8] = false;
  CHECK(CustomBus::begin(true) == Status::Ok);
  CHECK(mockesp32::state().resetCount == resetsBeforeRecovery + 1);
  mockesp32::state().gpioHigh[8] = false;
  mockesp32::state().resetReleasesBus = false;
  CHECK(CustomBus::recover() == Status::BusStuck);
  mockesp32::state().resetReleasesBus = true;
  {
    const uint8_t deletionsBeforeEnd = mockesp32::state().deletions;
    CustomBus::end();
    CHECK(mockesp32::state().deletions == deletionsBeforeEnd + 1);
    Bus<>::end();
    CHECK(mockesp32::state().deletions == deletionsBeforeEnd + 2);
  }

  // The IDF master-device configuration accepts 1 MHz Fast-mode Plus.
  resetMock();
  // Issue #7: a transfer auto-creates the bus without internal
  // pull-ups; a later begin(true) must enable them (by recreation),
  // not report success while leaving them off.
  CHECK(FastPlusDevice::writeReg(0x00, 0x20) == Status::Ok);
  CHECK(mockesp32::state().buses[0].config.flags.enable_internal_pullup ==
        0);
  CHECK(FastPlusBus::begin(true) == Status::Ok);
  CHECK(mockesp32::state().busCreates == 2);
  CHECK(mockesp32::state().buses[1].config.flags.enable_internal_pullup ==
        1);
  CHECK(FastPlusDevice::writeReg(0x00, 0x20) == Status::Ok);
  CHECK(mockesp32::state().devices[mockesp32::state().deviceCount - 1]
            .config.scl_speed_hz == 1000000);
  FastPlusBus::end();

  if (failures == 0) {
    printf("esp32_host_test: all checks passed\n");
    return 0;
  }
  printf("esp32_host_test: %d failure(s)\n", failures);
  return 1;
}
