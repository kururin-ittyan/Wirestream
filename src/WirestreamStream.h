// Opt-in operator syntax for single-register Device transfers.
#pragma once

#include "Wirestream.h"

namespace wirestream {

class RegisterAddress {
 public:
  explicit RegisterAddress(uint64_t value) : value_(value) {}
  uint64_t value() const { return value_; }

 private:
  uint64_t value_;
};

// uint64_t so a wide register value is rejected by Device
// instead of being truncated first.
inline RegisterAddress reg(uint64_t value) { return RegisterAddress(value); }

template <typename DeviceType>
class Stream {};

template <typename DeviceType>
class PendingWrite {
 public:
  explicit PendingWrite(uint64_t reg) : reg_(reg) {}

  Status write(uint8_t value) const {
    return DeviceType::writeReg(reg_, value);
  }

 private:
  uint64_t reg_;
};

template <typename DeviceType>
class PendingRead {
 public:
  explicit PendingRead(uint64_t reg) : reg_(reg) {}

  Status read(uint8_t &value) const {
    return DeviceType::readReg(reg_, value);
  }

 private:
  uint64_t reg_;
};

template <typename DeviceType>
inline PendingWrite<DeviceType> operator<<(Stream<DeviceType>,
                                           RegisterAddress address) {
  return PendingWrite<DeviceType>(address.value());
}

template <typename DeviceType>
inline Status operator<<(PendingWrite<DeviceType> pending, uint8_t value) {
  return pending.write(value);
}

template <typename DeviceType>
inline PendingRead<DeviceType> operator>>(Stream<DeviceType>,
                                          RegisterAddress address) {
  return PendingRead<DeviceType>(address.value());
}

template <typename DeviceType>
inline Status operator>>(PendingRead<DeviceType> pending, uint8_t &value) {
  return pending.read(value);
}

}  // namespace wirestream
