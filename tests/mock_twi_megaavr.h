// Host mock of the ATmega4809 TWI0 master registers.
#pragma once

#include <stdint.h>
#include <string.h>

#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#define WIRESTREAM_HOST_TEST 1
#define WIRESTREAM_BACKEND_MEGAAVR 1

#define TWI_ENABLE_bm 0x01
#define TWI_RIF_bm 0x80
#define TWI_WIF_bm 0x40
#define TWI_RXACK_bm 0x10
#define TWI_ARBLOST_bm 0x08
#define TWI_BUSERR_bm 0x04
#define TWI_BUSSTATE_gm 0x03
#define TWI_BUSSTATE_UNKNOWN_gc 0x00
#define TWI_BUSSTATE_IDLE_gc 0x01
#define TWI_BUSSTATE_OWNER_gc 0x02
#define TWI_BUSSTATE_BUSY_gc 0x03
#define TWI_ACKACT_bm 0x04
#define TWI_FMPEN_bm 0x02
#define TWI_MCMD_REPSTART_gc 0x01
#define TWI_MCMD_RECVTRANS_gc 0x02
#define TWI_MCMD_STOP_gc 0x03

namespace megaavr_mock {

struct State {
  uint8_t ctrla;
  uint8_t mctrla;
  uint8_t mctrlb;
  uint8_t mstatus;
  uint8_t mbaud;
  uint8_t maddr;
  uint8_t mdata;
  uint8_t statusScript[128];
  int scriptLen;
  int scriptIdx;
  uint8_t sent[128];
  int sentLen;
  uint8_t recvScript[128];
  int recvLen;
  int recvIdx;
  bool stuck;
  bool sdaStuck;
  int sclPulses;
  int pulsesToRelease;
  uint8_t port;
  uint8_t ddr;
  int stopCount;

  void reset() {
    memset(this, 0, sizeof(*this));
    pulsesToRelease = 3;
    mstatus = TWI_BUSSTATE_IDLE_gc;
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
    if (stuck) return TWI_BUSSTATE_OWNER_gc;
    const uint8_t event =
        scriptIdx < scriptLen ? statusScript[scriptIdx++] : fallback;
    return (uint8_t)(TWI_BUSSTATE_OWNER_gc | event);
  }
};

inline State &state() {
  static State s;
  return s;
}

inline uint8_t &ctrla() { return state().ctrla; }

struct Mctrla {
  Mctrla &operator=(uint8_t v) {
    state().mctrla = v;
    return *this;
  }
  operator uint8_t() const { return state().mctrla; }
};

struct Mctrlb {
  Mctrlb &operator=(uint8_t v) {
    State &s = state();
    s.mctrlb = v;
    const uint8_t command = (uint8_t)(v & 0x03);
    if (command == TWI_MCMD_STOP_gc) {
      s.stopCount++;
      s.mstatus = TWI_BUSSTATE_IDLE_gc;
    } else if (command == TWI_MCMD_RECVTRANS_gc) {
      s.mstatus = s.nextStatus(TWI_RIF_bm);
    }
    return *this;
  }
  operator uint8_t() const { return state().mctrlb; }
};

struct Mstatus {
  Mstatus &operator=(uint8_t v) {
    state().mstatus = v;
    return *this;
  }
  operator uint8_t() const { return state().mstatus; }
};

struct Mbaud {
  Mbaud &operator=(uint8_t v) {
    state().mbaud = v;
    return *this;
  }
  operator uint8_t() const { return state().mbaud; }
};

struct Maddr {
  Maddr &operator=(uint8_t v) {
    State &s = state();
    s.maddr = v;
    if (s.sentLen < 128) s.sent[s.sentLen++] = v;
    s.mstatus = s.nextStatus((v & 1) ? TWI_RIF_bm : TWI_WIF_bm);
    return *this;
  }
  operator uint8_t() const { return state().maddr; }
};

struct Mdata {
  Mdata &operator=(uint8_t v) {
    State &s = state();
    s.mdata = v;
    if (s.sentLen < 128) s.sent[s.sentLen++] = v;
    s.mstatus = s.nextStatus(TWI_WIF_bm);
    return *this;
  }
  operator uint8_t() const {
    State &s = state();
    const uint8_t value =
        s.recvIdx < s.recvLen ? s.recvScript[s.recvIdx++] : 0xFF;
    s.mstatus = (uint8_t)(s.mstatus & (uint8_t)~TWI_RIF_bm);
    return value;
  }
};

struct Port {
  Port &operator|=(uint8_t v) {
    state().port = (uint8_t)(state().port | v);
    return *this;
  }
  Port &operator&=(uint8_t v) {
    state().port = (uint8_t)(state().port & v);
    return *this;
  }
  operator uint8_t() const { return state().port; }
};

struct Ddr {
  Ddr &operator|=(uint8_t v) {
    state().ddr = (uint8_t)(state().ddr | v);
    return *this;
  }
  Ddr &operator&=(uint8_t v) {
    State &s = state();
    const uint8_t before = s.ddr;
    s.ddr = (uint8_t)(s.ddr & v);
    const uint8_t scl = 0x08;
    if ((before & scl) && !(s.ddr & scl)) {
      s.sclPulses++;
      if (s.sclPulses >= s.pulsesToRelease) s.sdaStuck = false;
    }
    return *this;
  }
  operator uint8_t() const { return state().ddr; }
};

struct Pin {
  operator uint8_t() const {
    uint8_t value = 0;
    if (!state().sdaStuck) value |= 0x04;
    if (!(state().ddr & 0x08)) value |= 0x08;
    return value;
  }
};

inline Mctrla &mctrla() { static Mctrla r; return r; }
inline Mctrlb &mctrlb() { static Mctrlb r; return r; }
inline Mstatus &mstatus() { static Mstatus r; return r; }
inline Mbaud &mbaud() { static Mbaud r; return r; }
inline Maddr &maddr() { static Maddr r; return r; }
inline Mdata &mdata() { static Mdata r; return r; }
inline Port &port() { static Port r; return r; }
inline Ddr &ddr() { static Ddr r; return r; }
inline Pin &pin() { static Pin r; return r; }

} // namespace megaavr_mock

#define WIRESTREAM_MEGA_MCTRLA megaavr_mock::mctrla()
#define WIRESTREAM_MEGA_CTRLA megaavr_mock::ctrla()
#define WIRESTREAM_MEGA_MCTRLB megaavr_mock::mctrlb()
#define WIRESTREAM_MEGA_MSTATUS megaavr_mock::mstatus()
#define WIRESTREAM_MEGA_MBAUD megaavr_mock::mbaud()
#define WIRESTREAM_MEGA_MADDR megaavr_mock::maddr()
#define WIRESTREAM_MEGA_MDATA megaavr_mock::mdata()
#define WIRESTREAM_SDA_PORT megaavr_mock::port()
#define WIRESTREAM_SCL_PORT megaavr_mock::port()
#define WIRESTREAM_SDA_DDR megaavr_mock::ddr()
#define WIRESTREAM_SCL_DDR megaavr_mock::ddr()
#define WIRESTREAM_SDA_PIN megaavr_mock::pin()
#define WIRESTREAM_SCL_PIN megaavr_mock::pin()
