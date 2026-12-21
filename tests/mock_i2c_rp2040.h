// RP2040/RP2350 I2C register and GPIO mock for host tests.
#pragma once

#include <stdint.h>
#include <string.h>

#define F_CPU 125000000UL
#define WIRESTREAM_HOST_TEST 1
#define WIRESTREAM_HOST_TEST_RP2040 1
#define WIRESTREAM_BACKEND_RP2040 1

enum gpio_function_t { GPIO_FUNC_SIO = 5, GPIO_FUNC_I2C = 3 };

namespace mockrp2040 {

enum RegisterId {
  Con,
  Tar,
  DataCmd,
  SsHcnt,
  SsLcnt,
  FsHcnt,
  FsLcnt,
  FsSpklen,
  SdaHold,
  RawIntrStat,
  IntrMask,
  RxTl,
  TxTl,
  ClrIntr,
  ClrTxAbort,
  ClrStopDet,
  Enable,
  StatusReg,
  TxFlr,
  RxFlr,
  TxAbortSource,
  EnableStatus
};

struct State {
  uint32_t registers[22];
  uint8_t script[128];
  uint8_t received;
  uint8_t sent[128];
  uint16_t sentCount;
  uint16_t command[128];
  uint16_t commandCount;
  uint8_t scriptLength;
  uint8_t scriptIndex;
  uint16_t statusReads;
  bool txTimedOut;
  bool txFifoNotReady;
  bool stopTimedOut;
  bool sdaStuck;
  uint8_t sclPulses;
  uint8_t pulsesToRelease;

  void reset() {
    memset(this, 0, sizeof(*this));
    pulsesToRelease = 3;
    registers[StatusReg] = 0x06;
    registers[RawIntrStat] = 0x10;
  }

  uint8_t nextStatus() {
    return scriptIndex < scriptLength ? script[scriptIndex++] : 0;
  }
};

inline State &state(uint8_t busNo) {
  static State states[2];
  return states[busNo];
}

struct Register {
  uint8_t busNo;
  RegisterId id;

  Register(uint8_t bus, RegisterId reg) : busNo(bus), id(reg) {}

  Register &operator=(uint32_t value) {
    State &s = state(busNo);
    if (id == DataCmd) {
      if (s.commandCount < 128) {
        s.command[s.commandCount++] = (uint16_t)value;
      }
      s.registers[RawIntrStat] = 0;
      s.registers[StatusReg] = 0x02;
      const uint8_t result = s.nextStatus();
      if (result == 3) {
        s.txTimedOut = true;
        s.registers[StatusReg] = 0x02;
        return *this;
      }
      if (result == 1) {
        s.registers[TxAbortSource] = 0x01;
        s.registers[RawIntrStat] = 0x240;
        return *this;
      }
      if (result == 2) {
        s.registers[TxAbortSource] = 0x08;
        s.registers[RawIntrStat] = 0x240;
        return *this;
      }
      if (value & 0x100U) {
        s.registers[RxFlr] = 1;
        s.registers[StatusReg] = 0x0E;
      } else if (s.sentCount < 128) {
        s.sent[s.sentCount++] = (uint8_t)value;
      }
      s.registers[RawIntrStat] = 0x10;
      s.registers[StatusReg] =
          (uint32_t)(0x06 | ((value & 0x100U) ? 0x08 : 0));
      if (value & 0x200U) {
        if (!s.stopTimedOut) {
          s.registers[RawIntrStat] |= 0x200;
          s.registers[StatusReg] &= ~0x01U;
        }
      } else {
        s.registers[StatusReg] |= 0x01;
      }
      return *this;
    }
    s.registers[id] = value;
    if (id == Enable && value == 0) {
      s.registers[StatusReg] = 0x06;
    }
    return *this;
  }

  operator uint32_t() const {
    State &s = state(busNo);
    if (id == DataCmd) {
      s.registers[RxFlr] = 0;
      s.registers[StatusReg] &= ~0x08U;
      return s.received;
    }
    if (id == StatusReg) {
      ++s.statusReads;
      if (s.txFifoNotReady) return 0;
    }
    if (id == ClrIntr) {
      s.registers[RawIntrStat] = 0;
      s.registers[TxAbortSource] = 0;
      return 0;
    }
    if (id == ClrTxAbort) {
      s.registers[RawIntrStat] &= ~0x40U;
      s.registers[TxAbortSource] = 0;
      return 0;
    }
    if (id == ClrStopDet) {
      s.registers[RawIntrStat] &= ~0x200U;
      return 0;
    }
    return s.registers[id];
  }
};

struct i2c_hw_t {
  Register con;
  Register tar;
  Register data_cmd;
  Register ss_scl_hcnt;
  Register ss_scl_lcnt;
  Register fs_scl_hcnt;
  Register fs_scl_lcnt;
  Register fs_spklen;
  Register sda_hold;
  Register raw_intr_stat;
  Register intr_mask;
  Register rx_tl;
  Register tx_tl;
  Register clr_intr;
  Register clr_tx_abrt;
  Register clr_stop_det;
  Register enable;
  Register status;
  Register txflr;
  Register rxflr;
  Register tx_abrt_source;
  Register enable_status;

  explicit i2c_hw_t(uint8_t bus)
      : con(bus, Con), tar(bus, Tar), data_cmd(bus, DataCmd),
        ss_scl_hcnt(bus, SsHcnt), ss_scl_lcnt(bus, SsLcnt),
        fs_scl_hcnt(bus, FsHcnt), fs_scl_lcnt(bus, FsLcnt),
        fs_spklen(bus, FsSpklen), sda_hold(bus, SdaHold),
        raw_intr_stat(bus, RawIntrStat), intr_mask(bus, IntrMask),
        rx_tl(bus, RxTl), tx_tl(bus, TxTl), clr_intr(bus, ClrIntr),
        clr_tx_abrt(bus, ClrTxAbort),
        clr_stop_det(bus, ClrStopDet), enable(bus, Enable),
        status(bus, StatusReg), txflr(bus, TxFlr), rxflr(bus, RxFlr),
        tx_abrt_source(bus, TxAbortSource), enable_status(bus, EnableStatus) {}
};

inline i2c_hw_t &i2c0() {
  static i2c_hw_t hw(0);
  return hw;
}
inline i2c_hw_t &i2c1() {
  static i2c_hw_t hw(1);
  return hw;
}

inline int16_t &sdaPin() {
  static int16_t pin = -1;
  return pin;
}
inline int16_t &sclPin() {
  static int16_t pin = -1;
  return pin;
}
inline bool &sdaOutput() {
  static bool output = false;
  return output;
}
inline bool &sclOutput() {
  static bool output = false;
  return output;
}
inline bool &sdaLevel() {
  static bool level = true;
  return level;
}
inline bool &sclLevel() {
  static bool level = true;
  return level;
}
inline uint8_t &sdaFunction() {
  static uint8_t function = 0;
  return function;
}
inline uint8_t &sclFunction() {
  static uint8_t function = 0;
  return function;
}
inline uint8_t &gpioFunctionCalls() {
  static uint8_t calls = 0;
  return calls;
}

inline bool gpioGet(uint8_t pin) {
  if (pin == sdaPin() && state(0).sdaStuck) return false;
  if (pin == sdaPin() && sdaOutput()) return sdaLevel();
  if (pin == sclPin() && sclOutput()) return sclLevel();
  return true;
}
inline void gpioPut(uint8_t pin, bool value) {
  if (pin == sdaPin()) sdaLevel() = value;
  if (pin == sclPin()) sclLevel() = value;
}
inline void gpioDir(uint8_t pin, bool output) {
  if (pin == sdaPin()) sdaOutput() = output;
  if (pin == sclPin()) {
    if (sclOutput() && !output) {
      ++state(0).sclPulses;
      if (state(0).sclPulses >= state(0).pulsesToRelease)
        state(0).sdaStuck = false;
    }
    sclOutput() = output;
  }
}
inline void gpioFunc(uint8_t pin, gpio_function_t function) {
  if ((gpioFunctionCalls()++ & 1U) == 0) {
    sdaPin() = pin;
    sdaFunction() = (uint8_t)function;
  } else {
    sclPin() = pin;
    sclFunction() = (uint8_t)function;
  }
}
inline void gpioPullup(uint8_t) {}
inline void gpioNoPull(uint8_t) {}

} // namespace mockrp2040

using mockrp2040::i2c_hw_t;

#define WIRESTREAM_RP2040_I2C0 (&mockrp2040::i2c0())
#define WIRESTREAM_RP2040_I2C1 (&mockrp2040::i2c1())
#define WIRESTREAM_RP2040_GPIO_GET(pin) mockrp2040::gpioGet(pin)
#define WIRESTREAM_RP2040_GPIO_PUT(pin, value) mockrp2040::gpioPut(pin, value)
#define WIRESTREAM_RP2040_GPIO_DIR(pin, output) mockrp2040::gpioDir(pin, output)
#define WIRESTREAM_RP2040_GPIO_FUNC(pin, function) \
  mockrp2040::gpioFunc(pin, function)
#define WIRESTREAM_RP2040_GPIO_PULLUP(pin) mockrp2040::gpioPullup(pin)
#define WIRESTREAM_RP2040_GPIO_NOPULL(pin) mockrp2040::gpioNoPull(pin)
