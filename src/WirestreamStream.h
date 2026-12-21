// Opt-in operator syntax for single-register Device transfers.
#pragma once

#include "Wirestream.h"

namespace wirestream {

class RegisterAddress {
 public:
  explicit RegisterAddress(uint16_t value) : value_(value) {}
  uint16_t value() const { return value_; }

 private:
  uint16_t value_;
};

inline RegisterAddress reg(uint16_t value) { return RegisterAddress(value); }

template <typename DeviceType>
class Stream {};

template <typename DeviceType>
class PendingWrite {
 public:
  explicit PendingWrite(uint16_t reg) : reg_(reg) {}

  Status write(uint8_t value) const {
    return DeviceType::writeReg(reg_, value);
  }

 private:
  uint16_t reg_;
};

template <typename DeviceType>
class PendingRead {
 public:
  explicit PendingRead(uint16_t reg) : reg_(reg) {}

  Status read(uint8_t &value) const {
    return DeviceType::readReg(reg_, value);
  }

 private:
  uint16_t reg_;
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
