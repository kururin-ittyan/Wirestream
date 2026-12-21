// Host mock of the AVR TWI registers for Wirestream host tests.
// Include this BEFORE Wirestream.h. The mock is scripted: each START /
// byte transfer pops the next TWSR status code from the script; received
// bytes come from the recv script; sent bytes are recorded.
#pragma once

#include <stdint.h>
#include <string.h>

#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#define WIRESTREAM_HOST_TEST 1
#define WIRESTREAM_BACKEND_AVR 1

namespace mocktwi {

struct State {
  uint8_t statusScript[128];
  int scriptLen;
  int scriptIdx;
  uint8_t sent[128];
  int sentLen;
  uint8_t recvScript[128];
  int recvLen;
  int recvIdx;
  uint8_t status;    // current TWSR status bits
  uint8_t prescaler; // TWSR TWPS bits
  uint8_t twdr;
  uint8_t twbr;
  uint8_t twcr;      // stored TWCR value (TWINT reflects completion)
  int startCount;
  int stopCount;
  int twcrReads;
  bool stuckInt;     // TWINT never sets (timeout test)
  bool sdaStuck;     // SDA held low until SCL pulses release it
  int sclPulses;
  int pulsesToRelease;
  uint8_t port;
  uint8_t ddr;

  void reset() {
    memset(this, 0, sizeof(*this));
    pulsesToRelease = 3;
  }
  void script(const uint8_t *codes, int n) {
    memcpy(statusScript, codes, (size_t)n);
    scriptLen = n;
    scriptIdx = 0;
  }
  void recv(const uint8_t *bytes, int n) {
    memcpy(recvScript, bytes, (size_t)n);
    recvLen = n;
    recvIdx = 0;
  }
  uint8_t nextStatus(uint8_t fallback) {
    return (scriptIdx < scriptLen) ? statusScript[scriptIdx++] : fallback;
  }
};

inline State &state() {
  static State s;
  return s;
}

// TWCR: writes drive the mock state machine.
struct Twcr {
  Twcr &operator=(uint8_t v) {
    State &s = state();
    const uint8_t TWINT_ = 0x80, TWSTA_ = 0x20, TWSTO_ = 0x10, TWEN_ = 0x04;
    if (v == 0) {
      s.twcr = 0;
      return *this;
    }
    if (v & TWSTO_) {
      s.stopCount++;
      s.twcr = TWEN_;
      return *this;
    }
    if (v & TWSTA_) {
      s.startCount++;
      s.status = s.nextStatus(s.startCount > 1 ? 0x10 : 0x08);
      s.twcr = s.stuckInt ? (uint8_t)(v & ~TWINT_) : (uint8_t)(v | TWINT_);
      return *this;
    }
    if ((v & TWINT_) && (v & TWEN_)) {
      s.status = s.nextStatus(0x28);
      if (s.status == 0x50 || s.status == 0x58) {
        // Master receiver data: load TWDR from recv script.
        s.twdr = (s.recvIdx < s.recvLen) ? s.recvScript[s.recvIdx++] : 0xFF;
      } else if (s.status == 0x18 || s.status == 0x20 || s.status == 0x28 ||
                 s.status == 0x30 || s.status == 0x40 || s.status == 0x48) {
        if (s.sentLen < 128) s.sent[s.sentLen++] = s.twdr;
      }
      s.twcr = s.stuckInt ? (uint8_t)(v & ~TWINT_) : (uint8_t)(v | TWINT_);
      return *this;
    }
    s.twcr = v;
    return *this;
  }
  operator uint8_t() const {
    state().twcrReads++;
    return state().twcr;
  }
};

struct Twdr {
  Twdr &operator=(uint8_t v) {
    state().twdr = v;
    return *this;
  }
  operator uint8_t() const { return state().twdr; }
};

struct Twbr {
  Twbr &operator=(uint8_t v) {
    state().twbr = v;
    return *this;
  }
  operator uint8_t() const { return state().twbr; }
};

struct Twsr {
  Twsr &operator=(uint8_t v) {
    state().prescaler = (uint8_t)(v & 0x03);
    return *this;
  }
  operator uint8_t() const {
    return (uint8_t)(state().status | state().prescaler);
  }
};

// DDR: SCL release edges count as recovery pulses.
struct Ddr {
  Ddr &operator|=(uint8_t v) {
    state().ddr = (uint8_t)(state().ddr | v);
    return *this;
  }
  Ddr &operator&=(uint8_t v) {
    uint8_t before = state().ddr;
    state().ddr = (uint8_t)(state().ddr & v);
    const uint8_t SCL = 0x20; // PC5
    if ((before & SCL) && !(state().ddr & SCL)) {
      state().sclPulses++;
      if (state().sclPulses >= state().pulsesToRelease) {
        state().sdaStuck = false;
      }
    }
    return *this;
  }
  operator uint8_t() const { return state().ddr; }
};

struct Pin {
  operator uint8_t() const {
    // SDA=PC4, SCL=PC5. SCL reads high unless driven low via DDR.
    uint8_t v = 0;
    if (!state().sdaStuck) v |= 0x10;
    if (!(state().ddr & 0x20)) v |= 0x20;
    return v;
  }
};

inline Twcr &twcr() { static Twcr r; return r; }
inline Twdr &twdr() { static Twdr r; return r; }
inline Twbr &twbr() { static Twbr r; return r; }
inline Twsr &twsr() { static Twsr r; return r; }
inline Ddr &ddr() { static Ddr r; return r; }
inline Pin &pin() { static Pin r; return r; }
inline uint8_t &port() { return state().port; }

} // namespace mocktwi

#define WIRESTREAM_TWCR mocktwi::twcr()
#define WIRESTREAM_TWDR mocktwi::twdr()
#define WIRESTREAM_TWBR mocktwi::twbr()
#define WIRESTREAM_TWSR mocktwi::twsr()
#define WIRESTREAM_SDA_PORT mocktwi::port()
#define WIRESTREAM_SCL_PORT mocktwi::port()
#define WIRESTREAM_SDA_DDR mocktwi::ddr()
#define WIRESTREAM_SCL_DDR mocktwi::ddr()
#define WIRESTREAM_SDA_PIN mocktwi::pin()
#define WIRESTREAM_SCL_PIN mocktwi::pin()
