// Opt-in, buffered TwoWire-style compatibility layer for Wirestream.
#pragma once

#include "Wirestream.h"
#include <stddef.h>

#ifndef WIRESTREAM_WIRE_COMPAT_BUFFER_SIZE
#define WIRESTREAM_WIRE_COMPAT_BUFFER_SIZE 32
#endif

namespace wirestream {

template <typename BusType = Bus<>,
          size_t BufferSize = WIRESTREAM_WIRE_COMPAT_BUFFER_SIZE>
class WireCompat {
  static_assert(BufferSize > 0, "WireCompat: buffer size must be nonzero");
  static_assert(BufferSize <= 0x7FFF,
                "WireCompat: buffer size must not exceed 32767");

 public:
  WireCompat()
      : txLength_(0),
        rxLength_(0),
        rxIndex_(0),
        address_(0),
        clockHz_(BusType::sclHz),
        status_(Status::Ok),
        transmitting_(false),
        invalidAddress_(false),
        txOverflow_(false),
        busHeld_(false) {}

  Status begin(bool pullup = false) {
    if (transmitting_ || detail::transferHeld(BusType::busNo)) {
      status_ = Status::InvalidArg;
      return status_;
    }
    txLength_ = 0;
    rxLength_ = 0;
    rxIndex_ = 0;
    transmitting_ = false;
    invalidAddress_ = false;
    txOverflow_ = false;
    busHeld_ = false;
    clockHz_ = BusType::sclHz;
    status_ = BusType::begin(pullup);
    return status_;
  }

  Status setClock(uint32_t sclHz) {
    const SpeedConfig speed = detail::speedConfig(sclHz);
    if (transmitting_ || busHeld_ || !speed.valid ||
        detail::checkTransferSpeed(BusType::busNo, speed.actualHz) !=
            Status::Ok) {
      status_ = Status::InvalidArg;
      return status_;
    }
    clockHz_ = sclHz;
    status_ = Status::Ok;
    return status_;
  }

  // The address parameters are uint64_t so a wide value (e.g.
  // 0x10040) is rejected as out of range instead of being truncated
  // to uint16_t (0x40) at the call boundary and reaching the wrong
  // device.
  void beginTransmission(uint64_t address) {
    txLength_ = 0;
    address_ = address > 0x7F ? 0 : (uint16_t)address;
    transmitting_ = true;
    invalidAddress_ = address > 0x7F;
    txOverflow_ = false;
    status_ = invalidAddress_ ? Status::InvalidArg : Status::Ok;
  }

  size_t write(uint8_t value) {
    if (!transmitting_ || txOverflow_) {
      status_ = Status::InvalidArg;
      return 0;
    }
    if (txLength_ == BufferSize) {
      txOverflow_ = true;
      status_ = Status::InvalidArg;
      return 0;
    }
    txBuffer_[txLength_++] = value;
    status_ = Status::Ok;
    return 1;
  }

  size_t write(const uint8_t *data, size_t length) {
    if (!transmitting_ || (length != 0 && !data)) {
      status_ = Status::InvalidArg;
      txOverflow_ = true;
      return 0;
    }
    if (txOverflow_) {
      status_ = Status::InvalidArg;
      return 0;
    }
    size_t accepted = length;
    const size_t remaining = BufferSize - txLength_;
    if (accepted > remaining) accepted = remaining;
    for (size_t i = 0; i < accepted; ++i)
      txBuffer_[txLength_ + i] = data[i];
    txLength_ = (uint16_t)(txLength_ + accepted);
    if (accepted != length) {
      txOverflow_ = true;
      status_ = Status::InvalidArg;
    } else {
      status_ = Status::Ok;
    }
    return accepted;
  }

  uint8_t endTransmission(uint8_t stop = 1) {
    if (!transmitting_) {
      status_ = Status::InvalidArg;
      return 4;
    }
    transmitting_ = false;
    if (invalidAddress_ || txOverflow_) {
      status_ = Status::InvalidArg;
      txLength_ = 0;
      return 4;
    }
    status_ = runtime::writeRaw<BusType>(
        address_, txBuffer_, txLength_, stop ? Stop::Yes : Stop::No, clockHz_);
    txLength_ = 0;
    busHeld_ = status_ == Status::Ok && stop == 0;
    return wireStatus(status_);
  }

  uint16_t requestFrom(uint64_t address, uint64_t quantity,
                       uint8_t stop = 1) {
    rxLength_ = 0;
    rxIndex_ = 0;
    if (transmitting_ || address > 0x7F) {
      status_ = Status::InvalidArg;
      return 0;
    }
    if (quantity > BufferSize) quantity = BufferSize;
    if (quantity == 0) {
      status_ = Status::Ok;
      return 0;
    }
    status_ = runtime::readRaw<BusType>(
        address, rxBuffer_, (uint16_t)quantity,
        stop ? Stop::Yes : Stop::No, clockHz_);
    if (status_ != Status::Ok) {
      busHeld_ = false;
      return 0;
    }
    rxLength_ = (uint16_t)quantity;
    busHeld_ = stop == 0;
    return rxLength_;
  }

  int available() const { return (int)(rxLength_ - rxIndex_); }

  int read() {
    if (rxIndex_ >= rxLength_) return -1;
    return rxBuffer_[rxIndex_++];
  }

  int peek() const {
    return rxIndex_ >= rxLength_ ? -1 : rxBuffer_[rxIndex_];
  }

  void flush() {}

  Status lastStatus() const { return status_; }

 private:
  static uint8_t wireStatus(Status status) {
    switch (status) {
      case Status::Ok:
        return 0;
      case Status::AddrNack:
        return 2;
      case Status::DataNack:
        return 3;
      case Status::Timeout:
        return 5;
      default:
        return 4;
    }
  }

  uint8_t txBuffer_[BufferSize];
  uint8_t rxBuffer_[BufferSize];
  uint16_t txLength_;
  uint16_t rxLength_;
  uint16_t rxIndex_;
  uint16_t address_;
  uint32_t clockHz_;
  Status status_;
  bool transmitting_;
  bool invalidAddress_;
  bool txOverflow_;
  bool busHeld_;
};

}  // namespace wirestream
