# Wire / Wirestream compiled-size benchmark

This benchmark compares the compiled Flash and global RAM usage of a minimal
PCA9685 transaction implemented with Arduino `Wire` and Wirestream. It measures
build output only: it does **not** measure or claim real I2C bus speed, runtime
latency, or electrical behavior. The sketches have not been verified on
physical hardware.

## Reproduce

Install Arduino CLI and all six board cores listed below, then run this script
from any working directory:

```sh
bash tools/benchmark/run_benchmark.sh
```

The script compiles both sketches for every board and prints a Markdown table.
It reads Flash and global RAM values from Arduino CLI's standard compile
summary; a failed compile or unrecognized summary stops the run. The two
sketches are in `extras/benchmark/WirePCA9685/` and
`extras/benchmark/WirestreamPCA9685/`.

## Equivalent sketch operation

Both sketches:

1. Initialize I2C and request a 100 kHz SCL clock.
2. Write `0x20` to the PCA9685 MODE1 register (`0x00`) at address `0x40`.
3. Set the register pointer to `0x00` and read one byte back using a repeated
   START.
4. Store the readback in a volatile byte so the read remains observable.

There is no serial output or unrelated application logic. The Wirestream
sketch uses `Bus<100000, 5000>` (100 kHz, 5000 us timeout) and a compile-time
`Addr7<0x40>` device. Wire uses the board core's `Wire` implementation and its
default timeout configuration. These settings are relevant context; this
comparison is of resulting compiled sizes, not a claim that the libraries have
identical error-handling or timeout semantics.

## Measured results

Measured on 2026-12-21 (Wirestream 1.8.0) with Arduino CLI 1.6.1. The installed board-core
versions were:

| Core | Version |
| --- | ---: |
| `arduino:avr` | 1.8.8 |
| `arduino:megaavr` | 1.8.8 |
| `rp2040:rp2040` | 6.5.0 |
| `esp32:esp32` | 4.0.0 |
| `arduino:renesas_uno` | 1.6.0 |

| Board | Core | Wire Flash (B) | Wire RAM (B) | Wirestream Flash (B) | Wirestream RAM (B) | Flash Δ (B) | RAM Δ (B) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `arduino:avr:uno` | `arduino:avr@1.8.8` | 3010 | 226 | 1276 | 25 | -1734 | -201 |
| `arduino:avr:nano` | `arduino:avr@1.8.8` | 3010 | 226 | 1276 | 25 | -1734 | -201 |
| `arduino:megaavr:nona4809` | `arduino:megaavr@1.8.8` | 3340 | 330 | 1694 | 38 | -1646 | -292 |
| `rp2040:rp2040:rpipico` | `rp2040:rp2040@6.5.0` | 58228 | 9112 | 55320 | 8868 | -2908 | -244 |
| `esp32:esp32:esp32` | `esp32:esp32@4.0.0` | 293589 | 24352 | 278365 | 23088 | -15224 | -1264 |
| `arduino:renesas_uno:minima` | `arduino:renesas_uno@1.6.0` | 44824 | 5096 | 41796 | 4352 | -3028 | -744 |

Flash and RAM values are bytes reported by each board core's Arduino CLI
compiler summary; RAM is global/static allocation and excludes stack and
runtime heap use. A negative delta means the Wirestream sketch used fewer
reported bytes than the Wire sketch for that board and core version. The
absolute values across different architectures are not directly comparable.
