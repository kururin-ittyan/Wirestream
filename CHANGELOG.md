# Changelog

## 1.9.3 (2026-12-28)

- Fix ESP32 internal pull-up being silently ignored on an existing bus
  (Issue #7): `begin()` / `recover()` with a `pullup` setting different
  from the already-created bus now recreates the bus with the requested
  setting (device handles are re-created lazily on the next transfer)
  instead of reporting success while keeping the old setting. A
  transfer that auto-creates the bus no longer risks undoing a
  `begin(true)` setting either.
- Validate `BusTraits` pins at compile time (Issue #8): negative values
  other than `-1`, a one-sided pin specification colliding with the
  other side's default pin, and RP2040/RP2350 pins that are not I2C
  pins for the selected bus (I2C0 SDA GPIO%4==0 / SCL GPIO%4==1, I2C1
  SDA GPIO%4==2 / SCL GPIO%4==3) are now `static_assert` errors.
  **Compatibility impact:** code that specified such pins (which could
  not work as written) will now fail to compile; specify a valid pin
  pair, or both pins when overriding a default.
  On Renesas RA the pin range itself is checked at runtime instead:
  `PINS_COUNT` there expands to a `PINCOUNT_fn()` call and cannot
  appear in a `static_assert`.
- Report a NACK on the second 10-bit address byte as `AddrNack` on
  Classic AVR / megaAVR (Issue #9), matching the other backends; it
  was `DataNack` because the byte travels the data path there.
- Stop truncating wide address/register values (Issue #10): `Device`
  register parameters, the stream-syntax `reg()`, the runtime
  `writeReg` / `readReg` register, and `WireCompat`
  `beginTransmission` / `requestFrom` address (and quantity) now take
  `uint64_t`, so values such as `0x10000` / `0x10040` are rejected as
  out of range instead of truncating to a valid register/device.
  **Compatibility impact:** normal call sites are source-compatible,
  but code that names these functions by their exact signature (e.g.
  function pointers) must update the parameter types.
- Fix documentation links and stale text (Issue #11): the English
  README's API-reference anchor, stale line-number links in
  `docs/REVIEW_1.6.0.md`, a garbled ESP32-core sentence in the FAQ, and
  an outdated development-branch note.

## 1.9.2 (2026-12-28)

- Fix register-address truncation (Issue #4): with `regBytes == 1`, passing
  `reg > 0xFF` to `writeReg` / `readReg` / `writeReg16` / `readReg16` /
  `write` / `writeGen` / `writeProgmem` / `read` (including via the stream
  syntax) now returns `Status::InvalidArg` before any transfer instead of
  silently truncating to the low byte and accessing the wrong register.
  Use `regBytes = 2` traits for 16-bit register addresses.
- Reject `BusTraits` pin selection on Classic AVR / megaAVR (Issue #5):
  SDA/SCL pins there are fixed by the hardware TWI route, so specifying
  `sdaPin` / `sclPin` other than `-1` is now a `static_assert` compile
  error instead of being silently ignored.
  **Compatibility impact:** existing AVR/megaAVR code that explicitly
  specified fixed pins via `BusTraits` (which never had any effect) will
  now fail to compile; remove the pin specification (leave `-1`).

## 1.9.1 (2026-12-26)

- Fix ESP32 core 3.3.13 compile error (Issue #2): `espSetWrite` now casts
  away const when assigning to `write.data`, whose type is `uint8_t *` on
  core 3.3.13 and `const uint8_t *` on core 4.0.0. Both cores are supported.

## 1.9.0 (2026-12-22)

- XIAO ESP32-S3 (Sense) support: CI compile job, docs (default SDA=D4/GPIO5, SCL=D5/GPIO6).

## 1.8.0 (2026-12-21)

- Sanitizer host tests in CI.

## 1.7.0 (2026-12-21)

- Resolve review follow-ups.

## 1.6.0 (2026-12-21)

- Second review pass.

## 1.5.0 (2026-12-21)

- FAQ / troubleshooting guide.

## 1.4.0 (2026-12-21)

- 開発中。

## 1.3.0 (2026-12-21)

- Fast-mode Plus（1MHz）対応 開発中。

## 1.2.0 (2026-12-21)

- ストリーム構文（opt-in）開発中。

## 1.1.0 (2026-12-21)

- CI ボード網羅拡張 開発中。

## 1.0.0 (2026-12-21)

- Classic AVR TWI、megaAVR TWI0、RP2040/RP2350、ESP32、Renesas RA の
  5 バックエンドを備えた、C++11 対応のヘッダオンリー I2C マスター API。
- 7bit / 10bit の型付きアドレス、実行時 7bit アドレス API、コンパイル時の
  SCL 速度・タイムアウト設定、ステータス通知とバスリカバリ。
- `WirestreamWireCompat.h` にオプトイン式の TwoWire 風 API を追加。
  既定32バイトの固定送受信バッファはテンプレートまたはマクロで変更可能。
- 各バックエンドのホストモックテスト、ボード別コンパイル CI、使用例、
  API リファレンス、英語 README を整備。
- 実機動作は5バックエンドすべて未確認。

## 0.9.0 (2026-12-21)

- Wire 互換シム（opt-in）開発中。

## 0.8.0 (2026-12-21)

- レビュー残課題の解消と英語 README 開発中。

## 0.7.0 (2026-12-21)

- 全体コードレビューと修正 開発中。

## 0.6.0 (2026-12-21)

- API リファレンスと EEPROM 例、コンパイル CI 開発中。

## 0.5.0 (2026-12-21)

- Renesas RA4M1 バックエンド開発中。

## 0.4.0 (2026-12-21)

- ESP32 / ESP32-S3 / ESP32-C3 向けESP-IDF I2C master driverバックエンドを追加。
- 10bitアドレス、constexpr SCL速度、タイムアウト、traitsによるピン指定、
  ドライバのバスリセットによるリカバリを追加。
- ESP32ホストモックテストとArduino-ESP32コアのコンパイル検証を追加
  （実機未確認）。

## 0.3.0 (2026-12-21)

- RP2040 / RP2350（arduino-pico）向けのI2C0/I2C1レジスタ直接バックエンドを追加。
- I2Cペリフェラルの10bitアドレスモード、constexpr SCL設定、タイムアウト、
  バスリカバリ、traitsによるピン指定を実装。
- RP2040ホストレジスタモック検証とPico/Pico 2のコアコンパイルを追加
  （実機未確認）。

## 0.2.0 (2026-12-21)

- GitHub Actions によるホストテスト CI を追加。
- 未カバー公開 API のホストテストを追加。
- PCA9685 の16チャンネル一括バースト更新例を追加。
- ATmega4809 / Nano Every 向け megaAVR TWI0 バックエンドとホストモック検証を追加（実機未確認）。
- Pinstream と同じライセンスの LICENSE を追加。

## 0.1.0 (2026-12-21)

Phase 1 prototype (AVR TWI backend).

- `Addr7` / `Addr10` compile-time address types (reserved addresses and
  out-of-range 10-bit addresses are compile errors).
- `Status` enum (Ok / AddrNack / DataNack / Timeout / BusStuck /
  ArbitrationLost / InvalidArg).
- Compile-time SCL speed to TWBR/prescaler calculation
  (closest speed not above the request; TWBR < 10 rejected).
- `Bus<>` begin/end/recover/generalCall, bus recovery (SCL 9 pulses).
- `Device<>` writeReg/readReg/write/read/writeGen/writeProgmem/
  writeRaw/readRaw/probe/waitReady, 16-bit register and data helpers,
  per-device SCL speed switching via traits.
- Runtime-address API (`wirestream::runtime`) for bus scans.
- Host tests with a register mock, including compile-failure expectations.
