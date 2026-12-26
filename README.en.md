[日本語版 README](README.md)

# Wirestream

An ultra-lightweight, low-memory, high-speed I2C master-only library for
Arduino. It aims to replace `Wire.h` and generalizes the `MiniTWI.h` component
built into Servostream.

- Master-only and header-only. Normal `read` / `write` operations use the
  caller's buffer directly.
- Addresses are compile-time constants using types such as
  `Addr7<0x40>` / `Addr10<0x1A3>`.
- SCL speed and timeouts are also determined with `constexpr`; invalid
  configurations are detected at compile time.
- Operations return a status enum (including `AddrNack`, `DataNack`,
  `Timeout`, and `BusStuck`).
- SCL speed can be changed per device using the `sclHz` trait.

For public API signatures and backend-specific limitations, see the
[API reference](docs/API.md).
For common questions and troubleshooting (Japanese), see the
[FAQ](docs/FAQ.md).

## Status

This is v1.9.1.

| Backend | Supported boards | Driver / core | SCL limit / FMP | Host test / CI compile target |
| --- | --- | --- | --- | --- |
| Classic AVR TWI | ATmega328P / 168P / 328PB / 2560 / 32U4 | Direct TWI register access | 400 kHz; TWBR constraints prevent 1 MHz | Host mock / Uno, Nano, Mega, Leonardo |
| megaAVR TWI0 | ATmega4809 / Arduino Nano Every | Direct TWI0 register access | 1 MHz; enables FMPEN | Host mock / Nano Every |
| RP2040/RP2350 I2C | Raspberry Pi Pico / Pico 2 | Direct I2C register access; arduino-pico | 1 MHz using FS timing counters | Host mock / Pico, Pico 2 |
| ESP32 I2C | ESP32 / ESP32-S3 / ESP32-C3 | ESP-IDF I2C master driver; Arduino-ESP32 | 1 MHz passed to the IDF driver | Host mock / ESP32, M5Stack Core, XIAO ESP32-S3 |
| Renesas RA IIC | RA4M1 / Arduino UNO R4 Minima / WiFi | FSP IIC master driver and direct register polling; `arduino:renesas_uno` | 400 kHz; RA4M1 core disables FMP | Host mock / UNO R4 Minima, WiFi |

Fast-mode Plus at 1 MHz is selectable on megaAVR, RP2040/RP2350, and ESP32.
Clock-divider quantization can make the generated SCL lower than the requested
rate. Classic AVR is constrained by TWBR, while the current RA4M1 core defines
`BSP_FEATURE_IIC_FAST_MODE_PLUS=0`; neither supports 1 MHz. Hs-mode (3.4 MHz)
is out of scope and unsupported by all backends. `Device`'s default
`maxSclHz` remains 400 kHz. To request 1 MHz on a capable backend, verify the
device's rating and set both `sclHz` and `maxSclHz` to 1 MHz.

Host-mock tests cover all five backends. The compile workflow builds every
example for each board listed in the final column.
**Operation on physical boards has not been verified for any of the five
backends.** Bus waveforms, SCL accuracy, and reuse after error recovery still
need hardware validation. In addition to the regular host tests, CI runs the
host suite with AddressSanitizer and UndefinedBehaviorSanitizer enabled.

The RP2040/RP2350 direct-register I2C backend supports the Raspberry Pi Pico /
Pico 2 (arduino-pico). ESP32 core 3.3.13 and 4.0.0 are both expected to work (the difference in
const-ness of `write.data` between them is absorbed). The ESP32 /
ESP32-S3 / ESP32-C3 backend uses the ESP-IDF
I2C master driver and does not depend on `Wire`. It supports 7-bit and 10-bit
addresses, SCL speeds up to 1 MHz, timeouts, pin selection through `Bus`
traits, and recovery using the driver's bus reset. By default, ESP32 pins come
from the variant's `SDA` / `SCL`; they can be changed with the fourth `Bus`
template parameter. The RP default pins come from the variant's `SDA` / `SCL`,
or from `PIN_WIRE0_SDA` / `PIN_WIRE0_SCL` when those are unavailable; they can
also be changed with the fourth `Bus` template parameter. RP's I2C peripheral
supports 10-bit addresses. Due to the peripheral's capabilities, RP's
`probe()` reads and discards one byte to check for an ACK.

The Renesas RA4M1 backend supports Arduino UNO R4 Minima / WiFi
(`arduino:renesas_uno`). It does not depend on the `Wire` library: it
initializes the IIC peripheral with the FSP IIC master driver, then polls the
IIC registers directly. It supports 7-bit and 10-bit addresses and 100 / 400 kHz.
The current Arduino RA4M1 core sets
`BSP_FEATURE_IIC_FAST_MODE_PLUS=0`, so 1 MHz Fast-mode Plus is unavailable.
It also supports timeouts and bus recovery using up to 9 clock pulses. The
default pins are the variant's
`WIRE_SDA_PIN` / `WIRE_SCL_PIN`; override them with `sdaPin` / `sclPin` in the
fourth `Bus` template parameter. Since the core's FSP configuration disables
10-bit mode, the standard 10-bit address sequence is sent through direct
register access.

The ESP-IDF driver API does not distinguish address-phase NACKs from
data-phase NACKs, so the ESP32 backend reports NACK as `Status::AddrNack`.
Because that driver's API requires a contiguous data range, `writeGen()` stages
up to 256 bytes temporarily on the stack; larger lengths return
`Status::InvalidArg`. Normal `write()` / `read()` operations pass the caller's
buffer directly to the driver without a library-side copy.

## Usage

```cpp
#include <Wirestream.h>

struct Pca9685Traits : wirestream::DefaultTraits {
  static constexpr uint32_t maxSclHz = 1000000;
};
typedef wirestream::Device<wirestream::Addr7<0x40>, Pca9685Traits> Pca9685;

void setup() {
  wirestream::Bus<400000>::begin();
  Pca9685::writeReg(0x00, 0x20); // MODE1 = auto-increment
}
```

### Opt-in Wire-style API

To use a fixed-size buffer and a TwoWire-style API, include the compatibility
header instead of `Wire.h`. The Wirestream core remains unbuffered.

```cpp
#include <WirestreamWireCompat.h>

wirestream::WireCompat<> WireCompat; // 32-byte TX and RX buffers

void setup() {
  WireCompat.begin();
  WireCompat.setClock(100000);
  WireCompat.beginTransmission(0x40);
  WireCompat.write((uint8_t)0x00);
  if (WireCompat.endTransmission(false) == 0 &&
      WireCompat.requestFrom(0x40, 1) == 1) {
    uint8_t value = (uint8_t)WireCompat.read();
    (void)value;
  }
}
```

Set the buffer size with `WireCompat<BusType, BufferSize>` or define
`WIRESTREAM_WIRE_COMPAT_BUFFER_SIZE` before including the header. The shim
uses fixed TX and RX buffers, totaling `2 * BufferSize` bytes of RAM.
The instance also needs a small amount of state storage. `BufferSize` must be
between 1 and 32767.
`endTransmission()` returns `0` on success, `2` for address NACK, `3` for
data NACK, `4` for other errors, and `5` for timeout. `setClock()` accepts
only speeds supported by the selected backend and cannot change the clock while
a STOP-less transfer holds the bus. `requestFrom()` limits the requested length
to the RX buffer size. Use `lastStatus()` for detailed error
information. `flush()` is a no-op. Slave mode and `onReceive()` /
`onRequest()` are not supported. The shim does not define a global `Wire`
object, is not fully compatible with `Wire.h`, and is not guaranteed to
interoperate with `Wire.h` on the same peripheral.

### Opt-in stream syntax

Single-register, one-byte reads and writes can use an optional stream-style
header. The core remains unbuffered, and each completed expression returns a
`Status`.

```cpp
#include <WirestreamStream.h>

using Pca9685 = wirestream::Device<wirestream::Addr7<0x40>>;

wirestream::Status status =
    wirestream::Stream<Pca9685>() << wirestream::reg(0x00) << (uint8_t)0x20;
uint8_t mode1 = 0;
status = wirestream::Stream<Pca9685>() >> wirestream::reg(0x00) >> mode1;
```

The register address and value are sent in one transaction. The syntax uses no
buffer; its intermediate object holds only the register address. It does not
support multi-byte burst expressions or 16-bit values. Use `Device::write()`,
`writeGen()`, or `read()` for bursts and `writeReg16()` / `readReg16()` for
16-bit values. See the [API reference](docs/API.md#opt-in-stream-syntax) for
details.

Examples:

- [Basic PCA9685](examples/Basic_PCA9685/Basic_PCA9685.ino)
- [PCA9685 Burst16](examples/PCA9685_Burst16/PCA9685_Burst16.ino) — updates
  all 16 channels in one burst
- [24C32 EEPROM](examples/EEPROM_24C32/EEPROM_24C32.ino) — 16-bit addresses and
  ACK polling
- [Mixed-speed devices](examples/MixedSpeed/MixedSpeed.ino) — selects per-device
  SCL rates using traits
- [Runtime bus scanner](examples/BusScan/BusScan.ino) — probes 7-bit addresses
  with the runtime API
- [Wire-style compatibility](examples/WireCompat/WireCompat.ino)
- [Stream syntax](examples/StreamSyntax/StreamSyntax.ino)

Run host tests with `bash tests/run_host_tests.sh`. To enable
AddressSanitizer and UndefinedBehaviorSanitizer, run
`WIRESTREAM_SANITIZE=1 bash tests/run_host_tests.sh`.
