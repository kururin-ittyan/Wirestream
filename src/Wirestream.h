// Wirestream - ultra-lightweight I2C master library for Arduino (Wire alternative).
//
// Design constraints (see docs/Wirestream_Spec.md):
//   master only / header only / C++11 / no STL / no library-owned heap data.
//   Addresses, SCL speed and timeouts are compile-time constants.
//
// AVR TWI, RP2040/RP2350 I2C, ESP32 I2C, and Renesas RA IIC backends.
#pragma once

#include <stdint.h>

#define WIRESTREAM_VERSION_MAJOR 1
#define WIRESTREAM_VERSION_MINOR 9
#define WIRESTREAM_VERSION_PATCH 3

// ---------------------------------------------------------------------------
// Backend selection
// ---------------------------------------------------------------------------
// WIRESTREAM_BACKEND_ID: 1 = classic AVR TWI, 2 = megaAVR TWI0,
//                         3 = RP2040/RP2350 I2C, 4 = ESP32 I2C,
//                         5 = Renesas RA IIC.
#if defined(WIRESTREAM_BACKEND_MEGAAVR) || defined(__AVR_ATmega4809__)
#define WIRESTREAM_BACKEND_ID 2
#elif defined(WIRESTREAM_BACKEND_ESP32) || defined(ARDUINO_ARCH_ESP32)
#define WIRESTREAM_BACKEND_ID 4
#elif defined(WIRESTREAM_BACKEND_RENESAS) || defined(ARDUINO_ARCH_RENESAS)
#define WIRESTREAM_BACKEND_ID 5
#elif defined(WIRESTREAM_BACKEND_RP2040) || defined(ARDUINO_ARCH_RP2040)
#define WIRESTREAM_BACKEND_ID 3
#elif defined(WIRESTREAM_BACKEND_AVR) || defined(__AVR_ATmega328P__) || \
    defined(__AVR_ATmega168P__) || defined(__AVR_ATmega328PB__) || \
    defined(__AVR_ATmega2560__) || defined(__AVR_ATmega32U4__)
#define WIRESTREAM_BACKEND_ID 1
#else
#error "Wirestream: unsupported board (supported: classic AVR TWI, ATmega4809, RP2040/RP2350, ESP32, Renesas RA)"
#endif

#if WIRESTREAM_BACKEND_ID == 5
#if !defined(WIRESTREAM_HOST_TEST_RENESAS)
#include <Arduino.h>
#include <IRQManager.h>
#include <r_iic_master.h>
#endif
#include <string.h>
#elif WIRESTREAM_BACKEND_ID == 4
#if !defined(WIRESTREAM_HOST_TEST_ESP32)
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <soc/soc_caps.h>
#endif
#elif WIRESTREAM_BACKEND_ID == 3
#if !defined(WIRESTREAM_HOST_TEST_RP2040)
#include <hardware/gpio.h>
#include <hardware/structs/i2c.h>
#endif
#elif !defined(WIRESTREAM_HOST_TEST)
#include <avr/io.h>
#include <avr/pgmspace.h>
#endif

#if !defined(F_CPU) && WIRESTREAM_BACKEND_ID == 3 && defined(SYS_CLK_HZ)
#define F_CPU SYS_CLK_HZ
#endif
#if !defined(F_CPU) && WIRESTREAM_BACKEND_ID == 4
#define F_CPU 240000000UL
#endif
#ifndef F_CPU
#error "Wirestream: F_CPU is not defined"
#endif

// Classic AVR TWI bit positions (avr/io.h provides them on target).
#ifndef TWINT
#define TWINT 7
#endif
#ifndef TWEA
#define TWEA 6
#endif
#ifndef TWSTA
#define TWSTA 5
#endif
#ifndef TWSTO
#define TWSTO 4
#endif
#ifndef TWEN
#define TWEN 2
#endif

// Register access goes through macros so host tests can substitute a mock.
#if WIRESTREAM_BACKEND_ID == 1
#ifndef WIRESTREAM_TWCR
#define WIRESTREAM_TWCR TWCR
#endif
#ifndef WIRESTREAM_TWDR
#define WIRESTREAM_TWDR TWDR
#endif
#ifndef WIRESTREAM_TWBR
#define WIRESTREAM_TWBR TWBR
#endif
#ifndef WIRESTREAM_TWSR
#define WIRESTREAM_TWSR TWSR
#endif
#elif WIRESTREAM_BACKEND_ID == 2
#ifndef WIRESTREAM_MEGA_CTRLA
#define WIRESTREAM_MEGA_CTRLA TWI0.CTRLA
#endif
#ifndef WIRESTREAM_MEGA_MCTRLA
#define WIRESTREAM_MEGA_MCTRLA TWI0.MCTRLA
#endif
#ifndef WIRESTREAM_MEGA_MCTRLB
#define WIRESTREAM_MEGA_MCTRLB TWI0.MCTRLB
#endif
#ifndef WIRESTREAM_MEGA_MSTATUS
#define WIRESTREAM_MEGA_MSTATUS TWI0.MSTATUS
#endif
#ifndef WIRESTREAM_MEGA_MBAUD
#define WIRESTREAM_MEGA_MBAUD TWI0.MBAUD
#endif
#ifndef WIRESTREAM_MEGA_MADDR
#define WIRESTREAM_MEGA_MADDR TWI0.MADDR
#endif
#ifndef WIRESTREAM_MEGA_MDATA
#define WIRESTREAM_MEGA_MDATA TWI0.MDATA
#endif
#endif

#if WIRESTREAM_BACKEND_ID == 3 && !defined(WIRESTREAM_HOST_TEST_RP2040)
#ifndef WIRESTREAM_RP2040_I2C0
#define WIRESTREAM_RP2040_I2C0 i2c0_hw
#endif
#ifndef WIRESTREAM_RP2040_I2C1
#define WIRESTREAM_RP2040_I2C1 i2c1_hw
#endif
#endif

// SDA/SCL pin registers, used only for bus recovery and pull-up control.
// Nano Every uses the default TWI0 route: SDA=PA2, SCL=PA3.
#if WIRESTREAM_BACKEND_ID == 2
#ifndef WIRESTREAM_SDA_PORT
#define WIRESTREAM_SDA_PORT PORTA.OUT
#endif
#ifndef WIRESTREAM_SDA_DDR
#define WIRESTREAM_SDA_DDR PORTA.DIR
#endif
#ifndef WIRESTREAM_SDA_PIN
#define WIRESTREAM_SDA_PIN PORTA.IN
#endif
#define WIRESTREAM_SDA_BIT 2
#define WIRESTREAM_SCL_BIT 3
#elif defined(__AVR_ATmega2560__) || defined(__AVR_ATmega32U4__)
#ifndef WIRESTREAM_SDA_PORT
#define WIRESTREAM_SDA_PORT PORTD
#endif
#ifndef WIRESTREAM_SDA_DDR
#define WIRESTREAM_SDA_DDR DDRD
#endif
#ifndef WIRESTREAM_SDA_PIN
#define WIRESTREAM_SDA_PIN PIND
#endif
#define WIRESTREAM_SDA_BIT 1
#define WIRESTREAM_SCL_BIT 0
#elif WIRESTREAM_BACKEND_ID == 1
#ifndef WIRESTREAM_SDA_PORT
#define WIRESTREAM_SDA_PORT PORTC
#endif
#ifndef WIRESTREAM_SDA_DDR
#define WIRESTREAM_SDA_DDR DDRC
#endif
#ifndef WIRESTREAM_SDA_PIN
#define WIRESTREAM_SDA_PIN PINC
#endif
#define WIRESTREAM_SDA_BIT 4
#define WIRESTREAM_SCL_BIT 5
#endif
#ifndef WIRESTREAM_SCL_PORT
#define WIRESTREAM_SCL_PORT WIRESTREAM_SDA_PORT
#endif
#ifndef WIRESTREAM_SCL_DDR
#define WIRESTREAM_SCL_DDR WIRESTREAM_SDA_DDR
#endif
#ifndef WIRESTREAM_SCL_PIN
#define WIRESTREAM_SCL_PIN WIRESTREAM_SDA_PIN
#endif

namespace wirestream {

// ---------------------------------------------------------------------------
// Status
// ---------------------------------------------------------------------------
enum class Status : uint8_t {
  Ok = 0,
  AddrNack,        // NACK in address phase (device absent / wrong address)
  DataNack,        // NACK in data phase
  Timeout,         // clock stretching or bus wait timed out
  BusStuck,        // SDA/SCL held low, recovery failed
  ArbitrationLost, // lost arbitration (detected only, no retry)
  InvalidArg       // zero length, null buffer, etc.
};

enum class Stop : uint8_t { No = 0, Yes = 1 };

// ---------------------------------------------------------------------------
// Compile-time address types
// ---------------------------------------------------------------------------
// The bytes put on the bus are fully determined at compile time.
//   firstW/firstR: first byte for write/read (SLA+W/R or 10-bit header)
//   second:       second address byte (10-bit low byte; unused for 7-bit)
template <uint64_t A>
struct Addr7 {
  static_assert(A <= 0x7F, "Wirestream: 7-bit address out of range");
#if !defined(WIRESTREAM_ALLOW_RESERVED_ADDR)
  static_assert(A >= 0x08 && A <= 0x77, "Wirestream: reserved 7-bit address");
#endif
  static constexpr bool tenBit = false;
  static constexpr uint16_t value = (uint16_t)A;
  static constexpr uint8_t slaW = (uint8_t)(A << 1);
  static constexpr uint8_t slaR = (uint8_t)(slaW | 1);
  static constexpr uint8_t firstW = slaW;
  static constexpr uint8_t firstR = slaR;
  static constexpr uint8_t second = 0;
};

template <uint64_t A>
struct Addr10 {
  static_assert(A <= 0x3FF, "Wirestream: 10-bit address out of range");
  static constexpr bool tenBit = true;
  static constexpr uint16_t value = (uint16_t)A;
  // Header byte: 11110 A9 A8 R/W
  static constexpr uint8_t headerW = (uint8_t)(0xF0 | ((A >> 7) & 0x06));
  static constexpr uint8_t headerR = (uint8_t)(headerW | 1);
  static constexpr uint8_t low = (uint8_t)(A & 0xFF);
  static constexpr uint16_t packed = (uint16_t)((headerW << 8) | low);
  static constexpr uint8_t firstW = headerW;
  static constexpr uint8_t firstR = headerR;
  static constexpr uint8_t second = low;
};

// ---------------------------------------------------------------------------
// Compile-time SCL speed -> backend baud register
// Classic AVR: SCL = F_CPU / (16 + 2 * TWBR * prescaler).
// The fastest achievable speed not above the request is chosen.
// TWBR < 10 is rejected (datasheet recommendation for master mode) unless
// WIRESTREAM_ALLOW_LOW_TWBR is defined.
// ---------------------------------------------------------------------------
struct SpeedConfig {
  uint32_t twbr; // TWBR/MBAUD; RP2040 uses the SCL half-period count
  uint8_t prescalerBits; // TWSR TWPS1:TWPS0; always zero on megaAVR
  uint32_t actualHz;
  bool valid;
};

namespace detail {

struct ChainedTransferState {
  uint32_t speedHz;
  bool active;
};

inline ChainedTransferState *chainedTransferState(uint8_t busNo) {
  static ChainedTransferState states[3] = {};
  return busNo < 3 ? &states[busNo] : 0;
}

inline bool transferHeld(uint8_t busNo) {
  ChainedTransferState *state = chainedTransferState(busNo);
  return state && state->active;
}

inline Status checkTransferSpeed(uint8_t busNo, uint32_t speedHz) {
  ChainedTransferState *state = chainedTransferState(busNo);
  if (!state || (state->active && state->speedHz != speedHz))
    return Status::InvalidArg;
  return Status::Ok;
}

inline void recordTransfer(uint8_t busNo, uint32_t speedHz, Stop stop,
                           Status status) {
  ChainedTransferState *state = chainedTransferState(busNo);
  if (!state || status == Status::InvalidArg || status == Status::BusStuck)
    return;
  if (status == Status::Ok && stop == Stop::No) {
    state->speedHz = speedHz;
    state->active = true;
  } else {
    state->speedHz = 0;
    state->active = false;
  }
}

inline void clearTransfer(uint8_t busNo) {
  ChainedTransferState *state = chainedTransferState(busNo);
  if (!state) return;
  state->speedHz = 0;
  state->active = false;
}

#if WIRESTREAM_BACKEND_ID == 1 && defined(WIRESTREAM_ALLOW_LOW_TWBR)
static constexpr bool kAllowLowTwbr = true;
#elif WIRESTREAM_BACKEND_ID == 1
static constexpr bool kAllowLowTwbr = false;
#endif

constexpr uint64_t ceilDiv64(uint64_t a, uint64_t b) {
  return (a + b - 1) / b;
}

#if WIRESTREAM_BACKEND_ID == 1
constexpr uint32_t twbrFor(uint32_t reqHz, uint32_t prescaler) {
  return (reqHz == 0 || (uint64_t)F_CPU <= 16ULL * reqHz)
             ? 0
             : (uint32_t)ceilDiv64((uint64_t)F_CPU - 16ULL * reqHz,
                                   2ULL * prescaler * reqHz);
}

constexpr SpeedConfig speedCandidate(uint32_t reqHz, uint32_t prescaler,
                                     uint8_t bits) {
  return SpeedConfig{
      twbrFor(reqHz, prescaler), bits,
      (twbrFor(reqHz, prescaler) <= 255)
          ? (uint32_t)((uint64_t)F_CPU /
                       (16ULL + 2ULL * twbrFor(reqHz, prescaler) * prescaler))
          : 0,
      (reqHz != 0) && (twbrFor(reqHz, prescaler) <= 255) &&
          ((uint64_t)F_CPU /
               (16ULL + 2ULL * twbrFor(reqHz, prescaler) * prescaler) <=
           reqHz) &&
          (kAllowLowTwbr || twbrFor(reqHz, prescaler) >= 10)};
}

constexpr SpeedConfig betterSpeed(SpeedConfig a, SpeedConfig b) {
  return !a.valid ? b : (!b.valid ? a : (a.actualHz >= b.actualHz ? a : b));
}
#elif WIRESTREAM_BACKEND_ID == 2
constexpr uint32_t megaRiseTimeNs(uint32_t reqHz) {
  return reqHz < 200000 ? 1000 : (reqHz < 800000 ? 300 : 120);
}

constexpr uint32_t megaBaudFor(uint32_t reqHz) {
  return (reqHz == 0)
             ? 0
             : (uint32_t)ceilDiv64(
                   (ceilDiv64((uint64_t)F_CPU * 1000000000ULL, reqHz) >
                    (10000000000ULL +
                     (uint64_t)F_CPU * megaRiseTimeNs(reqHz)))
                       ? (ceilDiv64((uint64_t)F_CPU * 1000000000ULL, reqHz) -
                          (10000000000ULL +
                           (uint64_t)F_CPU * megaRiseTimeNs(reqHz)))
                       : 0,
                   2000000000ULL);
}

constexpr uint32_t megaActualHz(uint32_t baud, uint32_t riseTimeNs) {
  return (uint32_t)(((uint64_t)F_CPU * 1000000000ULL) /
                    (10000000000ULL + 2ULL * baud * 1000000000ULL +
                     (uint64_t)F_CPU * riseTimeNs));
}

constexpr SpeedConfig megaSpeedConfig(uint32_t reqHz) {
  return SpeedConfig{
      (uint8_t)megaBaudFor(reqHz), 0,
      (reqHz == 0) ? 0 : megaActualHz(megaBaudFor(reqHz),
                                      megaRiseTimeNs(reqHz)),
      reqHz > 0 && reqHz <= 1000000 && megaBaudFor(reqHz) <= 255 &&
          megaActualHz(megaBaudFor(reqHz), megaRiseTimeNs(reqHz)) <= reqHz};
}
#elif WIRESTREAM_BACKEND_ID == 4
constexpr SpeedConfig espSpeedConfig(uint32_t reqHz) {
  return SpeedConfig{reqHz, 0, reqHz, reqHz > 0 && reqHz <= 1000000};
}
#elif WIRESTREAM_BACKEND_ID == 5
constexpr SpeedConfig raSpeedConfig(uint32_t reqHz) {
#if defined(BSP_FEATURE_IIC_FAST_MODE_PLUS) && BSP_FEATURE_IIC_FAST_MODE_PLUS
  return SpeedConfig{
      (uint32_t)(reqHz >= 1000000
                     ? 1000000UL
                     : (reqHz >= 400000 ? 400000UL : 100000UL)),
      0,
      (uint32_t)(reqHz >= 1000000
                     ? 1000000UL
                     : (reqHz >= 400000 ? 400000UL : 100000UL)),
      reqHz >= 100000 && reqHz <= 1000000};
#else
  return SpeedConfig{
      (uint32_t)(reqHz >= 400000 ? 400000UL : 100000UL), 0,
      (uint32_t)(reqHz >= 400000 ? 400000UL : 100000UL),
      reqHz >= 100000 && reqHz <= 400000};
#endif
}
#else
constexpr uint32_t rpHalfPeriod(uint32_t reqHz) {
  return reqHz == 0 ? 0 : (uint32_t)ceilDiv64(F_CPU, 2ULL * reqHz);
}

constexpr uint32_t rpHighCount(uint32_t halfPeriod) {
  return (4UL * halfPeriod) / 5UL;
}

constexpr uint32_t rpLowCount(uint32_t halfPeriod) {
  return 2UL * halfPeriod - rpHighCount(halfPeriod);
}

constexpr SpeedConfig rpSpeedConfig(uint32_t reqHz) {
  return SpeedConfig{
      rpHalfPeriod(reqHz), 0,
      (rpHalfPeriod(reqHz) == 0)
          ? 0
          : (uint32_t)(F_CPU / (2ULL * rpHalfPeriod(reqHz))),
      reqHz > 0 && reqHz <= 1000000 &&
          rpHighCount(rpHalfPeriod(reqHz)) >= 8 &&
          rpLowCount(rpHalfPeriod(reqHz)) <= 65535 &&
          (F_CPU / (2ULL * rpHalfPeriod(reqHz))) <= reqHz};
}
#endif

constexpr SpeedConfig speedConfig(uint32_t reqHz) {
#if WIRESTREAM_BACKEND_ID == 1
  return betterSpeed(
      betterSpeed(speedCandidate(reqHz, 1, 0), speedCandidate(reqHz, 4, 1)),
      betterSpeed(speedCandidate(reqHz, 16, 2),
                  speedCandidate(reqHz, 64, 3)));
#elif WIRESTREAM_BACKEND_ID == 2
  return megaSpeedConfig(reqHz);
#elif WIRESTREAM_BACKEND_ID == 4
  return espSpeedConfig(reqHz);
#elif WIRESTREAM_BACKEND_ID == 5
  return raSpeedConfig(reqHz);
#else
  return rpSpeedConfig(reqHz);
#endif
}

#if WIRESTREAM_BACKEND_ID == 1
static constexpr uint32_t kTimeoutLoopCycles = 4;
#elif WIRESTREAM_BACKEND_ID == 3 || WIRESTREAM_BACKEND_ID == 5
static constexpr uint32_t kTimeoutLoopCycles = 8;
#elif WIRESTREAM_BACKEND_ID == 4
static constexpr uint32_t kTimeoutLoopCycles = 8;
#else
static constexpr uint32_t kTimeoutLoopCycles = 8;
#endif

// Timeout: microseconds -> polling loop iterations (approximate, with margin).
constexpr uint32_t clampTimeoutLoops(uint64_t iterations) {
  return iterations >= 0xFFFFFFFFULL - 16ULL
             ? 0xFFFFFFFFUL
             : (uint32_t)(iterations + 16ULL);
}

constexpr uint32_t timeoutLoops(uint32_t timeoutUs) {
  return timeoutUs == 0
             ? 1
             : clampTimeoutLoops(
                   ((uint64_t)timeoutUs * (uint64_t)F_CPU) /
                   (1000000ULL * kTimeoutLoopCycles));
}

constexpr uint32_t advanceElapsed(uint32_t elapsed, uint32_t step,
                                  uint32_t limit) {
  return elapsed >= limit || step >= limit - elapsed ? limit : elapsed + step;
}

} // namespace detail

// ---------------------------------------------------------------------------
// Device traits. Inherit and override what you need:
//   struct Pca9685Traits : wirestream::DefaultTraits {
//     static constexpr uint32_t maxSclHz = 1000000;
//   };
// ---------------------------------------------------------------------------
struct DefaultTraits {
  static constexpr uint32_t sclHz = 400000;    // speed used for this device
  static constexpr uint32_t maxSclHz = 400000; // device limit (checked)
  static constexpr uint8_t regBytes = 1;       // register address width
  static constexpr bool dataLittleEndian = false;
};

struct DefaultBusTraits {
  static constexpr int16_t sdaPin = -1;
  static constexpr int16_t sclPin = -1;
};

namespace detail {

#if WIRESTREAM_BACKEND_ID == 4
inline int16_t espDefaultSdaPin() {
#if defined(SDA)
  return (int16_t)SDA;
#else
  return -1;
#endif
}

inline int16_t espDefaultSclPin() {
#if defined(SCL)
  return (int16_t)SCL;
#else
  return -1;
#endif
}

#if defined(SDA)
static constexpr int16_t kEspDefaultSdaPin = (int16_t)SDA;
#else
static constexpr int16_t kEspDefaultSdaPin = -1;
#endif
#if defined(SCL)
static constexpr int16_t kEspDefaultSclPin = (int16_t)SCL;
#else
static constexpr int16_t kEspDefaultSclPin = -1;
#endif

struct EspDeviceSlot {
  i2c_master_dev_handle_t handle;
  EspDeviceSlot *next;

  EspDeviceSlot() : handle(0), next(0) {}
};

struct EspBusContext {
  i2c_master_bus_handle_t handle;
  EspDeviceSlot *devices;
  int16_t sdaPin;
  int16_t sclPin;
  bool pullup;

  EspBusContext()
      : handle(0), devices(0), sdaPin(-1), sclPin(-1), pullup(false) {}
};

inline EspBusContext &espBus(uint8_t busNo) {
  static EspBusContext contexts[2];
  return contexts[busNo];
}

inline Status espStatus(esp_err_t err) {
  if (err == ESP_OK) return Status::Ok;
  if (err == ESP_ERR_TIMEOUT) return Status::Timeout;
  if (err == ESP_ERR_INVALID_ARG) return Status::InvalidArg;
  if (err == ESP_ERR_INVALID_RESPONSE) return Status::AddrNack;
  return Status::BusStuck;
}

constexpr int espTimeoutMs(uint32_t timeoutUs) {
  return timeoutUs == 0
             ? 0
             : (int)(((uint64_t)timeoutUs + 999ULL) / 1000ULL);
}

// explicitPullup distinguishes a user-facing begin()/recover() request
// from the internal auto-create on transfer: the latter must not undo a
// pull-up setting chosen by begin(true), so it accepts an existing bus
// as-is. An explicit request whose pull-up setting differs from the
// existing bus recreates the bus (the ESP-IDF flag is fixed at bus
// creation); device handles are dropped and re-created lazily on the
// next transfer. Silently keeping the old setting would make
// begin(true) report success without enabling the internal pull-ups.
inline Status ensureEspBus(uint8_t busNo, int16_t sdaPin, int16_t sclPin,
                           bool pullup, bool explicitPullup = false) {
  if (busNo > 1 || sdaPin < 0 || sclPin < 0 || sdaPin == sclPin)
    return Status::InvalidArg;
  EspBusContext &context = espBus(busNo);
  if (context.handle) {
    if (context.sdaPin != sdaPin || context.sclPin != sclPin)
      return Status::InvalidArg;
    if (!explicitPullup || context.pullup == pullup) return Status::Ok;
    for (EspDeviceSlot *slot = context.devices; slot; slot = slot->next) {
      if (slot->handle) {
        i2c_master_bus_rm_device(slot->handle);
        slot->handle = 0;
      }
    }
    i2c_del_master_bus(context.handle);
    context.handle = 0;
    context.sdaPin = -1;
    context.sclPin = -1;
    context.pullup = false;
  }
  i2c_master_bus_config_t config = {};
  config.i2c_port = busNo;
  config.sda_io_num = (gpio_num_t)sdaPin;
  config.scl_io_num = (gpio_num_t)sclPin;
  config.clk_source = I2C_CLK_SRC_DEFAULT;
  config.glitch_ignore_cnt = 7;
  config.flags.enable_internal_pullup = pullup;
  const Status status =
      espStatus(i2c_new_master_bus(&config, &context.handle));
  if (status == Status::Ok) {
    context.sdaPin = sdaPin;
    context.sclPin = sclPin;
    context.pullup = pullup;
  } else {
    context.handle = 0;
  }
  return status;
}

inline bool espGpioHigh(int16_t pin) {
#if defined(WIRESTREAM_HOST_TEST_ESP32)
  return WIRESTREAM_ESP32_GPIO_GET(pin);
#else
  return gpio_get_level((gpio_num_t)pin) != 0;
#endif
}

inline Status espRecoverBus(uint8_t busNo, int16_t sdaPin, int16_t sclPin) {
#if defined(WIRESTREAM_NO_RECOVERY)
  (void)busNo;
  (void)sdaPin;
  (void)sclPin;
  return Status::BusStuck;
#else
  const Status status =
      espStatus(i2c_master_bus_reset(espBus(busNo).handle));
  if (status != Status::Ok) return status;
  return espGpioHigh(sdaPin) && espGpioHigh(sclPin) ? Status::Ok
                                                    : Status::BusStuck;
#endif
}

template <uint8_t BusNo, int16_t SdaPin, int16_t SclPin, uint32_t SpeedHz,
          uint32_t TimeoutUs, uint16_t Address, bool TenBit>
inline EspDeviceSlot &espDeviceSlot() {
  static EspDeviceSlot slot;
  return slot;
}

template <uint8_t BusNo, int16_t SdaPin, int16_t SclPin, uint32_t SpeedHz,
          uint32_t TimeoutUs, uint16_t Address, bool TenBit>
inline Status ensureEspDevice(i2c_master_dev_handle_t &handle) {
  EspDeviceSlot &slot =
      espDeviceSlot<BusNo, SdaPin, SclPin, SpeedHz, TimeoutUs, Address,
                    TenBit>();
  Status status = checkTransferSpeed(BusNo, SpeedHz);
  if (status != Status::Ok) return status;
  const int16_t sdaPin =
      SdaPin < 0 ? espDefaultSdaPin() : SdaPin;
  const int16_t sclPin =
      SclPin < 0 ? espDefaultSclPin() : SclPin;
  status = ensureEspBus(BusNo, sdaPin, sclPin, false);
  if (status != Status::Ok) return status;
  EspBusContext &context = espBus(BusNo);
  if (!slot.handle) {
    i2c_device_config_t config = {};
    config.dev_addr_length =
        TenBit ? I2C_ADDR_BIT_LEN_10 : I2C_ADDR_BIT_LEN_7;
    config.device_address = Address;
    config.scl_speed_hz = SpeedHz;
    config.scl_wait_us = TimeoutUs;
    i2c_master_dev_handle_t created = 0;
    status =
        espStatus(i2c_master_bus_add_device(context.handle, &config, &created));
    if (status != Status::Ok) return status;
    slot.handle = created;
    bool linked = false;
    for (EspDeviceSlot *current = context.devices; current;
         current = current->next) {
      if (current == &slot) {
        linked = true;
        break;
      }
    }
    if (!linked) {
      slot.next = context.devices;
      context.devices = &slot;
    }
  }
  handle = slot.handle;
  return Status::Ok;
}

inline void espSetOperation(i2c_operation_job_t &op,
                            i2c_master_command_t command) {
  op.command = command;
}

inline void espSetWrite(i2c_operation_job_t &op, const uint8_t *data,
                        size_t size) {
  op.command = I2C_MASTER_CMD_WRITE;
  op.write.ack_check = true;
  op.write.data = const_cast<uint8_t *>(data);
  op.write.total_bytes = size;
}

inline void espSetRead(i2c_operation_job_t &op, uint8_t *data, size_t size,
                       i2c_ack_value_t ack) {
  op.command = I2C_MASTER_CMD_READ;
  op.read.ack_value = ack;
  op.read.data = data;
  op.read.total_bytes = size;
}

inline Status espExecute(uint8_t busNo, i2c_master_dev_handle_t handle,
                         i2c_operation_job_t *operations, size_t count,
                         uint32_t timeoutUs, uint32_t speedHz, Stop stop) {
  Status status = checkTransferSpeed(busNo, speedHz);
  if (status != Status::Ok) return status;
  status = espStatus(i2c_master_execute_defined_operations(
      handle, operations, count, espTimeoutMs(timeoutUs)));
  if (status != Status::Ok && status != Status::InvalidArg) {
    const Status resetStatus =
        espStatus(i2c_master_bus_reset(espBus(busNo).handle));
    if (resetStatus != Status::Ok) status = resetStatus;
  }
  recordTransfer(busNo, speedHz, stop, status);
  return status;
}

template <uint8_t BusNo, int16_t SdaPin, int16_t SclPin, uint32_t SpeedHz,
          uint32_t TimeoutUs>
inline Status ensureEspRawDevice(i2c_master_dev_handle_t &handle) {
  return ensureEspDevice<BusNo, SdaPin, SclPin, SpeedHz, TimeoutUs,
                         I2C_DEVICE_ADDRESS_NOT_USED, false>(handle);
}

template <typename BusType>
inline EspDeviceSlot &espRuntimeRawSlot() {
  static EspDeviceSlot slot;
  return slot;
}

template <typename BusType>
inline uint32_t &espRuntimeRawSpeed() {
  static uint32_t speed = 0;
  return speed;
}

template <typename BusType>
inline Status ensureEspRuntimeRawDevice(uint32_t speedHz,
                                        i2c_master_dev_handle_t &handle) {
  Status status = checkTransferSpeed(BusType::busNo, speedHz);
  if (status != Status::Ok) return status;
  const int16_t sda =
      BusType::sdaPin < 0 ? espDefaultSdaPin() : BusType::sdaPin;
  const int16_t scl =
      BusType::sclPin < 0 ? espDefaultSclPin() : BusType::sclPin;
  status = ensureEspBus(BusType::busNo, sda, scl, false);
  if (status != Status::Ok) return status;

  EspDeviceSlot &slot = espRuntimeRawSlot<BusType>();
  uint32_t &slotSpeed = espRuntimeRawSpeed<BusType>();
  if (slot.handle && slotSpeed != speedHz) {
    status = espStatus(i2c_master_bus_rm_device(slot.handle));
    if (status != Status::Ok) return status;
    slot.handle = 0;
  }
  if (!slot.handle) {
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = I2C_DEVICE_ADDRESS_NOT_USED;
    config.scl_speed_hz = speedHz;
    config.scl_wait_us = BusType::timeoutUs;
    i2c_master_dev_handle_t created = 0;
    status =
        espStatus(i2c_master_bus_add_device(espBus(BusType::busNo).handle,
                                            &config, &created));
    if (status != Status::Ok) return status;
    slot.handle = created;
    slotSpeed = speedHz;

    bool linked = false;
    for (EspDeviceSlot *current = espBus(BusType::busNo).devices; current;
         current = current->next) {
      if (current == &slot) {
        linked = true;
        break;
      }
    }
    if (!linked) {
      slot.next = espBus(BusType::busNo).devices;
      espBus(BusType::busNo).devices = &slot;
    }
  }
  handle = slot.handle;
  return Status::Ok;
}
#endif

#if WIRESTREAM_BACKEND_ID == 5
inline int16_t raDefaultSdaPin() {
#if defined(WIRE_SDA_PIN)
  return (int16_t)WIRE_SDA_PIN;
#else
  return -1;
#endif
}

inline int16_t raDefaultSclPin() {
#if defined(WIRE_SCL_PIN)
  return (int16_t)WIRE_SCL_PIN;
#else
  return -1;
#endif
}

#if defined(WIRE_SDA_PIN)
static constexpr int16_t kRaDefaultSdaPin = (int16_t)WIRE_SDA_PIN;
#else
static constexpr int16_t kRaDefaultSdaPin = -1;
#endif
#if defined(WIRE_SCL_PIN)
static constexpr int16_t kRaDefaultSclPin = (int16_t)WIRE_SCL_PIN;
#else
static constexpr int16_t kRaDefaultSclPin = -1;
#endif

inline uint8_t &activeRaBusNo() {
  static uint8_t busNo = 0;
  return busNo;
}

inline int16_t &activeRaSdaPin() {
  static int16_t pin = -1;
  return pin;
}

inline int16_t &activeRaSclPin() {
  static int16_t pin = -1;
  return pin;
}

inline uint32_t &activeRaSpeed() {
  static uint32_t speed = 0;
  return speed;
}

inline Status &raLastStatus() {
  static Status status = Status::Ok;
  return status;
}

#if defined(WIRESTREAM_HOST_TEST_RENESAS)
inline Status raEnsureBus(uint8_t busNo, int16_t sdaPin, int16_t sclPin,
                          uint32_t speedHz, bool) {
  if (sdaPin < 0) sdaPin = raDefaultSdaPin();
  if (sclPin < 0) sclPin = raDefaultSclPin();
#if defined(PINS_COUNT)
  if (sdaPin >= (int16_t)PINS_COUNT || sclPin >= (int16_t)PINS_COUNT)
    return Status::InvalidArg;
#endif
  const Status status =
      (Status)WIRESTREAM_RENESAS_ENSURE(busNo, sdaPin, sclPin, speedHz);
  if (status == Status::Ok) activeRaSpeed() = speedHz;
  return status;
}
inline void raCloseBus(uint8_t busNo) { WIRESTREAM_RENESAS_CLOSE(busNo); }
inline Status raStart(bool restart, uint32_t loops) {
  return (Status)WIRESTREAM_RENESAS_START(restart, loops);
}
inline Status raWriteByte(uint8_t value, bool address, bool last,
                          uint32_t loops) {
  return (Status)WIRESTREAM_RENESAS_WRITE(value, address, last, loops);
}
inline Status raReadBytes(uint8_t *data, uint16_t length, uint32_t loops,
                          bool stop = true) {
  return (Status)WIRESTREAM_RENESAS_READ(data, length, loops, stop);
}
inline Status raStop(uint32_t loops) {
  if (!WIRESTREAM_RENESAS_ACTIVE()) return Status::Ok;
  return (Status)WIRESTREAM_RENESAS_STOP(loops);
}
inline Status raRecoverPins(int16_t sdaPin, int16_t sclPin) {
  return (Status)WIRESTREAM_RENESAS_RECOVER(sdaPin, sclPin);
}
inline bool raActive() { return WIRESTREAM_RENESAS_ACTIVE(); }
inline void raSetActive(bool active) {
  WIRESTREAM_RENESAS_SET_ACTIVE(active);
}
inline Status raReset() {
  WIRESTREAM_RENESAS_RESET();
  const Status status =
      raEnsureBus(activeRaBusNo(), activeRaSdaPin(), activeRaSclPin(),
                  activeRaSpeed(), false);
  raLastStatus() = status;
  return status;
}
inline void raSetSpeed(uint32_t speedHz) {
  raLastStatus() = raEnsureBus(activeRaBusNo(), activeRaSdaPin(),
                               activeRaSclPin(), speedHz, false);
}
#else
struct RaBusContext {
  iic_master_instance_ctrl_t ctrl;
  iic_master_extended_cfg_t extend;
  i2c_master_cfg_t cfg;
  int16_t sdaPin;
  int16_t sclPin;
  uint32_t speedHz;
  bool opened;
  bool active;
  bool irqAssigned;
  bool pullup;

  RaBusContext()
      : sdaPin(-1), sclPin(-1), speedHz(0), opened(false), active(false),
        irqAssigned(false), pullup(false) {}
};

inline RaBusContext &raBus(uint8_t busNo) {
  static RaBusContext contexts[3];
  return contexts[busNo];
}

inline void raCallback(i2c_master_callback_args_t *) {}

inline bool raConfigurePins(int16_t sdaPin, int16_t sclPin, bool pullup) {
  if (sdaPin < 0 || sclPin < 0 || sdaPin == sclPin ||
      sdaPin >= (int16_t)PINS_COUNT || sclPin >= (int16_t)PINS_COUNT)
    return false;
  auto sclConfigs = getPinCfgs(sclPin, PIN_CFG_REQ_SCL);
  auto sdaConfigs = getPinCfgs(sdaPin, PIN_CFG_REQ_SDA);
  uint16_t sclConfig = 0;
  uint16_t sdaConfig = 0;
  for (size_t i = 0; i < sclConfigs.size(); ++i) {
    for (size_t j = 0; j < sdaConfigs.size(); ++j) {
      if (sclConfigs[i] && sdaConfigs[j] &&
          GET_CHANNEL(sclConfigs[i]) == GET_CHANNEL(sdaConfigs[j]) &&
          !IS_SCI(sclConfigs[i]) && !IS_SCI(sdaConfigs[j])) {
        sclConfig = sclConfigs[i];
        sdaConfig = sdaConfigs[j];
        break;
      }
    }
    if (sclConfig && sdaConfig) break;
  }
  if (!sclConfig || !sdaConfig) return false;
  const uint8_t channel = GET_CHANNEL(sclConfig);
  if (channel > 2 || channel != activeRaBusNo()) return false;
  const uint32_t pullupFlag = pullup ? IOPORT_CFG_PULLUP_ENABLE : 0;
  const uint32_t pinFlags = pullupFlag | IOPORT_CFG_DRIVE_MID_IIC |
                            IOPORT_CFG_PERIPHERAL_PIN | IOPORT_PERIPHERAL_IIC;
  return R_IOPORT_PinCfg(&g_ioport_ctrl, g_pin_cfg[sdaPin].pin, pinFlags) ==
             FSP_SUCCESS &&
         R_IOPORT_PinCfg(&g_ioport_ctrl, g_pin_cfg[sclPin].pin, pinFlags) ==
             FSP_SUCCESS;
}

inline bool raSetClock(iic_master_extended_cfg_t &extend, uint32_t speedHz) {
  const int clockDivisor =
      (int)(R_FSP_SystemClockHzGet(BSP_FEATURE_SCI_CLOCK) / 48000000u) - 1;
  extend.timeout_mode = IIC_MASTER_TIMEOUT_MODE_SHORT;
  extend.timeout_scl_low = IIC_MASTER_TIMEOUT_SCL_LOW_ENABLED;
  if (speedHz == 100000) {
    extend.clock_settings.brl_value = 27;
    extend.clock_settings.brh_value = 26;
    extend.clock_settings.cks_value = (uint8_t)(2 + clockDivisor);
  } else if (speedHz == 400000) {
    extend.clock_settings.brl_value = 16;
    extend.clock_settings.brh_value = 15;
    extend.clock_settings.cks_value = (uint8_t)clockDivisor;
  } else if (speedHz == 1000000) {
#if defined(BSP_FEATURE_IIC_FAST_MODE_PLUS) && BSP_FEATURE_IIC_FAST_MODE_PLUS
    extend.clock_settings.brl_value = 6;
    extend.clock_settings.brh_value = 5;
    extend.clock_settings.cks_value = 0;
#else
    return false;
#endif
  } else {
    return false;
  }
  return true;
}

inline Status raOpen(uint8_t busNo, int16_t sdaPin, int16_t sclPin,
                     uint32_t speedHz, bool pullup) {
  if (busNo > 2 || !raConfigurePins(sdaPin, sclPin, pullup))
    return Status::InvalidArg;
  RaBusContext &context = raBus(busNo);
  if (context.opened && context.sdaPin != sdaPin) return Status::InvalidArg;
  if (context.opened && context.sclPin != sclPin) return Status::InvalidArg;
  if (context.opened && context.speedHz == speedHz) {
    context.pullup = pullup;
    return Status::Ok;
  }
  if (context.opened) {
    R_IIC_MASTER_Close(&context.ctrl);
    context.opened = false;
  }

  memset(&context.ctrl, 0, sizeof(context.ctrl));
  if (!context.irqAssigned) memset(&context.cfg, 0, sizeof(context.cfg));
  context.cfg.channel = busNo;
  context.cfg.rate = (i2c_master_rate_t)speedHz;
  context.cfg.slave = 0;
  context.cfg.addr_mode = I2C_MASTER_ADDR_MODE_7BIT;
  context.cfg.p_transfer_tx = 0;
  context.cfg.p_transfer_rx = 0;
  context.cfg.p_callback = raCallback;
  context.cfg.p_context = &context;
  context.cfg.p_extend = &context.extend;
  context.cfg.ipl = 12;
  if (!context.irqAssigned) {
    context.cfg.rxi_irq = FSP_INVALID_VECTOR;
    context.cfg.txi_irq = FSP_INVALID_VECTOR;
    context.cfg.tei_irq = FSP_INVALID_VECTOR;
    context.cfg.eri_irq = FSP_INVALID_VECTOR;
  }
  if (!raSetClock(context.extend, speedHz)) return Status::InvalidArg;

  if (!context.irqAssigned) {
    I2CIrqReq_t request = {&context.cfg, 0};
    if (!IRQManager::getInstance().addPeripheral(IRQ_I2C_MASTER, &request))
      return Status::BusStuck;
    context.irqAssigned = true;
  }
  if (R_IIC_MASTER_Open(&context.ctrl, &context.cfg) != FSP_SUCCESS)
    return Status::BusStuck;
  context.ctrl.p_reg->ICIER = 0;
  context.sdaPin = sdaPin;
  context.sclPin = sclPin;
  context.speedHz = speedHz;
  context.opened = true;
  context.active = false;
  context.pullup = pullup;
  return Status::Ok;
}

inline Status raEnsureBus(uint8_t busNo, int16_t sdaPin, int16_t sclPin,
                          uint32_t speedHz, bool pullup) {
  if (sdaPin < 0) sdaPin = raDefaultSdaPin();
  if (sclPin < 0) sclPin = raDefaultSclPin();
  if (sdaPin < 0 || sclPin < 0 || sdaPin == sclPin)
    return Status::InvalidArg;
#if defined(PINS_COUNT)
  if (sdaPin >= (int16_t)PINS_COUNT || sclPin >= (int16_t)PINS_COUNT)
    return Status::InvalidArg;
#endif
  return raOpen(busNo, sdaPin, sclPin, speedHz, pullup);
}

inline void raCloseBus(uint8_t busNo) {
  RaBusContext &context = raBus(busNo);
  if (context.opened) {
    R_IIC_MASTER_Close(&context.ctrl);
    R_IOPORT_PinCfg(0, g_pin_cfg[context.sdaPin].pin,
                    IOPORT_CFG_PORT_DIRECTION_INPUT);
    R_IOPORT_PinCfg(0, g_pin_cfg[context.sclPin].pin,
                    IOPORT_CFG_PORT_DIRECTION_INPUT);
  }
  context.opened = false;
  context.active = false;
  context.sdaPin = -1;
  context.sclPin = -1;
}

inline R_IIC0_Type *raRegister() {
  return raBus(activeRaBusNo()).ctrl.p_reg;
}

inline Status raHardwareError(bool address) {
  R_IIC0_Type *reg = raRegister();
  if (reg->ICSR2_b.AL) return Status::ArbitrationLost;
  if (reg->ICSR2_b.TMOF) return Status::Timeout;
  if (reg->ICSR2_b.NACKF) return address ? Status::AddrNack : Status::DataNack;
  return Status::Ok;
}

inline Status raWait(uint8_t mask, uint32_t loops, bool address) {
  R_IIC0_Type *reg = raRegister();
  while (loops--) {
    const Status error = raHardwareError(address);
    if (error != Status::Ok) return error;
    if (reg->ICSR2 & mask) return Status::Ok;
  }
  return Status::Timeout;
}

inline Status raStart(bool restart, uint32_t loops) {
  R_IIC0_Type *reg = raRegister();
  if (!restart) {
    while (reg->ICCR2_b.BBSY) {
      if (loops <= 1) return Status::Timeout;
      --loops;
    }
  }
  reg->ICSR2 &= (uint8_t)~0x1FU;
  reg->ICCR2 = (uint8_t)(restart ? 0x04U : 0x02U);
  Status status = raWait(0x04U, loops, true);
  if (status == Status::Ok) {
    reg->ICSR2 &= (uint8_t)~0x04U;
    raBus(activeRaBusNo()).active = true;
  }
  return status;
}

inline Status raWriteByte(uint8_t value, bool address, bool last,
                          uint32_t loops) {
  R_IIC0_Type *reg = raRegister();
  Status status = raWait(0x80U, loops, address);
  if (status != Status::Ok) return status;
  reg->ICSR2 &= (uint8_t)~0x40U;
  reg->ICDRT = value;
  return raWait(last ? 0x40U : 0x80U, loops, address);
}

inline void raSetAck(bool nack) {
  R_IIC0_Type *reg = raRegister();
  reg->ICMR3_b.ACKWP = 1;
  reg->ICMR3_b.ACKBT = nack;
  reg->ICMR3_b.ACKWP = 0;
}

inline Status raReadBytes(uint8_t *data, uint16_t length, uint32_t loops,
                          bool stop = true) {
  if (!data || length == 0) return Status::InvalidArg;
  R_IIC0_Type *reg = raRegister();
  if (length <= 2) reg->ICMR3_b.WAIT = 1;
  if (length == 1) raSetAck(true);
  Status status = raWait(0x20U, loops, false);
  if (status != Status::Ok) return status;
  volatile uint8_t discard = reg->ICDRR;
  (void)discard;

  for (uint16_t i = 0; i < length; ++i) {
    const uint16_t remaining = (uint16_t)(length - i);
    if (remaining == 2) raSetAck(true);
    status = raWait(0x20U, loops, false);
    if (status != Status::Ok) return status;
    if (remaining == 1 && stop) reg->ICCR2 = 0x08U;
    data[i] = reg->ICDRR;
    if (remaining == 3) reg->ICMR3_b.WAIT = 1;
    if (remaining == 1) reg->ICMR3_b.WAIT = 0;
  }
  if (stop) {
    status = raWait(0x08U, loops, false);
    reg->ICSR2 &= (uint8_t)~0x08U;
    raBus(activeRaBusNo()).active = false;
  }
  raSetAck(false);
  return status;
}

inline Status raStop(uint32_t loops) {
  RaBusContext &context = raBus(activeRaBusNo());
  if (!context.active) return Status::Ok;
  R_IIC0_Type *reg = raRegister();
  Status status = Status::Ok;
  if (reg->ICSR2_b.NACKF) {
    reg->ICSR2 &= (uint8_t)~0x10U;
  } else {
    status = raWait(0x40U, loops, false);
    if (status != Status::Ok) return status;
  }
  reg->ICSR2 &= (uint8_t)~0x08U;
  reg->ICCR2 = 0x08U;
  status = raWait(0x08U, loops, false);
  reg->ICSR2 &= (uint8_t)~0x08U;
  context.active = false;
  return status;
}

inline bool raActive() { return raBus(activeRaBusNo()).active; }
inline void raSetActive(bool active) {
  raBus(activeRaBusNo()).active = active;
}
inline Status raReset() {
  RaBusContext &context = raBus(activeRaBusNo());
  context.active = false;
  if (!context.opened) return Status::Ok;
  const int16_t sdaPin = context.sdaPin;
  const int16_t sclPin = context.sclPin;
  const uint32_t speedHz = context.speedHz;
  const bool pullup = context.pullup;
  const fsp_err_t abortStatus = R_IIC_MASTER_Abort(&context.ctrl);
  context.ctrl.p_reg->ICIER = 0;
  R_IIC_MASTER_Close(&context.ctrl);
  context.opened = false;
  if (abortStatus != FSP_SUCCESS) return Status::BusStuck;
  return raOpen(activeRaBusNo(), sdaPin, sclPin, speedHz, pullup);
}

inline Status raRecoverPins(int16_t sdaPin, int16_t sclPin) {
#if defined(WIRESTREAM_NO_RECOVERY)
  (void)sdaPin;
  (void)sclPin;
  return Status::BusStuck;
#else
  pinMode(sdaPin, INPUT_PULLUP);
  pinMode(sclPin, INPUT_PULLUP);
  delayMicroseconds(5);
  if (digitalRead(sdaPin) && digitalRead(sclPin)) return Status::Ok;
  for (uint8_t i = 0; i < 9 && !digitalRead(sdaPin); ++i) {
    digitalWrite(sclPin, LOW);
    pinMode(sclPin, OUTPUT);
    delayMicroseconds(5);
    pinMode(sclPin, INPUT_PULLUP);
    delayMicroseconds(5);
    uint32_t loops = timeoutLoops(1000);
    while (!digitalRead(sclPin) && loops--) {
    }
    if (!loops) return Status::BusStuck;
  }
  if (!digitalRead(sdaPin) || !digitalRead(sclPin)) return Status::BusStuck;
  digitalWrite(sdaPin, LOW);
  pinMode(sdaPin, OUTPUT);
  delayMicroseconds(5);
  pinMode(sclPin, INPUT_PULLUP);
  delayMicroseconds(5);
  pinMode(sdaPin, INPUT_PULLUP);
  delayMicroseconds(5);
  return Status::Ok;
#endif
}

inline void raSetSpeed(uint32_t speedHz) {
  raLastStatus() =
      raEnsureBus(activeRaBusNo(), activeRaSdaPin(), activeRaSclPin(),
                  speedHz, false);
}
#endif

inline void selectRaBus(uint8_t busNo, int16_t sdaPin, int16_t sclPin) {
  activeRaBusNo() = busNo;
  activeRaSdaPin() = sdaPin < 0 ? raDefaultSdaPin() : sdaPin;
  activeRaSclPin() = sclPin < 0 ? raDefaultSclPin() : sclPin;
}
#endif

// --- pin helpers (bus recovery / pull-ups) ---------------------------------
#if WIRESTREAM_BACKEND_ID == 3
#if defined(PICO_RP2350A)
static constexpr int16_t kRpGpioMax = PICO_RP2350A ? 29 : 47;
#elif defined(__PICO_RP2350A)
static constexpr int16_t kRpGpioMax = __PICO_RP2350A ? 29 : 47;
#elif defined(PICO_RP2350)
static constexpr int16_t kRpGpioMax = 47;
#else
static constexpr int16_t kRpGpioMax = 29;
#endif
#endif

inline void delayUsApprox(uint16_t us) {
  volatile uint32_t n = (uint32_t)us * (F_CPU / 1000000UL) / 4UL;
  while (n--) {
  }
}

#if WIRESTREAM_BACKEND_ID == 3
#ifndef WIRESTREAM_RP2040_GPIO_GET
#define WIRESTREAM_RP2040_GPIO_GET(pin) gpio_get(pin)
#define WIRESTREAM_RP2040_GPIO_PUT(pin, value) gpio_put(pin, value)
#define WIRESTREAM_RP2040_GPIO_DIR(pin, output) gpio_set_dir(pin, output)
#define WIRESTREAM_RP2040_GPIO_FUNC(pin, function) gpio_set_function(pin, function)
#define WIRESTREAM_RP2040_GPIO_PULLUP(pin) gpio_pull_up(pin)
#define WIRESTREAM_RP2040_GPIO_NOPULL(pin) gpio_disable_pulls(pin)
#endif

#ifndef WIRESTREAM_RP2040_I2C0
#define WIRESTREAM_RP2040_I2C0 i2c0_hw
#endif
#ifndef WIRESTREAM_RP2040_I2C1
#define WIRESTREAM_RP2040_I2C1 i2c1_hw
#endif

inline i2c_hw_t *&activeI2c() {
  static i2c_hw_t *hw = WIRESTREAM_RP2040_I2C0;
  return hw;
}
inline uint8_t &activeBusNo() {
  static uint8_t busNo = 0;
  return busNo;
}
inline uint8_t &activeSdaPin() {
  static uint8_t pin = 4;
  return pin;
}
inline uint8_t &activeSclPin() {
  static uint8_t pin = 5;
  return pin;
}
inline bool &transactionActive() {
  static bool active[2] = {false, false};
  return active[activeBusNo()];
}
inline bool &pendingRestart() {
  static bool restart[2] = {false, false};
  return restart[activeBusNo()];
}
inline uint16_t &activeAddress() {
  static uint16_t address[2] = {0, 0};
  return address[activeBusNo()];
}
inline bool &activeTenBit() {
  static bool tenBit[2] = {false, false};
  return tenBit[activeBusNo()];
}

inline uint8_t defaultSdaPin(uint8_t busNo) {
  if (busNo == 0) {
#if defined(SDA)
    return (uint8_t)SDA;
#elif defined(PIN_WIRE0_SDA)
    return (uint8_t)PIN_WIRE0_SDA;
#else
    return 4;
#endif
  }
#if defined(PIN_WIRE1_SDA)
  return (uint8_t)PIN_WIRE1_SDA;
#else
  return 26;
#endif
}
inline uint8_t defaultSclPin(uint8_t busNo) {
  if (busNo == 0) {
#if defined(SCL)
    return (uint8_t)SCL;
#elif defined(PIN_WIRE0_SCL)
    return (uint8_t)PIN_WIRE0_SCL;
#else
    return 5;
#endif
  }
#if defined(PIN_WIRE1_SCL)
  return (uint8_t)PIN_WIRE1_SCL;
#else
  return 27;
#endif
}

inline void selectRpBus(uint8_t busNo, int16_t sdaPin, int16_t sclPin) {
  activeBusNo() = busNo;
  activeI2c() = busNo == 0 ? WIRESTREAM_RP2040_I2C0 : WIRESTREAM_RP2040_I2C1;
  activeSdaPin() =
      (uint8_t)(sdaPin < 0 ? defaultSdaPin(busNo) : sdaPin);
  activeSclPin() =
      (uint8_t)(sclPin < 0 ? defaultSclPin(busNo) : sclPin);
}

inline bool sdaHigh() { return WIRESTREAM_RP2040_GPIO_GET(activeSdaPin()); }
inline bool sclHigh() { return WIRESTREAM_RP2040_GPIO_GET(activeSclPin()); }
inline void rpReleasePin(uint8_t pin) {
  WIRESTREAM_RP2040_GPIO_PUT(pin, 0);
  WIRESTREAM_RP2040_GPIO_DIR(pin, false);
}
inline void sdaRelease() { rpReleasePin(activeSdaPin()); }
inline void sclRelease() { rpReleasePin(activeSclPin()); }
inline void sdaDriveLow() {
  WIRESTREAM_RP2040_GPIO_PUT(activeSdaPin(), 0);
  WIRESTREAM_RP2040_GPIO_DIR(activeSdaPin(), true);
}
inline void sclDriveLow() {
  WIRESTREAM_RP2040_GPIO_PUT(activeSclPin(), 0);
  WIRESTREAM_RP2040_GPIO_DIR(activeSclPin(), true);
}
inline void configureRpPins(bool pullup, bool i2cFunction) {
  const gpio_function_t function =
      i2cFunction ? GPIO_FUNC_I2C : GPIO_FUNC_SIO;
  WIRESTREAM_RP2040_GPIO_FUNC(activeSdaPin(), function);
  WIRESTREAM_RP2040_GPIO_FUNC(activeSclPin(), function);
  if (pullup) {
    WIRESTREAM_RP2040_GPIO_PULLUP(activeSdaPin());
    WIRESTREAM_RP2040_GPIO_PULLUP(activeSclPin());
  } else {
    WIRESTREAM_RP2040_GPIO_NOPULL(activeSdaPin());
    WIRESTREAM_RP2040_GPIO_NOPULL(activeSclPin());
  }
}
#elif WIRESTREAM_BACKEND_ID == 4
inline bool sdaHigh() { return true; }
inline bool sclHigh() { return true; }
inline void sdaRelease() {}
inline void sclRelease() {}
inline void sdaDriveLow() {}
inline void sclDriveLow() {}
#elif WIRESTREAM_BACKEND_ID == 5
inline bool sdaHigh() { return digitalRead(activeRaSdaPin()) != 0; }
inline bool sclHigh() { return digitalRead(activeRaSclPin()) != 0; }
inline void sdaRelease() { pinMode(activeRaSdaPin(), INPUT_PULLUP); }
inline void sclRelease() { pinMode(activeRaSclPin(), INPUT_PULLUP); }
inline void sdaDriveLow() {
  digitalWrite(activeRaSdaPin(), LOW);
  pinMode(activeRaSdaPin(), OUTPUT);
}
inline void sclDriveLow() {
  digitalWrite(activeRaSclPin(), LOW);
  pinMode(activeRaSclPin(), OUTPUT);
}
#else
static constexpr uint8_t kSdaBit = WIRESTREAM_SDA_BIT;
static constexpr uint8_t kSclBit = WIRESTREAM_SCL_BIT;

inline bool sdaHigh() { return (WIRESTREAM_SDA_PIN & (1 << kSdaBit)) != 0; }
inline bool sclHigh() { return (WIRESTREAM_SCL_PIN & (1 << kSclBit)) != 0; }
inline void sdaRelease() {
  WIRESTREAM_SDA_DDR &= (uint8_t)~(1 << kSdaBit);
  WIRESTREAM_SDA_PORT |= (uint8_t)(1 << kSdaBit);
}
inline void sclRelease() {
  WIRESTREAM_SCL_DDR &= (uint8_t)~(1 << kSclBit);
  WIRESTREAM_SCL_PORT |= (uint8_t)(1 << kSclBit);
}
inline void sdaDriveLow() {
  WIRESTREAM_SDA_PORT &= (uint8_t)~(1 << kSdaBit);
  WIRESTREAM_SDA_DDR |= (uint8_t)(1 << kSdaBit);
}
inline void sclDriveLow() {
  WIRESTREAM_SCL_PORT &= (uint8_t)~(1 << kSclBit);
  WIRESTREAM_SCL_DDR |= (uint8_t)(1 << kSclBit);
}
#endif

// Bus recovery: pulse SCL up to 9 times until SDA is released, then STOP.
// Leaves the TWI peripheral disabled; the caller re-enables it.
inline Status recoverBus() {
#if defined(WIRESTREAM_NO_RECOVERY)
  return Status::BusStuck;
#elif WIRESTREAM_BACKEND_ID == 4
  return Status::BusStuck;
#elif WIRESTREAM_BACKEND_ID == 5
  return raRecoverPins(activeRaSdaPin(), activeRaSclPin());
#else
#if WIRESTREAM_BACKEND_ID == 1
  WIRESTREAM_TWCR = 0;
#elif WIRESTREAM_BACKEND_ID == 2
  WIRESTREAM_MEGA_MCTRLA = 0;
#else
  activeI2c()->enable = 0;
  configureRpPins(true, false);
#endif
  sdaRelease();
  sclRelease();
  delayUsApprox(5);
  if (sdaHigh() && sclHigh()) return Status::Ok;
  for (uint8_t i = 0; i < 9 && !sdaHigh(); ++i) {
    sclDriveLow();
    delayUsApprox(5);
    sclRelease();
    delayUsApprox(5);
    // Wait out clock stretching (bounded).
    uint32_t guard = timeoutLoops(1000);
    while (!sclHigh() && --guard) {
    }
  }
  if (!sdaHigh() || !sclHigh()) return Status::BusStuck;
  // STOP condition.
  sdaDriveLow();
  delayUsApprox(5);
  sclRelease();
  delayUsApprox(5);
  sdaRelease();
  delayUsApprox(5);
  return Status::Ok;
#endif
}

// --- TWI core (shared, non-template) ---------------------------------------
#if WIRESTREAM_BACKEND_ID == 1
inline uint8_t statusCode() { return (uint8_t)(WIRESTREAM_TWSR & 0xF8); }

inline Status twiReset() {
  WIRESTREAM_TWCR = 0;
  WIRESTREAM_TWCR = (1 << TWEN);
  return Status::Ok;
}

inline bool waitInt(uint32_t loops) {
  while (!(WIRESTREAM_TWCR & (1 << TWINT))) {
    if (loops <= 1) return false;
    --loops;
  }
  return true;
}

inline Status sendStop(uint32_t loops) {
  WIRESTREAM_TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
  while (WIRESTREAM_TWCR & (1 << TWSTO)) {
    if (--loops == 0) {
      twiReset();
      return Status::Timeout;
    }
  }
  return Status::Ok;
}

inline Status startCondition(uint32_t loops) {
  WIRESTREAM_TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
  if (!waitInt(loops)) return Status::Timeout;
  uint8_t st = statusCode();
  if (st == 0x08 || st == 0x10) return Status::Ok; // START / Repeated START
  if (st == 0x38) return Status::ArbitrationLost;
  return Status::BusStuck; // includes bus error 0x00
}

inline Status sendByte(uint8_t b, uint32_t loops, bool stop = false) {
  (void)stop;
  WIRESTREAM_TWDR = b;
  WIRESTREAM_TWCR = (1 << TWINT) | (1 << TWEN);
  if (!waitInt(loops)) return Status::Timeout;
  uint8_t st = statusCode();
  if (st == 0x18 || st == 0x28 || st == 0x40) return Status::Ok;
  if (st == 0x20 || st == 0x48) return Status::AddrNack;
  if (st == 0x30) return Status::DataNack;
  if (st == 0x38) return Status::ArbitrationLost;
  return Status::BusStuck;
}

inline Status recvByte(uint8_t &out, bool ack, uint32_t loops,
                       bool stop = false) {
  (void)stop;
  WIRESTREAM_TWCR = (1 << TWINT) | (1 << TWEN) | (ack ? (1 << TWEA) : 0);
  if (!waitInt(loops)) return Status::Timeout;
  uint8_t st = statusCode();
  if (st == (ack ? 0x50 : 0x58)) {
    out = (uint8_t)WIRESTREAM_TWDR;
    return Status::Ok;
  }
  if (st == 0x38) return Status::ArbitrationLost;
  return Status::BusStuck;
}

inline void applySpeed(uint32_t twbr, uint8_t prescalerBits, uint32_t) {
  WIRESTREAM_TWSR = prescalerBits;
  WIRESTREAM_TWBR = (uint8_t)twbr;
}
#elif WIRESTREAM_BACKEND_ID == 2
inline uint8_t megaStatus() { return (uint8_t)WIRESTREAM_MEGA_MSTATUS; }

inline Status waitMegaFlag(uint8_t flag, uint32_t loops) {
  while (loops--) {
    const uint8_t status = megaStatus();
    if (status & TWI_ARBLOST_bm) return Status::ArbitrationLost;
    if (status & TWI_BUSERR_bm) return Status::BusStuck;
    if (status & flag) return Status::Ok;
  }
  return Status::Timeout;
}

inline Status twiReset() {
  WIRESTREAM_MEGA_MCTRLA = 0;
  WIRESTREAM_MEGA_MSTATUS = TWI_BUSSTATE_IDLE_gc;
  WIRESTREAM_MEGA_MCTRLA = TWI_ENABLE_bm;
  return Status::Ok;
}

inline Status sendStop(uint32_t loops) {
  const uint8_t ackAction =
      (uint8_t)WIRESTREAM_MEGA_MCTRLB & TWI_ACKACT_bm;
  WIRESTREAM_MEGA_MCTRLB =
      (uint8_t)(ackAction | TWI_MCMD_STOP_gc);
  while (loops--) {
    if ((megaStatus() & TWI_BUSSTATE_gm) != TWI_BUSSTATE_OWNER_gc) {
      return Status::Ok;
    }
  }
  twiReset();
  return Status::Timeout;
}

inline void applySpeed(uint32_t baud, uint8_t, uint32_t actualHz) {
  WIRESTREAM_MEGA_MBAUD = (uint8_t)baud;
  uint8_t control = (uint8_t)WIRESTREAM_MEGA_CTRLA;
  if (actualHz > 400000) {
    control |= TWI_FMPEN_bm;
  } else {
    control &= (uint8_t)~TWI_FMPEN_bm;
  }
  WIRESTREAM_MEGA_CTRLA = control;
}

inline Status startMegaAddress(uint8_t addressByte, uint32_t loops) {
  WIRESTREAM_MEGA_MADDR = addressByte;
  const uint8_t flag = (addressByte & 1) ? TWI_RIF_bm : TWI_WIF_bm;
  while (loops--) {
    const uint8_t status = megaStatus();
    if (status & TWI_ARBLOST_bm) return Status::ArbitrationLost;
    if (status & TWI_BUSERR_bm) return Status::BusStuck;
    if (status & flag) {
      return (status & TWI_RXACK_bm) ? Status::AddrNack : Status::Ok;
    }
    if (status & (TWI_WIF_bm | TWI_RIF_bm)) {
      return (status & TWI_RXACK_bm) ? Status::AddrNack : Status::BusStuck;
    }
  }
  return Status::Timeout;
}

inline Status sendByte(uint8_t b, uint32_t loops, bool stop = false) {
  (void)stop;
  WIRESTREAM_MEGA_MDATA = b;
  Status st = waitMegaFlag(TWI_WIF_bm, loops);
  if (st != Status::Ok) return st;
  return (megaStatus() & TWI_RXACK_bm) ? Status::DataNack : Status::Ok;
}

inline Status recvByte(uint8_t &out, bool ack, uint32_t loops,
                       bool stop = false) {
  (void)stop;
  Status st = waitMegaFlag(TWI_RIF_bm, loops);
  if (st != Status::Ok) return st;
  if (!ack) WIRESTREAM_MEGA_MCTRLB = TWI_ACKACT_bm;
  out = (uint8_t)WIRESTREAM_MEGA_MDATA;
  if (ack) WIRESTREAM_MEGA_MCTRLB = TWI_MCMD_RECVTRANS_gc;
  return Status::Ok;
}
#elif WIRESTREAM_BACKEND_ID == 3
static constexpr uint32_t kRpTxEmpty = 0x10;
static constexpr uint32_t kRpStopDetected = 0x200;
static constexpr uint32_t kRpTxAbort = 0x40;
static constexpr uint32_t kRpRxNotEmpty = 0x08;

inline Status rpAbortStatus(uint32_t loops) {
  const uint32_t source = activeI2c()->tx_abrt_source;
  const uint32_t clear = activeI2c()->clr_tx_abrt;
  (void)clear;
  bool stopped = false;
  for (;;) {
    if (activeI2c()->raw_intr_stat & kRpStopDetected) {
      const uint32_t stopClear = activeI2c()->clr_stop_det;
      (void)stopClear;
      stopped = true;
      break;
    }
    if (loops <= 1) break;
    --loops;
  }
  transactionActive() = false;
  pendingRestart() = false;
  if (!stopped) return Status::Timeout;
  if (source & 0x1000) return Status::ArbitrationLost;
  if (source & 0x07) return Status::AddrNack;
  if (source & 0x08) return Status::DataNack;
  return Status::BusStuck;
}

inline Status rpWaitTx(uint32_t loops) {
  while (loops) {
    --loops;
    if (activeI2c()->raw_intr_stat & kRpTxAbort) return rpAbortStatus(loops);
    if (activeI2c()->raw_intr_stat & kRpTxEmpty) return Status::Ok;
  }
  return Status::Timeout;
}

inline Status rpWaitStop(uint32_t loops) {
  while (loops) {
    --loops;
    const uint32_t raw = activeI2c()->raw_intr_stat;
    if (raw & kRpTxAbort) return rpAbortStatus(loops);
    if (raw & kRpStopDetected) {
      const uint32_t clear = activeI2c()->clr_stop_det;
      (void)clear;
      transactionActive() = false;
      pendingRestart() = false;
      return Status::Ok;
    }
  }
  return Status::Timeout;
}

inline Status twiReset() {
  i2c_hw_t *hw = activeI2c();
  hw->enable = 0;
  const uint32_t clear = hw->clr_intr;
  (void)clear;
  hw->enable = 1;
  transactionActive() = false;
  pendingRestart() = false;
  return Status::Ok;
}

inline Status sendStop(uint32_t loops) { return rpWaitStop(loops); }

inline void applySpeed(uint32_t halfPeriod, uint8_t, uint32_t) {
  i2c_hw_t *hw = activeI2c();
  const uint32_t highCount = rpHighCount(halfPeriod);
  const uint32_t lowCount = rpLowCount(halfPeriod);
  const uint32_t spikeLength =
      lowCount < 16 ? 1 : (lowCount / 16 > 255 ? 255 : lowCount / 16);
  const uint32_t tenBit = (hw->con & 0x10U);
  if (transactionActive()) return;
  hw->enable = 0;
  hw->fs_scl_hcnt = highCount;
  hw->fs_scl_lcnt = lowCount;
  hw->fs_spklen = spikeLength;
  hw->sda_hold = ((F_CPU * 3UL) / 10000000UL) + 1UL;
  hw->con = 0x165UL | tenBit;
  hw->tx_tl = 0;
  hw->rx_tl = 0;
  hw->enable = 1;
}

inline Status startRpAddress(uint16_t address, bool tenBit) {
  i2c_hw_t *hw = activeI2c();
  if (!transactionActive() || activeAddress() != address ||
      activeTenBit() != tenBit) {
    hw->enable = 0;
    hw->tar = address;
    hw->con = (hw->con & ~0x10UL) | (tenBit ? 0x10UL : 0);
    hw->enable = 1;
    activeAddress() = address;
    activeTenBit() = tenBit;
    const uint32_t clear = hw->clr_tx_abrt;
    (void)clear;
  }
  pendingRestart() = transactionActive();
  return Status::Ok;
}

inline Status queueRpCommand(uint32_t command, uint32_t loops) {
  i2c_hw_t *hw = activeI2c();
  while (!(hw->status & 0x02U)) {
    if (hw->raw_intr_stat & kRpTxAbort) return rpAbortStatus(loops);
    if (loops <= 1) return Status::Timeout;
    --loops;
  }
  hw->data_cmd = command | (pendingRestart() ? 0x400UL : 0);
  pendingRestart() = false;
  transactionActive() = true;
  return rpWaitTx(loops);
}

inline Status sendByte(uint8_t b, uint32_t loops, bool stop = false) {
  return queueRpCommand((uint32_t)b | (stop ? 0x200UL : 0), loops);
}

inline Status recvByte(uint8_t &out, bool ack, uint32_t loops,
                       bool stop = false) {
  i2c_hw_t *hw = activeI2c();
  (void)ack;
  Status st = queueRpCommand(0x100UL | (stop ? 0x200UL : 0), loops);
  if (st != Status::Ok) return st;
  while (!(hw->status & kRpRxNotEmpty)) {
    if (hw->raw_intr_stat & kRpTxAbort) return rpAbortStatus(loops);
    if (loops <= 1) return Status::Timeout;
    --loops;
  }
  out = (uint8_t)hw->data_cmd;
  return Status::Ok;
}
#elif WIRESTREAM_BACKEND_ID == 5
inline Status twiReset() {
  const Status status = raReset();
  raLastStatus() = status;
  return status;
}

inline Status sendStop(uint32_t loops) { return raStop(loops); }

inline void applySpeed(uint32_t speed, uint8_t, uint32_t) {
  raSetSpeed(speed);
}

inline Status startCondition(uint32_t loops) {
  return raLastStatus() == Status::Ok
             ? raStart(raActive(), loops)
             : raLastStatus();
}

inline Status sendByte(uint8_t value, uint32_t loops, bool stop = false) {
  (void)stop;
  return raLastStatus() == Status::Ok
             ? raWriteByte(value, false, false, loops)
             : raLastStatus();
}

inline Status recvByte(uint8_t &out, bool ack, uint32_t loops, bool stop = false) {
  (void)ack;
  return raLastStatus() == Status::Ok ? raReadBytes(&out, 1, loops, stop)
                                      : raLastStatus();
}
#endif

#if WIRESTREAM_BACKEND_ID == 4
inline Status twiReset() { return Status::Ok; }
inline Status sendStop(uint32_t) { return Status::Ok; }
inline Status startCondition(uint32_t) { return Status::InvalidArg; }
inline Status sendByte(uint8_t, uint32_t, bool = false) {
  return Status::InvalidArg;
}
inline Status recvByte(uint8_t &, bool, uint32_t, bool = false) {
  return Status::InvalidArg;
}
inline void applySpeed(uint32_t, uint8_t, uint32_t) {}
#endif

inline Status applySpeedChecked(uint8_t busNo, uint32_t twbr,
                                uint8_t prescalerBits, uint32_t actualHz) {
  const Status status = checkTransferSpeed(busNo, actualHz);
  if (status != Status::Ok) return status;
  applySpeed(twbr, prescalerBits, actualHz);
  return Status::Ok;
}

inline Status startAddress(uint8_t addressByte, uint32_t loops) {
#if WIRESTREAM_BACKEND_ID == 1
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  return sendByte(addressByte, loops);
#elif WIRESTREAM_BACKEND_ID == 2
  return startMegaAddress(addressByte, loops);
#elif WIRESTREAM_BACKEND_ID == 3
  (void)loops;
  return startRpAddress((uint16_t)(addressByte >> 1), false);
#elif WIRESTREAM_BACKEND_ID == 5
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  return raWriteByte(addressByte, true, false, loops);
#else
  (void)addressByte;
  (void)loops;
  return Status::InvalidArg;
#endif
}

inline Status startRepeatedAddress(uint8_t addressByte, uint32_t loops) {
  return startAddress(addressByte, loops);
}

// Error cleanup / STOP handling shared by all transactions.
inline void releaseAfterArbitration() {
#if WIRESTREAM_BACKEND_ID == 1
  WIRESTREAM_TWCR = (1 << TWEN);
#elif WIRESTREAM_BACKEND_ID == 2
  WIRESTREAM_MEGA_MCTRLB = 0;
#elif WIRESTREAM_BACKEND_ID == 3
  transactionActive() = false;
  pendingRestart() = false;
#elif WIRESTREAM_BACKEND_ID == 5
  raSetActive(false);
#endif
}

inline Status finishCore(Status st, uint32_t loops, Stop stop) {
  bool stopAttempted = false;
#if WIRESTREAM_BACKEND_ID == 3 || WIRESTREAM_BACKEND_ID == 4
  (void)stopAttempted;
#endif
  if (st == Status::Ok) {
    if (stop == Stop::No) return Status::Ok;
    st = sendStop(loops);
    if (st == Status::Ok) return Status::Ok;
    stopAttempted = true;
  }
  if (st == Status::ArbitrationLost) {
    releaseAfterArbitration();
  } else if (st == Status::Timeout || st == Status::BusStuck) {
    const Status resetStatus = twiReset();
    if (resetStatus != Status::Ok) return resetStatus;
  } else {
#if WIRESTREAM_BACKEND_ID == 3
    transactionActive() = false;
    pendingRestart() = false;
#elif WIRESTREAM_BACKEND_ID != 4
    if (stopAttempted) {
      const Status resetStatus = twiReset();
      if (resetStatus != Status::Ok) return resetStatus;
    } else {
      const Status stopStatus = sendStop(loops);
      if (stopStatus == Status::ArbitrationLost) {
        releaseAfterArbitration();
      } else if (stopStatus != Status::Ok) {
        const Status resetStatus = twiReset();
        if (resetStatus != Status::Ok) return resetStatus;
      }
    }
#endif
  }
  return st;
}

inline Status finish(Status st, uint32_t loops, Stop stop, uint8_t busNo,
                     uint32_t speedHz) {
  const Status result = finishCore(st, loops, stop);
  recordTransfer(busNo, speedHz, stop, result);
  return result;
}

#if WIRESTREAM_BACKEND_ID == 3
inline Status probeRpAddress(uint16_t address, bool tenBit,
                             uint32_t loops, uint8_t busNo,
                             uint32_t speedHz) {
  Status st = startRpAddress(address, tenBit);
  if (st != Status::Ok) return st;
  uint8_t discard = 0;
  st = recvByte(discard, false, loops, true);
  return finish(st, loops, Stop::Yes, busNo, speedHz);
}
#endif

#if WIRESTREAM_BACKEND_ID == 1 || WIRESTREAM_BACKEND_ID == 2
// The second (low) byte of a 10-bit address goes through the data-byte
// path on classic AVR / megaAVR, so its NACK surfaces as DataNack.
// It is still an address-phase NACK; report it as AddrNack to match
// the other backends (and waitReady()'s ACK polling).
inline Status sendSecondAddressByte(uint8_t b, uint32_t loops) {
  const Status st = sendByte(b, loops);
  return st == Status::DataNack ? Status::AddrNack : st;
}
#endif

// Address phases. Addr::tenBit is a compile-time constant, so the unused
// branch is eliminated by the compiler.
template <typename Addr>
inline Status startWriteAddr(uint32_t loops) {
#if WIRESTREAM_BACKEND_ID == 1
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  st = sendByte(Addr::firstW, loops);
  if (st != Status::Ok) return st;
  if (Addr::tenBit) st = sendSecondAddressByte(Addr::second, loops);
  return st;
#elif WIRESTREAM_BACKEND_ID == 2
  Status st = startMegaAddress(Addr::firstW, loops);
  if (st != Status::Ok) return st;
  if (Addr::tenBit) st = sendSecondAddressByte(Addr::second, loops);
  return st;
#elif WIRESTREAM_BACKEND_ID == 3
  (void)loops;
  return startRpAddress(Addr::value, Addr::tenBit);
#elif WIRESTREAM_BACKEND_ID == 5
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  st = raWriteByte(Addr::firstW, true, false, loops);
  if (st == Status::Ok && Addr::tenBit)
    st = raWriteByte(Addr::second, true, false, loops);
  return st;
#else
  (void)loops;
  return Status::InvalidArg;
#endif
}

// Fresh read address phase (standalone read).
template <typename Addr>
inline Status startReadAddr(uint32_t loops) {
#if WIRESTREAM_BACKEND_ID == 4
  (void)loops;
  return Status::InvalidArg;
#elif WIRESTREAM_BACKEND_ID == 5
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  if (Addr::tenBit) {
    st = raWriteByte(Addr::firstW, true, false, loops);
    if (st == Status::Ok)
      st = raWriteByte(Addr::second, true, false, loops);
    if (st == Status::Ok) st = startCondition(loops);
    if (st == Status::Ok)
      st = raWriteByte(Addr::firstR, true, false, loops);
    return st;
  }
  return raWriteByte(Addr::firstR, true, false, loops);
#elif WIRESTREAM_BACKEND_ID == 3
  (void)loops;
  return startRpAddress(Addr::value, Addr::tenBit);
#else
  if (!Addr::tenBit) {
#if WIRESTREAM_BACKEND_ID == 1
    Status st = startCondition(loops);
    if (st != Status::Ok) return st;
    return sendByte(Addr::firstR, loops);
#elif WIRESTREAM_BACKEND_ID == 2
    return startMegaAddress(Addr::firstR, loops);
#endif
  }
  Status st = startWriteAddr<Addr>(loops);
  if (st != Status::Ok) return st;
#if WIRESTREAM_BACKEND_ID == 1
  st = startCondition(loops);
  if (st != Status::Ok) return st;
  return sendByte(Addr::firstR, loops);
#elif WIRESTREAM_BACKEND_ID == 2
  return startMegaAddress(Addr::firstR, loops);
#endif
#endif
}

// Repeated-START read address phase (after a write phase, e.g. register set).
template <typename Addr>
inline Status repeatedReadAddr(uint32_t loops) {
#if WIRESTREAM_BACKEND_ID == 1
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  return sendByte(Addr::firstR, loops);
#elif WIRESTREAM_BACKEND_ID == 2
  return startMegaAddress(Addr::firstR, loops);
#elif WIRESTREAM_BACKEND_ID == 3
  (void)loops;
  return startRpAddress(Addr::value, Addr::tenBit);
#elif WIRESTREAM_BACKEND_ID == 5
  Status st = startCondition(loops);
  if (st != Status::Ok) return st;
  return raWriteByte(Addr::firstR, true, false, loops);
#else
  (void)loops;
  return Status::InvalidArg;
#endif
}

inline uint8_t readProgmemByte(const uint8_t *p) {
#if defined(WIRESTREAM_HOST_TEST)
  return *p;
#else
  return pgm_read_byte(p);
#endif
}

} // namespace detail

// ---------------------------------------------------------------------------
// Bus
// ---------------------------------------------------------------------------
template <uint32_t SclHz = 400000, uint32_t TimeoutUs = 5000,
          uint8_t BusNo = 0, typename BusTraits = DefaultBusTraits>
struct Bus {
#if WIRESTREAM_BACKEND_ID == 4
  static_assert(BusNo <= 1, "Wirestream: ESP32 has I2C ports 0 and 1");
#if defined(SOC_I2C_NUM)
  static_assert(BusNo < SOC_I2C_NUM,
                "Wirestream: selected I2C port is unavailable on this ESP32");
#endif
  // Only -1 means "use the variant default"; any other negative value
  // would silently fall back to the default, so reject it.
  static_assert(BusTraits::sdaPin >= -1 && BusTraits::sclPin >= -1,
                "Wirestream: ESP32 pin traits must be -1 (default) or a "
                "GPIO number");
#if defined(SOC_GPIO_PIN_COUNT)
  static_assert(BusTraits::sdaPin < SOC_GPIO_PIN_COUNT &&
                    BusTraits::sclPin < SOC_GPIO_PIN_COUNT,
                "Wirestream: ESP32 pin trait is not a GPIO on this SoC");
#endif
  static_assert(BusTraits::sdaPin == -1 || BusTraits::sclPin == -1 ||
                    BusTraits::sdaPin != BusTraits::sclPin,
                "Wirestream: ESP32 SDA and SCL pins must differ");
  // One-sided specification must not collide with the other side's
  // variant default pin.
  static_assert(BusTraits::sclPin == -1 ||
                    BusTraits::sdaPin != -1 ||
                    BusTraits::sclPin != detail::kEspDefaultSdaPin,
                "Wirestream: ESP32 SCL pin collides with the default "
                "SDA pin (specify both pins or neither)");
  static_assert(BusTraits::sdaPin == -1 ||
                    BusTraits::sclPin != -1 ||
                    BusTraits::sdaPin != detail::kEspDefaultSclPin,
                "Wirestream: ESP32 SDA pin collides with the default "
                "SCL pin (specify both pins or neither)");
#elif WIRESTREAM_BACKEND_ID == 3
  static_assert(BusNo <= 1, "Wirestream: RP2040 has I2C0 and I2C1 only");
  static_assert(BusTraits::sdaPin == -1 ||
                    (BusTraits::sdaPin >= 0 &&
                     BusTraits::sdaPin <= detail::kRpGpioMax),
                "Wirestream: invalid RP2040 SDA pin trait");
  static_assert(BusTraits::sclPin == -1 ||
                    (BusTraits::sclPin >= 0 &&
                     BusTraits::sclPin <= detail::kRpGpioMax),
                "Wirestream: invalid RP2040 SCL pin trait");
  // The RP2040/RP2350 pin mux only routes I2C0 SDA to GPIO 0/4/8/...,
  // I2C0 SCL to 1/5/9/..., I2C1 SDA to 2/6/10/... and I2C1 SCL to
  // 3/7/11/... (pin % 4). Any other pin cannot carry this bus, and
  // this also rejects a one-sided specification that collides with
  // the other side's default pin (a default SDA pin is never a valid
  // SCL pin for the same bus, and vice versa).
  static_assert(BusTraits::sdaPin == -1 ||
                    BusTraits::sdaPin % 4 == (BusNo == 0 ? 0 : 2),
                "Wirestream: RP2040 SDA pin is not an I2C SDA pin for "
                "this bus (I2C0: GPIO%4==0, I2C1: GPIO%4==2)");
  static_assert(BusTraits::sclPin == -1 ||
                    BusTraits::sclPin % 4 == (BusNo == 0 ? 1 : 3),
                "Wirestream: RP2040 SCL pin is not an I2C SCL pin for "
                "this bus (I2C0: GPIO%4==1, I2C1: GPIO%4==3)");
  static_assert(BusTraits::sdaPin == -1 || BusTraits::sclPin == -1 ||
                    BusTraits::sdaPin != BusTraits::sclPin,
                "Wirestream: RP2040 SDA and SCL pins must differ");
#elif WIRESTREAM_BACKEND_ID == 5
  static_assert(BusNo <= 2, "Wirestream: RA4M1 has IIC channels 0 through 2");
  static_assert(BusTraits::sdaPin >= -1 && BusTraits::sclPin >= -1,
                "Wirestream: Renesas pin traits must be -1 (default) or "
                "a pin number");
  // No compile-time pin range assert here: on renesas_uno, PINS_COUNT
  // expands to a PINCOUNT_fn() call, so it is not a constant expression
  // and cannot appear in a static_assert. The range is checked at
  // runtime in raEnsureBus()/raConfigurePins(), which reject
  // pins >= PINS_COUNT with Status::InvalidArg.
  static_assert(BusTraits::sdaPin == -1 || BusTraits::sclPin == -1 ||
                    BusTraits::sdaPin != BusTraits::sclPin,
                "Wirestream: Renesas SDA and SCL pins must differ");
  static_assert(BusTraits::sclPin == -1 ||
                    BusTraits::sdaPin != -1 ||
                    BusTraits::sclPin != detail::kRaDefaultSdaPin,
                "Wirestream: Renesas SCL pin collides with the default "
                "SDA pin (specify both pins or neither)");
  static_assert(BusTraits::sdaPin == -1 ||
                    BusTraits::sclPin != -1 ||
                    BusTraits::sdaPin != detail::kRaDefaultSclPin,
                "Wirestream: Renesas SDA pin collides with the default "
                "SCL pin (specify both pins or neither)");
#else
  static_assert(BusNo == 0, "Wirestream: AVR has a single TWI bus");
  // Classic AVR / megaAVR TWI pins are fixed by the hardware route; a
  // BusTraits pin selection would be silently ignored, so reject it.
  static_assert(BusTraits::sdaPin == -1 && BusTraits::sclPin == -1,
                "Wirestream: AVR/megaAVR SDA/SCL pins are fixed and cannot "
                "be specified via BusTraits (leave sdaPin/sclPin at -1)");
#endif
  static_assert(detail::speedConfig(SclHz).valid,
                "Wirestream: SCL speed not achievable on this F_CPU "
                "(backend baud-register limits)");
  static constexpr uint32_t sclHz = SclHz;
  static constexpr uint32_t timeoutUs = TimeoutUs;
  static constexpr uint32_t loops = detail::timeoutLoops(TimeoutUs);
  static constexpr SpeedConfig speed = detail::speedConfig(SclHz);
  static constexpr uint32_t twbr = speed.twbr;
  static constexpr uint8_t prescalerBits = speed.prescalerBits;
  static constexpr uint8_t busNo = BusNo;
  static constexpr int16_t sdaPin = BusTraits::sdaPin;
  static constexpr int16_t sclPin = BusTraits::sclPin;

  static void select() {
#if WIRESTREAM_BACKEND_ID == 3
    detail::selectRpBus(BusNo, BusTraits::sdaPin, BusTraits::sclPin);
#elif WIRESTREAM_BACKEND_ID == 5
    detail::selectRaBus(BusNo, BusTraits::sdaPin, BusTraits::sclPin);
#endif
  }

  // Initialize the bus. Recovers a stuck bus first if SDA/SCL are held low.
  // pullup=true enables the internal pull-ups (external ones are preferred).
  static Status begin(bool pullup = false) {
    if (detail::transferHeld(BusNo)) return Status::InvalidArg;
    select();
#if WIRESTREAM_BACKEND_ID == 4
    const int16_t sda =
        BusTraits::sdaPin < 0 ? detail::espDefaultSdaPin() : BusTraits::sdaPin;
    const int16_t scl =
        BusTraits::sclPin < 0 ? detail::espDefaultSclPin() : BusTraits::sclPin;
    Status st = detail::ensureEspBus(BusNo, sda, scl, pullup, true);
    if (st != Status::Ok) return st;
    if (!detail::espGpioHigh(sda) || !detail::espGpioHigh(scl)) {
      st = detail::espRecoverBus(BusNo, sda, scl);
    }
    return st;
#elif WIRESTREAM_BACKEND_ID == 5
    Status st = detail::raEnsureBus(BusNo, BusTraits::sdaPin,
                                    BusTraits::sclPin, speed.twbr, pullup);
    if (st != Status::Ok) return st;
    if (!detail::sdaHigh() || !detail::sclHigh()) {
      st = detail::twiReset();
      if (st != Status::Ok) return st;
      detail::raCloseBus(BusNo);
      st = detail::raRecoverPins(detail::activeRaSdaPin(),
                                 detail::activeRaSclPin());
      const Status initStatus =
          detail::raEnsureBus(BusNo, BusTraits::sdaPin, BusTraits::sclPin,
                              speed.twbr, pullup);
      if (initStatus != Status::Ok) return initStatus;
    }
    return st;
#else
#if WIRESTREAM_BACKEND_ID == 3
    detail::configureRpPins(pullup, true);
#endif
    Status st = Status::Ok;
    if (!detail::sdaHigh() || !detail::sclHigh()) {
      st = detail::recoverBus();
    }
    init(pullup);
    return st;
#endif
  }

private:
  static void init(bool pullup) {
#if WIRESTREAM_BACKEND_ID == 4
    (void)pullup;
#elif WIRESTREAM_BACKEND_ID == 5
    (void)detail::raEnsureBus(BusNo, BusTraits::sdaPin,
                              BusTraits::sclPin, speed.twbr, pullup);
#elif WIRESTREAM_BACKEND_ID == 3
    detail::configureRpPins(pullup, true);
    detail::transactionActive() = false;
    detail::applySpeed(twbr, prescalerBits, speed.actualHz);
#else
    if (pullup) {
      WIRESTREAM_SDA_PORT |= (uint8_t)(1 << detail::kSdaBit);
      WIRESTREAM_SCL_PORT |= (uint8_t)(1 << detail::kSclBit);
    } else {
      WIRESTREAM_SDA_PORT &= (uint8_t)~(1 << detail::kSdaBit);
      WIRESTREAM_SCL_PORT &= (uint8_t)~(1 << detail::kSclBit);
    }
#if WIRESTREAM_BACKEND_ID == 2
    WIRESTREAM_MEGA_MCTRLA = 0;
#endif
    detail::applySpeed(twbr, prescalerBits, speed.actualHz);
#if WIRESTREAM_BACKEND_ID == 1
    WIRESTREAM_TWCR = (1 << TWEN);
#elif WIRESTREAM_BACKEND_ID == 2
    WIRESTREAM_MEGA_MSTATUS = TWI_BUSSTATE_IDLE_gc;
    WIRESTREAM_MEGA_MCTRLA = TWI_ENABLE_bm;
#endif
#endif
  }

public:
  static void end() {
    select();
#if WIRESTREAM_BACKEND_ID == 1
    WIRESTREAM_TWCR = 0;
#elif WIRESTREAM_BACKEND_ID == 2
    WIRESTREAM_MEGA_MCTRLA = 0;
#elif WIRESTREAM_BACKEND_ID == 4
    detail::EspBusContext &context = detail::espBus(BusNo);
    detail::EspDeviceSlot *slot = context.devices;
    while (slot) {
      if (slot->handle) {
        i2c_master_bus_rm_device(slot->handle);
        slot->handle = 0;
      }
      slot = slot->next;
    }
    if (context.handle) {
      i2c_del_master_bus(context.handle);
      context.handle = 0;
    }
    context.devices = 0;
    context.sdaPin = -1;
    context.sclPin = -1;
    context.pullup = false;
#elif WIRESTREAM_BACKEND_ID == 5
    detail::raCloseBus(BusNo);
#else
    detail::activeI2c()->enable = 0;
    detail::transactionActive() = false;
#endif
    detail::clearTransfer(BusNo);
  }

  // Manual bus recovery, then re-initialize at this bus speed.
  static Status recover(bool pullup = false) {
    select();
#if WIRESTREAM_BACKEND_ID == 4
    const int16_t sda =
        BusTraits::sdaPin < 0 ? detail::espDefaultSdaPin() : BusTraits::sdaPin;
    const int16_t scl =
        BusTraits::sclPin < 0 ? detail::espDefaultSclPin() : BusTraits::sclPin;
    Status st = detail::ensureEspBus(BusNo, sda, scl, pullup, true);
    if (st != Status::Ok) return st;
    st = detail::espRecoverBus(BusNo, sda, scl);
    if (st == Status::Ok) detail::clearTransfer(BusNo);
    return st;
#elif WIRESTREAM_BACKEND_ID == 5
    Status st = detail::raEnsureBus(BusNo, BusTraits::sdaPin,
                                    BusTraits::sclPin, speed.twbr, pullup);
    if (st != Status::Ok) return st;
    st = detail::twiReset();
    if (st != Status::Ok) return st;
    detail::raCloseBus(BusNo);
    st = detail::raRecoverPins(detail::activeRaSdaPin(),
                               detail::activeRaSclPin());
    const Status initStatus =
        detail::raEnsureBus(BusNo, BusTraits::sdaPin, BusTraits::sclPin,
                            speed.twbr, pullup);
    if (initStatus != Status::Ok) return initStatus;
    if (st == Status::Ok) detail::clearTransfer(BusNo);
    return st;
#else
    Status st = detail::recoverBus();
    init(pullup);
    if (st == Status::Ok) detail::clearTransfer(BusNo);
    return st;
#endif
  }

  // General Call (address 0x00, write only).
  static Status generalCall(uint8_t cmd) {
    select();
#if WIRESTREAM_BACKEND_ID == 4
    i2c_master_dev_handle_t handle = 0;
    Status st = detail::checkTransferSpeed(BusNo, speed.actualHz);
    if (st != Status::Ok) return st;
    st = detail::ensureEspRawDevice<BusNo, BusTraits::sdaPin,
                                    BusTraits::sclPin, SclHz, TimeoutUs>(
        handle);
    if (st != Status::Ok) return st;
    const uint8_t addressByte = 0;
    i2c_operation_job_t operations[4] = {};
    detail::espSetOperation(operations[0], I2C_MASTER_CMD_START);
    detail::espSetWrite(operations[1], &addressByte, 1);
    detail::espSetWrite(operations[2], &cmd, 1);
    detail::espSetOperation(operations[3], I2C_MASTER_CMD_STOP);
    return detail::espExecute(BusNo, handle, operations, 4, TimeoutUs,
                              speed.actualHz, Stop::Yes);
#else
    Status st = detail::applySpeedChecked(BusNo, twbr, prescalerBits,
                                          speed.actualHz);
    if (st != Status::Ok) return st;
    st = detail::startAddress(0x00, loops);
    if (st == Status::Ok) st = detail::sendByte(cmd, loops, true);
    return detail::finish(st, loops, Stop::Yes, BusNo, speed.actualHz);
#endif
  }
};

// ---------------------------------------------------------------------------
// Device
// ---------------------------------------------------------------------------
template <typename Addr, typename Traits = DefaultTraits,
          typename BusType = Bus<> >
struct Device {
  static_assert(Traits::sclHz <= Traits::maxSclHz,
                "Wirestream: device SCL speed exceeds its maximum");
  static_assert(detail::speedConfig(Traits::sclHz).valid,
                "Wirestream: device SCL speed not achievable on this F_CPU");
  static_assert(Traits::regBytes == 1 || Traits::regBytes == 2,
                "Wirestream: regBytes must be 1 or 2");

  static constexpr uint32_t loops = BusType::loops;
  static constexpr SpeedConfig speed = detail::speedConfig(Traits::sclHz);
  static constexpr uint32_t twbr = speed.twbr;
  static constexpr uint8_t prescalerBits = speed.prescalerBits;

private:
  static Status applySpeed() {
    BusType::select();
#if WIRESTREAM_BACKEND_ID == 4
    return detail::checkTransferSpeed(BusType::busNo, speed.actualHz);
#else
    return detail::applySpeedChecked(BusType::busNo, twbr, prescalerBits,
                                     speed.actualHz);
#endif
  }

#if WIRESTREAM_BACKEND_ID == 4
  static i2c_master_dev_handle_t &espHandle() {
    static i2c_master_dev_handle_t handle = 0;
    return handle;
  }

  static Status prepareEsp() {
    return detail::ensureEspDevice<
        BusType::busNo, BusType::sdaPin, BusType::sclPin, Traits::sclHz,
        BusType::timeoutUs, Addr::value, Addr::tenBit>(espHandle());
  }

  static uint8_t makeReg(uint16_t reg, uint8_t *bytes) {
    if (Traits::regBytes == 2) {
      bytes[0] = (uint8_t)(reg >> 8);
      bytes[1] = (uint8_t)reg;
      return 2;
    }
    bytes[0] = (uint8_t)reg;
    return 1;
  }

  static Status espWrite(const uint8_t *prefix, uint8_t prefixLength,
                         const uint8_t *data, uint16_t length, Stop stop) {
    Status st = prepareEsp();
    if (st != Status::Ok) return st;
    i2c_operation_job_t operations[4] = {};
    size_t count = 0;
    detail::espSetOperation(operations[count++], I2C_MASTER_CMD_START);
    if (prefixLength)
      detail::espSetWrite(operations[count++], prefix, prefixLength);
    if (length)
      detail::espSetWrite(operations[count++], data, length);
    if (stop == Stop::Yes)
      detail::espSetOperation(operations[count++], I2C_MASTER_CMD_STOP);
    return detail::espExecute(BusType::busNo, espHandle(), operations, count,
                              BusType::timeoutUs, speed.actualHz, stop);
  }

  static Status espRead(const uint8_t *prefix, uint8_t prefixLength,
                        uint8_t *data, uint16_t length) {
    Status st = prepareEsp();
    if (st != Status::Ok) return st;
    i2c_operation_job_t operations[6] = {};
    size_t count = 0;
    detail::espSetOperation(operations[count++], I2C_MASTER_CMD_START);
    if (prefixLength)
      detail::espSetWrite(operations[count++], prefix, prefixLength);
    if (prefixLength)
      detail::espSetOperation(operations[count++], I2C_MASTER_CMD_START);
    if (length > 1)
      detail::espSetRead(operations[count++], data, length - 1, I2C_ACK_VAL);
    detail::espSetRead(operations[count++], data + length - 1, 1,
                       I2C_NACK_VAL);
    detail::espSetOperation(operations[count++], I2C_MASTER_CMD_STOP);
    return detail::espExecute(BusType::busNo, espHandle(), operations, count,
                              BusType::timeoutUs, speed.actualHz, Stop::Yes);
  }
#endif

  // A register address wider than regBytes cannot be represented;
  // reject it instead of silently truncating to the low bytes (wrong
  // register). The public reg parameters are uint64_t so that a wide
  // value (e.g. 0x10000, or a negative int converted to a huge
  // unsigned value) is seen by this check instead of being truncated
  // to uint16_t at the call boundary first.
  static bool regOutOfRange(uint64_t reg) {
    return Traits::regBytes == 1 ? reg > 0xFF : reg > 0xFFFF;
  }

  static Status sendReg(uint16_t reg) {
    if (Traits::regBytes == 2) {
      Status st = detail::sendByte((uint8_t)(reg >> 8), loops);
      if (st != Status::Ok) return st;
    }
    return detail::sendByte((uint8_t)(reg & 0xFF), loops);
  }

public:
  static Status writeReg(uint64_t reg, uint8_t val, Stop stop = Stop::Yes) {
    if (regOutOfRange(reg)) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    uint8_t prefix[2];
    const uint8_t prefixLength = makeReg((uint16_t)reg, prefix);
    return espWrite(prefix, prefixLength, &val, 1, stop);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    if (st == Status::Ok)
      st = detail::sendByte(val, loops, stop == Stop::Yes);
    return detail::finish(st, loops, stop, BusType::busNo, speed.actualHz);
#endif
  }

  static Status readReg(uint64_t reg, uint8_t &out) {
    if (regOutOfRange(reg)) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    uint8_t prefix[2];
    const uint8_t prefixLength = makeReg((uint16_t)reg, prefix);
    return espRead(prefix, prefixLength, &out, 1);
#elif WIRESTREAM_BACKEND_ID == 5
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    if (st == Status::Ok) st = detail::repeatedReadAddr<Addr>(loops);
    if (st == Status::Ok) st = detail::raReadBytes(&out, 1, loops);
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    if (st == Status::Ok) st = detail::repeatedReadAddr<Addr>(loops);
    if (st == Status::Ok) st = detail::recvByte(out, false, loops, true);
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#endif
  }

  static Status writeReg16(uint64_t reg, uint16_t val,
                           Stop stop = Stop::Yes) {
    uint8_t b[2];
    if (Traits::dataLittleEndian) {
      b[0] = (uint8_t)(val & 0xFF);
      b[1] = (uint8_t)(val >> 8);
    } else {
      b[0] = (uint8_t)(val >> 8);
      b[1] = (uint8_t)(val & 0xFF);
    }
    return write(reg, b, 2, stop);
  }

  static Status readReg16(uint64_t reg, uint16_t &out) {
    uint8_t b[2];
    Status st = read(reg, b, 2);
    if (st == Status::Ok) {
      out = Traits::dataLittleEndian
                ? (uint16_t)(b[0] | ((uint16_t)b[1] << 8))
                : (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
    }
    return st;
  }

  static Status write(uint64_t reg, const uint8_t *buf, uint16_t len,
                      Stop stop = Stop::Yes) {
    if (regOutOfRange(reg) || !buf || len == 0) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    uint8_t prefix[2];
    const uint8_t prefixLength = makeReg((uint16_t)reg, prefix);
    return espWrite(prefix, prefixLength, buf, len, stop);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
      st = detail::sendByte(buf[i], loops,
                            stop == Stop::Yes && i + 1 == len);
    }
    return detail::finish(st, loops, stop, BusType::busNo, speed.actualHz);
#endif
  }

  // Burst write from a generator: gen(i) returns the i-th byte.
  // ESP-IDF requires a contiguous write range, so that backend stages it on
  // the stack; register-mock backends stream each generated byte directly.
  template <typename Gen>
  static Status writeGen(uint64_t reg, uint16_t len, Gen gen,
                         Stop stop = Stop::Yes) {
    if (regOutOfRange(reg) || len == 0) return Status::InvalidArg;
    if (detail::checkTransferSpeed(BusType::busNo, speed.actualHz) !=
        Status::Ok)
      return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    if (len > 256) return Status::InvalidArg;
    uint8_t generated[256];
    for (uint16_t i = 0; i < len; ++i) generated[i] = (uint8_t)gen(i);
    return write(reg, generated, len, stop);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
      st = detail::sendByte((uint8_t)gen(i), loops,
                            stop == Stop::Yes && i + 1 == len);
    }
    return detail::finish(st, loops, stop, BusType::busNo, speed.actualHz);
#endif
  }

#if !defined(WIRESTREAM_NO_PROGMEM)
  static Status writeProgmem(uint64_t reg, const uint8_t *buf, uint16_t len,
                             Stop stop = Stop::Yes) {
    if (regOutOfRange(reg) || !buf || len == 0) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    return write(reg, buf, len, stop);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
      st = detail::sendByte(detail::readProgmemByte(buf + i), loops,
                            stop == Stop::Yes && i + 1 == len);
    }
    return detail::finish(st, loops, stop, BusType::busNo, speed.actualHz);
#endif
  }
#endif

  static Status read(uint64_t reg, uint8_t *buf, uint16_t len) {
    if (regOutOfRange(reg) || !buf || len == 0) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    uint8_t prefix[2];
    const uint8_t prefixLength = makeReg((uint16_t)reg, prefix);
    return espRead(prefix, prefixLength, buf, len);
#elif WIRESTREAM_BACKEND_ID == 5
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    if (st == Status::Ok) st = detail::repeatedReadAddr<Addr>(loops);
    if (st == Status::Ok) st = detail::raReadBytes(buf, len, loops);
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    if (st == Status::Ok) st = sendReg((uint16_t)reg);
    if (st == Status::Ok) st = detail::repeatedReadAddr<Addr>(loops);
    for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
      st = detail::recvByte(buf[i], i + 1 < len, loops, i + 1 == len);
    }
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#endif
  }

  static Status writeRaw(const uint8_t *buf, uint16_t len,
                         Stop stop = Stop::Yes) {
    if (!buf || len == 0) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    return espWrite(0, 0, buf, len, stop);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startWriteAddr<Addr>(loops);
    for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
      st = detail::sendByte(buf[i], loops,
                            stop == Stop::Yes && i + 1 == len);
    }
    return detail::finish(st, loops, stop, BusType::busNo, speed.actualHz);
#endif
  }

  static Status readRaw(uint8_t *buf, uint16_t len) {
    if (!buf || len == 0) return Status::InvalidArg;
#if WIRESTREAM_BACKEND_ID == 4
    return espRead(0, 0, buf, len);
#elif WIRESTREAM_BACKEND_ID == 5
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startReadAddr<Addr>(loops);
    if (st == Status::Ok) st = detail::raReadBytes(buf, len, loops);
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#else
    Status st = applySpeed();
    if (st != Status::Ok) return st;
    st = detail::startReadAddr<Addr>(loops);
    for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
      st = detail::recvByte(buf[i], i + 1 < len, loops, i + 1 == len);
    }
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#endif
  }

  // Address ACK check. Note: some devices react to a bare address phase.
  static Status probe() {
#if WIRESTREAM_BACKEND_ID == 4
    Status st = prepareEsp();
    if (st != Status::Ok) return st;
    i2c_operation_job_t operations[2] = {};
    detail::espSetOperation(operations[0], I2C_MASTER_CMD_START);
    detail::espSetOperation(operations[1], I2C_MASTER_CMD_STOP);
    return detail::espExecute(BusType::busNo, espHandle(), operations, 2,
                              BusType::timeoutUs, speed.actualHz,
                              Stop::Yes);
#else
    Status speedStatus = applySpeed();
    if (speedStatus != Status::Ok) return speedStatus;
#if WIRESTREAM_BACKEND_ID == 3
    // The RP controller has no address-only command; discard one read byte.
    return detail::probeRpAddress(Addr::value, Addr::tenBit, loops,
                                  BusType::busNo, speed.actualHz);
#else
    Status st = detail::startWriteAddr<Addr>(loops);
    return detail::finish(st, loops, Stop::Yes, BusType::busNo,
                          speed.actualHz);
#endif
#endif
  }

#if !defined(WIRESTREAM_NO_ACK_POLLING)
  // ACK polling (e.g. EEPROM write-cycle wait). Timing is approximate.
  static Status waitReady(uint32_t timeoutUs) {
    uint32_t elapsed = 0;
    for (;;) {
      Status st = probe();
      if (st == Status::Ok) return Status::Ok;
      if (st != Status::AddrNack) return st;
      if (elapsed >= timeoutUs) return Status::Timeout;
      detail::delayUsApprox(10);
      elapsed = detail::advanceElapsed(
          elapsed, 10 + 20000000UL / Traits::sclHz, timeoutUs);
    }
  }
#endif
};

// ---------------------------------------------------------------------------
// Runtime-address API (bus scan, address-configurable devices).
// 7-bit only; the typed Device API above is preferred.
// ---------------------------------------------------------------------------
namespace runtime {

template <typename BusType = Bus<> >
inline Status probe(uint64_t addr7) {
  if (addr7 > 0x7F) return Status::InvalidArg;
  Status st =
      detail::checkTransferSpeed(BusType::busNo, BusType::speed.actualHz);
  if (st != Status::Ok) return st;
  BusType::select();
#if WIRESTREAM_BACKEND_ID == 4
  i2c_master_dev_handle_t handle = 0;
  st = detail::ensureEspRawDevice<
      BusType::busNo, BusType::sdaPin, BusType::sclPin, BusType::sclHz,
      BusType::timeoutUs>(handle);
  if (st != Status::Ok) return st;
  const uint8_t addressByte = (uint8_t)(addr7 << 1);
  i2c_operation_job_t operations[3] = {};
  detail::espSetOperation(operations[0], I2C_MASTER_CMD_START);
  detail::espSetWrite(operations[1], &addressByte, 1);
  detail::espSetOperation(operations[2], I2C_MASTER_CMD_STOP);
  return detail::espExecute(BusType::busNo, handle, operations, 3,
                            BusType::timeoutUs, BusType::speed.actualHz,
                            Stop::Yes);
#else
  st = detail::applySpeedChecked(BusType::busNo, BusType::twbr,
                                 BusType::prescalerBits,
                                 BusType::speed.actualHz);
  if (st != Status::Ok) return st;
#if WIRESTREAM_BACKEND_ID == 3
  return detail::probeRpAddress(addr7, false, BusType::loops,
                                BusType::busNo, BusType::speed.actualHz);
#else
  st = detail::startAddress((uint8_t)(addr7 << 1), BusType::loops);
  return detail::finish(st, BusType::loops, Stop::Yes, BusType::busNo,
                        BusType::speed.actualHz);
#endif
#endif
}

template <typename BusType = Bus<> >
inline Status writeReg(uint64_t addr7, uint64_t reg, uint8_t val) {
  if (addr7 > 0x7F || reg > 0xFF) return Status::InvalidArg;
  const uint8_t regByte = (uint8_t)reg;
  Status st =
      detail::checkTransferSpeed(BusType::busNo, BusType::speed.actualHz);
  if (st != Status::Ok) return st;
  BusType::select();
#if WIRESTREAM_BACKEND_ID == 4
  i2c_master_dev_handle_t handle = 0;
  st = detail::ensureEspRawDevice<
      BusType::busNo, BusType::sdaPin, BusType::sclPin, BusType::sclHz,
      BusType::timeoutUs>(handle);
  if (st != Status::Ok) return st;
  const uint8_t addressByte = (uint8_t)(addr7 << 1);
  i2c_operation_job_t operations[5] = {};
  detail::espSetOperation(operations[0], I2C_MASTER_CMD_START);
  detail::espSetWrite(operations[1], &addressByte, 1);
  detail::espSetWrite(operations[2], &regByte, 1);
  detail::espSetWrite(operations[3], &val, 1);
  detail::espSetOperation(operations[4], I2C_MASTER_CMD_STOP);
  return detail::espExecute(BusType::busNo, handle, operations, 5,
                            BusType::timeoutUs, BusType::speed.actualHz,
                            Stop::Yes);
#else
  st = detail::applySpeedChecked(BusType::busNo, BusType::twbr,
                                BusType::prescalerBits,
                                BusType::speed.actualHz);
  if (st != Status::Ok) return st;
  st = detail::startAddress((uint8_t)(addr7 << 1), BusType::loops);
  if (st == Status::Ok) st = detail::sendByte(regByte, BusType::loops);
  if (st == Status::Ok) st = detail::sendByte(val, BusType::loops, true);
  return detail::finish(st, BusType::loops, Stop::Yes, BusType::busNo,
                        BusType::speed.actualHz);
#endif
}

template <typename BusType = Bus<> >
inline Status readReg(uint64_t addr7, uint64_t reg, uint8_t &out) {
  if (addr7 > 0x7F || reg > 0xFF) return Status::InvalidArg;
  const uint8_t regByte = (uint8_t)reg;
  Status st =
      detail::checkTransferSpeed(BusType::busNo, BusType::speed.actualHz);
  if (st != Status::Ok) return st;
  BusType::select();
#if WIRESTREAM_BACKEND_ID == 4
  i2c_master_dev_handle_t handle = 0;
  st = detail::ensureEspRawDevice<
      BusType::busNo, BusType::sdaPin, BusType::sclPin, BusType::sclHz,
      BusType::timeoutUs>(handle);
  if (st != Status::Ok) return st;
  const uint8_t addressWrite = (uint8_t)(addr7 << 1);
  const uint8_t addressRead = (uint8_t)((addr7 << 1) | 1);
  i2c_operation_job_t operations[7] = {};
  detail::espSetOperation(operations[0], I2C_MASTER_CMD_START);
  detail::espSetWrite(operations[1], &addressWrite, 1);
  detail::espSetWrite(operations[2], &regByte, 1);
  detail::espSetOperation(operations[3], I2C_MASTER_CMD_START);
  detail::espSetWrite(operations[4], &addressRead, 1);
  detail::espSetRead(operations[5], &out, 1, I2C_NACK_VAL);
  detail::espSetOperation(operations[6], I2C_MASTER_CMD_STOP);
  return detail::espExecute(BusType::busNo, handle, operations, 7,
                            BusType::timeoutUs, BusType::speed.actualHz,
                            Stop::Yes);
#else
  st = detail::applySpeedChecked(BusType::busNo, BusType::twbr,
                                BusType::prescalerBits,
                                BusType::speed.actualHz);
  if (st != Status::Ok) return st;
  st = detail::startAddress((uint8_t)(addr7 << 1), BusType::loops);
  if (st == Status::Ok) st = detail::sendByte(regByte, BusType::loops);
  if (st == Status::Ok)
    st = detail::startRepeatedAddress((uint8_t)((addr7 << 1) | 1),
                                      BusType::loops);
  if (st == Status::Ok)
    st = detail::recvByte(out, false, BusType::loops, true);
  return detail::finish(st, BusType::loops, Stop::Yes, BusType::busNo,
                        BusType::speed.actualHz);
#endif
}

template <typename BusType = Bus<> >
inline Status writeRaw(uint64_t addr7, const uint8_t *buf, uint16_t len,
                       Stop stop = Stop::Yes,
                       uint32_t sclHz = BusType::sclHz) {
  if (addr7 > 0x7F || (len != 0 && !buf) ||
      !detail::speedConfig(sclHz).valid)
    return Status::InvalidArg;
  const SpeedConfig speed = detail::speedConfig(sclHz);
  Status st = detail::checkTransferSpeed(BusType::busNo, speed.actualHz);
  if (st != Status::Ok) return st;
  BusType::select();
#if WIRESTREAM_BACKEND_ID == 4
  i2c_master_dev_handle_t handle = 0;
  st = detail::ensureEspRuntimeRawDevice<BusType>(sclHz, handle);
  if (st != Status::Ok) return st;
  const uint8_t addressByte = (uint8_t)(addr7 << 1);
  i2c_operation_job_t operations[4] = {};
  size_t count = 0;
  detail::espSetOperation(operations[count++], I2C_MASTER_CMD_START);
  detail::espSetWrite(operations[count++], &addressByte, 1);
  if (len != 0) detail::espSetWrite(operations[count++], buf, len);
  if (stop == Stop::Yes)
    detail::espSetOperation(operations[count++], I2C_MASTER_CMD_STOP);
  return detail::espExecute(BusType::busNo, handle, operations, count,
                            BusType::timeoutUs, speed.actualHz, stop);
#else
  st = detail::applySpeedChecked(BusType::busNo, speed.twbr,
                                 speed.prescalerBits, speed.actualHz);
  if (st != Status::Ok) return st;
  st = detail::startAddress((uint8_t)(addr7 << 1), BusType::loops);
  for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
    st = detail::sendByte(buf[i], BusType::loops,
                          stop == Stop::Yes && i + 1 == len);
  }
  return detail::finish(st, BusType::loops, stop, BusType::busNo,
                        speed.actualHz);
#endif
}

template <typename BusType = Bus<> >
inline Status readRaw(uint64_t addr7, uint8_t *buf, uint16_t len,
                      Stop stop = Stop::Yes,
                      uint32_t sclHz = BusType::sclHz) {
  if (addr7 > 0x7F || (len != 0 && !buf) ||
      !detail::speedConfig(sclHz).valid)
    return Status::InvalidArg;
  if (len == 0) return Status::Ok;
  const SpeedConfig speed = detail::speedConfig(sclHz);
  Status st = detail::checkTransferSpeed(BusType::busNo, speed.actualHz);
  if (st != Status::Ok) return st;
  BusType::select();
#if WIRESTREAM_BACKEND_ID == 4
  i2c_master_dev_handle_t handle = 0;
  st = detail::ensureEspRuntimeRawDevice<BusType>(sclHz, handle);
  if (st != Status::Ok) return st;
  const uint8_t addressByte = (uint8_t)((addr7 << 1) | 1);
  i2c_operation_job_t operations[5] = {};
  size_t count = 0;
  detail::espSetOperation(operations[count++], I2C_MASTER_CMD_START);
  detail::espSetWrite(operations[count++], &addressByte, 1);
  if (len > 1)
    detail::espSetRead(operations[count++], buf, len - 1, I2C_ACK_VAL);
  detail::espSetRead(operations[count++], buf + len - 1, 1, I2C_NACK_VAL);
  if (stop == Stop::Yes)
    detail::espSetOperation(operations[count++], I2C_MASTER_CMD_STOP);
  return detail::espExecute(BusType::busNo, handle, operations, count,
                            BusType::timeoutUs, speed.actualHz, stop);
#else
  st = detail::applySpeedChecked(BusType::busNo, speed.twbr,
                                 speed.prescalerBits, speed.actualHz);
  if (st != Status::Ok) return st;
  st = detail::startAddress((uint8_t)((addr7 << 1) | 1), BusType::loops);
#if WIRESTREAM_BACKEND_ID == 5
  if (st == Status::Ok)
    st = detail::raReadBytes(buf, len, BusType::loops, stop == Stop::Yes);
#else
  for (uint16_t i = 0; st == Status::Ok && i < len; ++i) {
    st = detail::recvByte(buf[i], i + 1 < len, BusType::loops,
                          stop == Stop::Yes && i + 1 == len);
  }
#endif
  return detail::finish(st, BusType::loops, stop, BusType::busNo,
                        speed.actualHz);
#endif
}

} // namespace runtime

} // namespace wirestream
