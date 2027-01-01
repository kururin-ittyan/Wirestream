// ESP-IDF I2C master driver mock for host tests.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define F_CPU 240000000UL
#define ARDUINO_ARCH_ESP32 1
#define WIRESTREAM_HOST_TEST 1
#define WIRESTREAM_HOST_TEST_ESP32 1
#define SOC_I2C_NUM 2
#define SOC_GPIO_PIN_COUNT 40
#define SDA 21
#define SCL 22

typedef int esp_err_t;
typedef int gpio_num_t;
typedef int i2c_port_num_t;

enum {
  ESP_OK = 0,
  ESP_FAIL = -1,
  ESP_ERR_INVALID_ARG = 0x102,
  ESP_ERR_INVALID_STATE = 0x103,
  ESP_ERR_NOT_FOUND = 0x105,
  ESP_ERR_NO_MEM = 0x106,
  ESP_ERR_TIMEOUT = 0x107,
  ESP_ERR_INVALID_RESPONSE = 0x108
};

enum {
  I2C_ADDR_BIT_LEN_7 = 0,
  I2C_ADDR_BIT_LEN_10 = 1,
  I2C_CLK_SRC_DEFAULT = 0,
  I2C_DEVICE_ADDRESS_NOT_USED = 0xFFFF
};

typedef enum {
  I2C_MASTER_CMD_START,
  I2C_MASTER_CMD_WRITE,
  I2C_MASTER_CMD_READ,
  I2C_MASTER_CMD_STOP
} i2c_master_command_t;

typedef enum { I2C_ACK_VAL = 0, I2C_NACK_VAL = 1 } i2c_ack_value_t;

typedef struct {
  int i2c_port;
  gpio_num_t sda_io_num;
  gpio_num_t scl_io_num;
  int clk_source;
  uint8_t glitch_ignore_cnt;
  int intr_priority;
  size_t trans_queue_depth;
  struct {
    uint32_t enable_internal_pullup : 1;
    uint32_t allow_pd : 1;
  } flags;
} i2c_master_bus_config_t;

typedef struct {
  int dev_addr_length;
  uint16_t device_address;
  uint32_t scl_speed_hz;
  uint32_t scl_wait_us;
  struct {
    uint32_t disable_ack_check : 1;
  } flags;
} i2c_device_config_t;

typedef struct {
  i2c_master_command_t command;
  union {
    struct {
      bool ack_check;
      const uint8_t *data;
      size_t total_bytes;
    } write;
    struct {
      i2c_ack_value_t ack_value;
      uint8_t *data;
      size_t total_bytes;
    } read;
  };
} i2c_operation_job_t;

namespace mockesp32 {

struct Bus {
  i2c_master_bus_config_t config;
  bool active;
};
struct Device {
  Bus *bus;
  i2c_device_config_t config;
  bool active;
};

enum EventType { Start, Write, Read, Stop };
struct Event {
  EventType type;
  uint16_t value;
  uint16_t count;
};

struct State {
  Bus buses[8];
  Device devices[32];
  Event events[64];
  uint8_t eventCount;
  uint8_t deviceCount;
  uint8_t busCreates;
  uint8_t deviceCreates;
  uint8_t removals;
  uint8_t deletions;
  uint8_t resetCount;
  esp_err_t nextError;
  esp_err_t resetError;
  int lastTimeoutMs;
  bool resetReleasesBus;
  bool gpioHigh[64];

  State() { reset(); }
  void reset() {
    memset(this, 0, sizeof(*this));
    resetReleasesBus = true;
    for (uint8_t i = 0; i < 64; ++i) gpioHigh[i] = true;
  }
  void event(EventType type, uint16_t value = 0, uint16_t count = 0) {
    if (eventCount < 64) events[eventCount++] = Event{type, value, count};
  }
};

inline State &state() {
  static State value;
  return value;
}

inline void reset() { state().reset(); }

} // namespace mockesp32

typedef mockesp32::Bus *i2c_master_bus_handle_t;
typedef mockesp32::Device *i2c_master_dev_handle_t;

inline esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *config,
                                    i2c_master_bus_handle_t *handle) {
  mockesp32::State &s = mockesp32::state();
  if (s.busCreates >= 8) return ESP_ERR_NO_MEM;
  mockesp32::Bus &bus = s.buses[s.busCreates++];
  bus.config = *config;
  bus.active = true;
  *handle = &bus;
  return ESP_OK;
}

inline esp_err_t i2c_master_bus_add_device(
    i2c_master_bus_handle_t bus, const i2c_device_config_t *config,
    i2c_master_dev_handle_t *handle) {
  mockesp32::State &s = mockesp32::state();
  if (s.deviceCount >= 32) return ESP_ERR_NO_MEM;
  mockesp32::Device &device = s.devices[s.deviceCount++];
  device.bus = bus;
  device.config = *config;
  device.active = true;
  ++s.deviceCreates;
  *handle = &device;
  return ESP_OK;
}

inline esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t handle) {
  handle->active = false;
  ++mockesp32::state().removals;
  return ESP_OK;
}

inline esp_err_t i2c_del_master_bus(i2c_master_bus_handle_t handle) {
  handle->active = false;
  ++mockesp32::state().deletions;
  return ESP_OK;
}

inline esp_err_t i2c_master_bus_reset(i2c_master_bus_handle_t bus) {
  mockesp32::State &s = mockesp32::state();
  ++s.resetCount;
  if (s.resetError != ESP_OK) return s.resetError;
  if (s.nextError != ESP_OK) return s.nextError;
  if (s.resetReleasesBus) {
    s.gpioHigh[bus->config.sda_io_num] = true;
    s.gpioHigh[bus->config.scl_io_num] = true;
  }
  return ESP_OK;
}

inline esp_err_t i2c_master_probe(i2c_master_bus_handle_t, uint16_t,
                                  int) {
  mockesp32::State &s = mockesp32::state();
  const esp_err_t err = s.nextError;
  s.nextError = ESP_OK;
  return err;
}

inline esp_err_t i2c_master_execute_defined_operations(
    i2c_master_dev_handle_t device, i2c_operation_job_t *operations,
    size_t count, int timeoutMs) {
  mockesp32::State &s = mockesp32::state();
  s.lastTimeoutMs = timeoutMs;
  const esp_err_t err = s.nextError;
  s.nextError = ESP_OK;
  if (err != ESP_OK) return err;
  for (size_t i = 0; i < count; ++i) {
    const i2c_operation_job_t &op = operations[i];
    if (op.command == I2C_MASTER_CMD_START) {
      s.event(mockesp32::Start, device->config.device_address,
              (uint16_t)device->config.dev_addr_length);
    } else if (op.command == I2C_MASTER_CMD_WRITE) {
      for (size_t j = 0; j < op.write.total_bytes; ++j)
        s.event(mockesp32::Write, op.write.data[j]);
    } else if (op.command == I2C_MASTER_CMD_READ) {
      for (size_t j = 0; j < op.read.total_bytes; ++j)
        op.read.data[j] = 0x5A;
      s.event(mockesp32::Read, (uint16_t)op.read.ack_value,
              (uint16_t)op.read.total_bytes);
    } else if (op.command == I2C_MASTER_CMD_STOP) {
      s.event(mockesp32::Stop);
    }
  }
  return ESP_OK;
}

#define WIRESTREAM_ESP32_GPIO_GET(pin) mockesp32::state().gpioHigh[(pin)]
