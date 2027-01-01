// ATmega4809 TWI0 host tests. Build via tests/run_host_tests.sh.
#include "mock_twi_megaavr.h"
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
typedef Device<Addr10<0x1A3> > Dev10;
typedef Bus<400000, 0> NoWaitBus;
typedef Device<Addr7<0x40>, DefaultTraits, NoWaitBus> NoWaitDevice;
typedef Bus<1000000, 0> FastPlusBus;

struct FastPlusTraits : DefaultTraits {
  static constexpr uint32_t sclHz = 1000000;
  static constexpr uint32_t maxSclHz = 1000000;
};
typedef Device<Addr7<0x40>, FastPlusTraits, FastPlusBus> FastPlusDevice;

static void resetMock(const uint8_t *script, int n) {
  megaavr_mock::state().reset();
  if (script) megaavr_mock::state().script(script, n);
}

int main() {
  static_assert(WIRESTREAM_BACKEND_ID == 2, "megaAVR backend expected");
  static_assert(Addr7<0x40>::slaW == 0x80, "");
  static_assert(Addr10<0x1A3>::headerW == 0xF2, "");
  static_assert(detail::speedConfig(400000).twbr == 13, "");
  static_assert(detail::speedConfig(400000).actualHz <= 400000, "");
  static_assert(detail::speedConfig(100000).twbr == 67, "");
  static_assert(detail::speedConfig(1000000).valid, "");
  static_assert(detail::speedConfig(1000000).twbr == 3, "");
  static_assert(detail::speedConfig(1000000).actualHz == 892857, "");
  static_assert(FastPlusBus::speed.valid, "Bus<1MHz> must compile");
  static_assert(!detail::speedConfig(10000).valid,
                "MBAUD cannot represent this low SCL speed");
  static_assert(detail::timeoutLoops(5000) > detail::timeoutLoops(1000), "");
  static_assert(detail::timeoutLoops(0) == 1, "");

  // Bus initialization applies the compile-time baud and enables TWI0.
  {
    resetMock(0, 0);
    CHECK(Bus<400000>::begin() == Status::Ok);
    CHECK(megaavr_mock::state().mbaud == 13);
    CHECK((megaavr_mock::state().ctrla & TWI_FMPEN_bm) == 0);
    CHECK(megaavr_mock::state().mctrla == TWI_ENABLE_bm);
  }

  // Fast-mode Plus enables the peripheral FMPEN bit and programs its baud.
  {
    resetMock(0, 0);
    CHECK(FastPlusBus::begin() == Status::Ok);
    CHECK(megaavr_mock::state().mbaud == FastPlusBus::twbr);
    CHECK(megaavr_mock::state().ctrla & TWI_FMPEN_bm);
    CHECK(FastPlusDevice::writeReg(0x00, 0x20) == Status::Ok);
    CHECK(megaavr_mock::state().ctrla & TWI_FMPEN_bm);
    CHECK(Pca::writeReg(0x00, 0x20) == Status::Ok);
    CHECK((megaavr_mock::state().ctrla & TWI_FMPEN_bm) == 0);
  }

  // Register write uses MADDR for SLA+W and MDATA for register/data.
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_WIF_bm};
    resetMock(script, 3);
    CHECK(Pca::writeReg(0x06, 0xA5) == Status::Ok);
    CHECK(megaavr_mock::state().sentLen == 3);
    CHECK(megaavr_mock::state().sent[0] == 0x80);
    CHECK(megaavr_mock::state().sent[1] == 0x06);
    CHECK(megaavr_mock::state().sent[2] == 0xA5);
    CHECK(megaavr_mock::state().stopCount == 1);
  }

  // Buffered burst write uses the same register/data stream on TWI0.
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_WIF_bm,
                              TWI_WIF_bm};
    const uint8_t data[] = {0x12, 0x34};
    resetMock(script, 4);
    CHECK(Pca::write(0x06, data, 2) == Status::Ok);
    CHECK(megaavr_mock::state().sentLen == 4);
    CHECK(megaavr_mock::state().sent[1] == 0x06);
    CHECK(megaavr_mock::state().sent[2] == 0x12);
    CHECK(megaavr_mock::state().sent[3] == 0x34);
  }

  // Address and data NACKs remain distinct statuses.
  {
    const uint8_t script[] = {TWI_WIF_bm | TWI_RXACK_bm};
    resetMock(script, 1);
    CHECK(Pca::probe() == Status::AddrNack);
    CHECK(megaavr_mock::state().stopCount == 1);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm,
                              TWI_WIF_bm | TWI_RXACK_bm};
    resetMock(script, 3);
    uint8_t out = 0;
    CHECK(Pca::readReg(0x75, out) == Status::AddrNack);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm,
                              TWI_WIF_bm | TWI_RXACK_bm};
    resetMock(script, 3);
    CHECK(Pca::writeReg(0x06, 0xA5) == Status::DataNack);
  }
  {
    const uint8_t script[] = {TWI_ARBLOST_bm};
    resetMock(script, 1);
    CHECK(Pca::probe() == Status::ArbitrationLost);
  }
  {
    const uint8_t script[] = {TWI_BUSERR_bm};
    resetMock(script, 1);
    CHECK(Pca::probe() == Status::BusStuck);
    CHECK(megaavr_mock::state().mctrla == TWI_ENABLE_bm);
  }

  // Repeated-start register read and final NACK/STOP.
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_RIF_bm};
    const uint8_t recv[] = {0x5A};
    resetMock(script, 3);
    megaavr_mock::state().recv(recv, 1);
    uint8_t out = 0;
    CHECK(Pca::readReg(0x75, out) == Status::Ok);
    CHECK(out == 0x5A);
    CHECK(megaavr_mock::state().sentLen == 3);
    CHECK(megaavr_mock::state().sent[0] == 0x80);
    CHECK(megaavr_mock::state().sent[1] == 0x75);
    CHECK(megaavr_mock::state().sent[2] == 0x81);
    CHECK(megaavr_mock::state().stopCount == 1);
    CHECK((megaavr_mock::state().mctrlb & TWI_ACKACT_bm) != 0);
  }

  // A 10-bit write sends its header and low address byte before data.
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_WIF_bm,
                              TWI_WIF_bm};
    resetMock(script, 4);
    CHECK(Dev10::writeReg(0x10, 0x5A) == Status::Ok);
    CHECK(megaavr_mock::state().sentLen == 4);
    CHECK(megaavr_mock::state().sent[0] == 0xF2);
    CHECK(megaavr_mock::state().sent[1] == 0xA3);
    CHECK(megaavr_mock::state().sent[2] == 0x10);
    CHECK(megaavr_mock::state().sent[3] == 0x5A);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_WIF_bm,
                              TWI_RIF_bm};
    const uint8_t recv[] = {0x77};
    resetMock(script, 4);
    megaavr_mock::state().recv(recv, 1);
    uint8_t out = 0;
    CHECK(Dev10::readReg(0x10, out) == Status::Ok);
    CHECK(out == 0x77);
    CHECK(megaavr_mock::state().sentLen == 4);
    CHECK(megaavr_mock::state().sent[0] == 0xF2);
    CHECK(megaavr_mock::state().sent[1] == 0xA3);
    CHECK(megaavr_mock::state().sent[2] == 0x10);
    CHECK(megaavr_mock::state().sent[3] == 0xF3);
  }

  // Issue #9: a NACK on the second 10-bit address byte is an address
  // NACK, not a data NACK (the byte travels the data path on megaAVR).
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm | TWI_RXACK_bm};
    resetMock(script, 2);
    CHECK(Dev10::writeReg(0x10, 0x5A) == Status::AddrNack);
    CHECK(megaavr_mock::state().sentLen == 2);
    CHECK(megaavr_mock::state().stopCount == 1);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm | TWI_RXACK_bm};
    resetMock(script, 2);
    uint8_t buf[1] = {0};
    CHECK(Dev10::readRaw(buf, 1) == Status::AddrNack);
  }
  // A NACK after both address bytes is still a data NACK.
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm,
                              TWI_WIF_bm | TWI_RXACK_bm};
    resetMock(script, 3);
    CHECK(Dev10::writeReg(0x10, 0x5A) == Status::DataNack);
  }

  // Multi-byte reads ACK intermediate bytes and NACK the last byte.
  {
    const uint8_t script[] = {TWI_RIF_bm, TWI_RIF_bm};
    const uint8_t recv[] = {0x12, 0x34};
    resetMock(script, 2);
    megaavr_mock::state().recv(recv, 2);
    uint8_t buf[2] = {0, 0};
    CHECK(Pca::readRaw(buf, 2) == Status::Ok);
    CHECK(buf[0] == 0x12 && buf[1] == 0x34);
    CHECK(megaavr_mock::state().sentLen == 1);
    CHECK(megaavr_mock::state().sent[0] == 0x81);
    CHECK(megaavr_mock::state().stopCount == 1);
  }

  // A stuck completion flag times out; reset leaves TWI0 enabled.
  {
    resetMock(0, 0);
    megaavr_mock::state().stuck = true;
    CHECK(Pca::probe() == Status::Timeout);
    CHECK(megaavr_mock::state().mctrla == TWI_ENABLE_bm);
  }
  {
    resetMock(0, 0);
    megaavr_mock::state().stuck = true;
    CHECK(NoWaitDevice::probe() == Status::Timeout);
    CHECK(megaavr_mock::state().mctrla == TWI_ENABLE_bm);
  }

  // Recovery pulses SCL until SDA releases and then reinitializes TWI0.
  {
    resetMock(0, 0);
    megaavr_mock::state().sdaStuck = true;
    CHECK(Bus<400000>::recover() == Status::Ok);
    CHECK(megaavr_mock::state().sclPulses >= 3);
    CHECK(!megaavr_mock::state().sdaStuck);
    CHECK(megaavr_mock::state().mctrla == TWI_ENABLE_bm);
  }
  {
    resetMock(0, 0);
    megaavr_mock::state().sdaStuck = true;
    megaavr_mock::state().pulsesToRelease = 100;
    CHECK(Bus<400000>::recover() == Status::BusStuck);
    CHECK(megaavr_mock::state().sclPulses == 9);
  }

  // Runtime-address helpers and General Call use the TWI0 address phase.
  {
    resetMock(0, 0);
    uint8_t out = 0;
    CHECK(runtime::probe(0x80) == Status::InvalidArg);
    CHECK(runtime::writeReg(0x100, 0, 0) == Status::InvalidArg);
    CHECK(runtime::readReg(0x100, 0, out) == Status::InvalidArg);
    CHECK(megaavr_mock::state().sentLen == 0);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm};
    resetMock(script, 2);
    CHECK(runtime::probe(0x40) == Status::Ok);
    CHECK(megaavr_mock::state().sentLen == 1);
    CHECK(megaavr_mock::state().sent[0] == 0x80);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_RIF_bm};
    const uint8_t recv[] = {0xA5};
    resetMock(script, 3);
    megaavr_mock::state().recv(recv, 1);
    uint8_t out = 0;
    CHECK(runtime::readReg(0x40, 0x21, out) == Status::Ok);
    CHECK(out == 0xA5);
    CHECK(megaavr_mock::state().sent[0] == 0x80);
    CHECK(megaavr_mock::state().sent[1] == 0x21);
    CHECK(megaavr_mock::state().sent[2] == 0x81);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm};
    resetMock(script, 2);
    CHECK(Bus<400000>::generalCall(0x06) == Status::Ok);
    CHECK(megaavr_mock::state().sent[0] == 0x00);
    CHECK(megaavr_mock::state().sent[1] == 0x06);
  }
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm, TWI_RIF_bm};
    const uint8_t recv[] = {0x6B};
    resetMock(script, 3);
    megaavr_mock::state().recv(recv, 1);
    WireCompat<> compat;
    CHECK(compat.begin() == Status::Ok);
    CHECK(compat.setClock(100000) == Status::Ok);
    compat.beginTransmission(0x40);
    CHECK(compat.write((uint8_t)0x01) == 1);
    CHECK(compat.endTransmission(0) == 0);
    CHECK(compat.requestFrom(0x40, 1) == 1);
    CHECK(compat.read() == 0x6B);
    CHECK(megaavr_mock::state().sent[0] == 0x80);
    CHECK(megaavr_mock::state().sent[1] == 0x01);
    CHECK(megaavr_mock::state().sent[2] == 0x81);
    CHECK(megaavr_mock::state().stopCount == 1);
    CHECK(megaavr_mock::state().mbaud == detail::speedConfig(100000).twbr);
  }

  // STOP::No permits same-speed chaining but rejects a speed change.
  {
    const uint8_t script[] = {TWI_WIF_bm, TWI_WIF_bm,
                              TWI_WIF_bm, TWI_WIF_bm};
    const uint8_t payload[] = {0x5A};
    resetMock(script, 4);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::No, 100000) ==
          Status::Ok);
    const int sentBeforeMismatch = megaavr_mock::state().sentLen;
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 400000) ==
          Status::InvalidArg);
    CHECK(megaavr_mock::state().sentLen == sentBeforeMismatch);
    CHECK(Bus<>::begin() == Status::InvalidArg);
    CHECK(runtime::writeRaw<>(0x40, payload, 1, Stop::Yes, 100000) ==
          Status::Ok);
    CHECK(megaavr_mock::state().stopCount == 1);
  }

  // end() disables the peripheral.
  {
    resetMock(0, 0);
    Bus<400000>::begin();
    Bus<400000>::end();
    CHECK(megaavr_mock::state().mctrla == 0);
  }

  if (failures == 0) {
    printf("megaavr_host_test: all checks passed\n");
    return 0;
  }
  printf("megaavr_host_test: %d failure(s)\n", failures);
  return 1;
}
