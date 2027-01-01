#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ARDUINO_ARCH_RENESAS 1
#define WIRESTREAM_HOST_TEST 1
#define WIRESTREAM_HOST_TEST_RENESAS 1
#define BSP_FEATURE_IIC_FAST_MODE_PLUS 0
#define F_CPU 48000000UL
#define WIRE_SDA_PIN 18
#define WIRE_SCL_PIN 19
#define PINS_COUNT 22

#define INPUT_PULLUP 2
#define OUTPUT 1
#define LOW 0

namespace mockrenesas {

enum Result {
  Ok = 0,
  AddrNack = 1,
  DataNack = 2,
  Timeout = 3,
  BusStuck = 4,
  ArbitrationLost = 5,
  InvalidArg = 6
};

enum EventType { Start, Write, Read, Stop, Reset, Recover, Close };

struct Event {
  EventType type;
  uint16_t value;
  bool flag;
};

struct State {
  Event events[128];
  uint8_t eventCount;
  uint8_t ensureCalls;
  uint8_t busNo;
  int16_t sdaPin;
  int16_t sclPin;
  uint32_t speedHz;
  uint32_t lastLoops;
  uint16_t readValue;
  uint8_t nextWriteResult;
  uint8_t nextReadResult;
  uint8_t nextStopResult;
  uint8_t ensureResult;
  uint8_t recoverResult;
  bool active;
  bool pinHigh[64];

  State() { reset(); }
  void reset() {
    memset(this, 0, sizeof(*this));
    readValue = 0x5A;
    for (uint8_t i = 0; i < 64; ++i) pinHigh[i] = true;
  }
  void record(EventType type, uint16_t value = 0, bool flag = false) {
    if (eventCount < 128) events[eventCount++] = Event{type, value, flag};
  }
};

inline State &state() {
  static State value;
  return value;
}

inline int ensure(uint8_t busNo, int16_t sda, int16_t scl, uint32_t speed) {
  State &s = state();
  ++s.ensureCalls;
  s.busNo = busNo;
  s.sdaPin = sda;
  s.sclPin = scl;
  s.speedHz = speed;
  return s.ensureResult;
}

inline void close(uint8_t busNo) {
  state().record(Close, busNo);
  state().active = false;
}

inline int start(bool restart, uint32_t loops) {
  State &s = state();
  s.lastLoops = loops;
  s.record(Start, 0, restart);
  s.active = true;
  return Ok;
}

inline int write(uint8_t value, bool address, bool last, uint32_t loops) {
  State &s = state();
  s.lastLoops = loops;
  s.record(Write, value, address);
  const uint8_t result = s.nextWriteResult;
  s.nextWriteResult = Ok;
  if (result != Ok) return result;
  (void)last;
  return Ok;
}

inline int read(uint8_t *data, uint16_t length, uint32_t loops, bool stop) {
  State &s = state();
  s.lastLoops = loops;
  s.record(Read, length);
  const uint8_t result = s.nextReadResult;
  s.nextReadResult = Ok;
  if (result != Ok) return result;
  for (uint16_t i = 0; i < length; ++i)
    data[i] = (uint8_t)(s.readValue + i);
  s.active = !stop;
  if (stop) s.record(Stop);
  return Ok;
}

inline int stop(uint32_t loops) {
  State &s = state();
  s.lastLoops = loops;
  const uint8_t result = s.nextStopResult;
  s.nextStopResult = Ok;
  if (result == Ok) {
    s.record(Stop);
    s.active = false;
  }
  return result;
}

inline int recover(int16_t sda, int16_t scl) {
  State &s = state();
  s.record(Recover, (uint16_t)sda, scl != 0);
  s.active = false;
  if (s.recoverResult == Ok) {
    s.pinHigh[sda] = true;
    s.pinHigh[scl] = true;
  }
  return s.recoverResult;
}

inline bool active() { return state().active; }
inline void setActive(bool value) { state().active = value; }
inline void resetPeripheral() {
  state().record(Reset);
  state().active = false;
}

inline int digitalRead(int16_t pin) { return state().pinHigh[pin]; }
inline void digitalWrite(int16_t pin, int value) {
  if (value == LOW) state().pinHigh[pin] = false;
}
inline void pinMode(int16_t, int) {}
inline void delayMicroseconds(unsigned int) {}

} // namespace mockrenesas

#define WIRESTREAM_RENESAS_ENSURE(bus, sda, scl, speed) \
  mockrenesas::ensure(bus, sda, scl, speed)
#define WIRESTREAM_RENESAS_CLOSE(bus) mockrenesas::close(bus)
#define WIRESTREAM_RENESAS_START(restart, loops) \
  mockrenesas::start(restart, loops)
#define WIRESTREAM_RENESAS_WRITE(value, address, last, loops) \
  mockrenesas::write(value, address, last, loops)
#define WIRESTREAM_RENESAS_READ(data, length, loops, stop) \
  mockrenesas::read(data, length, loops, stop)
#define WIRESTREAM_RENESAS_STOP(loops) mockrenesas::stop(loops)
#define WIRESTREAM_RENESAS_RECOVER(sda, scl) mockrenesas::recover(sda, scl)
#define WIRESTREAM_RENESAS_ACTIVE() mockrenesas::active()
#define WIRESTREAM_RENESAS_SET_ACTIVE(active) \
  mockrenesas::setActive(active)
#define WIRESTREAM_RENESAS_RESET() mockrenesas::resetPeripheral()
#define digitalRead(pin) mockrenesas::digitalRead(pin)
#define digitalWrite(pin, value) mockrenesas::digitalWrite(pin, value)
#define pinMode(pin, mode) mockrenesas::pinMode(pin, mode)
#define delayMicroseconds(us) mockrenesas::delayMicroseconds(us)
