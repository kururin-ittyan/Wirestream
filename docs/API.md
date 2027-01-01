# Wirestream API リファレンス

`src/Wirestream.h` の公開 API をまとめます。Wirestream は C++11 対応の
ヘッダーオンリー I2C マスターライブラリです。すべての操作は
`wirestream::Status` を返し、成功・失敗を呼び出し側で確認できます。

```cpp
#include <Wirestream.h>
```

## ステータスと STOP 制御

```cpp
enum class Status : uint8_t {
  Ok = 0, AddrNack, DataNack, Timeout, BusStuck, ArbitrationLost, InvalidArg
};
enum class Stop : uint8_t { No = 0, Yes = 1 };
```

| 値 | 意味 |
| --- | --- |
| `Ok` | 操作成功 |
| `AddrNack` | アドレスフェーズで NACK |
| `DataNack` | データフェーズで NACK |
| `Timeout` | タイムアウト |
| `BusStuck` | バスが解放されない、またはリカバリ失敗 |
| `ArbitrationLost` | マルチマスターで調停負け（自動再送なし） |
| `InvalidArg` | NULL バッファ、長さ 0、`regBytes == 1` で `0xFF` を超えるレジスタアドレスなどの不正な引数 |

`Stop` 引数を取る書き込み API は既定で `Stop::Yes` です。`Stop::No` は
その転送の末尾で STOP を発行しません。STOP なしでバスを保持している間は、
同じバス上の後続転送も同じ実効 SCL 速度で行う必要があります。速度が異なる
転送は、バス上で処理を始める前に `InvalidArg` を返します。STOP を発行する
転送、成功した `recover()`、または `end()` で保持状態が解除されます。

## アドレス型

アドレスはコンパイル時定数で指定します。

```cpp
template <uint64_t A> struct Addr7;
template <uint64_t A> struct Addr10;
```

`Addr7<A>` は通常の 7bit アドレス（既定で `0x08`～`0x77`）、
`Addr10<A>` は `0x000`～`0x3FF` の 10bit アドレスです。範囲外は
コンパイルエラーです。`WIRESTREAM_ALLOW_RESERVED_ADDR` を定義すると
`Addr7` の予約アドレス範囲チェックを無効にします。`value` と
`tenBit` は両型で利用でき、`slaW` / `slaR` は `Addr7`、
`headerW` / `headerR` / `low` / `packed` は `Addr10` の公開定数です。

## Traits

```cpp
struct DefaultTraits {
  static constexpr uint32_t sclHz = 400000;
  static constexpr uint32_t maxSclHz = 400000;
  static constexpr uint8_t regBytes = 1;
  static constexpr bool dataLittleEndian = false;
};

struct DefaultBusTraits {
  static constexpr int16_t sdaPin = -1;
  static constexpr int16_t sclPin = -1;
};
```

デバイス traits を継承して必要な値を上書きします。

```cpp
struct EepromTraits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
  static constexpr uint32_t maxSclHz = 400000;
  static constexpr uint8_t regBytes = 2;
};
```

`sclHz` はそのデバイスで使用する速度、`maxSclHz` はデバイス上限、
`regBytes` はレジスタアドレス長（1 または 2 バイト）です。2 バイトの
レジスタアドレスは上位バイトから送信します。`regBytes == 1` のデバイスへ
`0xFF` を超えるレジスタアドレスを渡すと、下位バイトへ切り捨てて誤った
レジスタへアクセスするのではなく、転送を始める前に `Status::InvalidArg`
を返します（`writeReg` / `readReg` / `writeReg16` / `readReg16` / `write` /
`writeGen` / `writeProgmem` / `read`、およびストリーム構文経由も同じです）。
16bit レジスタアドレスのデバイスでは `regBytes = 2` を指定してください。
レジスタ引数は `uint64_t` で受けるため、`0x10000` のような `uint16_t` より
広い値も切り捨てられず、範囲外として `Status::InvalidArg` になります
（`regBytes == 2` でも `0xFFFF` を超える値は同様です）。`dataLittleEndian` は
`readReg16` / `writeReg16` のデータ順を指定します（既定はビッグエンディアン）。
Traits の SCL 要求が `maxSclHz` を超える場合、またはバックエンドが
要求速度を実現できない場合はコンパイルエラーです。
既定の `maxSclHz` は 400 kHz のままです。Fast-mode Plus 対応バックエンドで
1 MHz を使う場合は、デバイスの仕様を確認したうえで `sclHz` と `maxSclHz` の
両方を 1 MHz に設定してください。`Bus<1000000>` が有効でも、既定の
`Device` traits の上限は自動では変更されません。

```cpp
struct FastPlusTraits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 1000000;
  static constexpr uint32_t maxSclHz = 1000000;
};
using FastPlusBus = wirestream::Bus<1000000>;
using FastPlusDevice =
    wirestream::Device<wirestream::Addr7<0x40>, FastPlusTraits, FastPlusBus>;
```

## バス

```cpp
template <uint32_t SclHz = 400000, uint32_t TimeoutUs = 5000,
          uint8_t BusNo = 0, typename BusTraits = DefaultBusTraits>
struct Bus;

static Status BusType::begin(bool pullup = false);
static void BusType::end();
static Status BusType::recover(bool pullup = false);
static Status BusType::generalCall(uint8_t cmd);
static void BusType::select();
```

`Bus<SclHz, TimeoutUs, BusNo, BusTraits>` は速度・転送タイムアウト・
バス番号・ピン設定を型で指定します。`begin()` はバスを初期化し、バスが
Low に張り付いていればリカバリも試みます。STOP なし転送でバスを保持中の
`begin()` は `InvalidArg` を返し、再初期化しません。`pullup` は内部プルアップを
有効にする指定です（外付けプルアップを推奨）。ESP32 では内部プルアップ設定が
バス作成時に固定されるため、作成済みバスと異なる `pullup` で
`begin()` / `recover()` を呼ぶと、バスを作り直して指定を反映します
（デバイスハンドルは次回転送時に再作成されます）。転送によるバス自動作成は
既存のプルアップ設定を変更しません。`recover()` は手動リカバリ後、
バスを再初期化します。`end()` はバックエンドのバス資源を解放します。
`TimeoutUs == 0` は待機なしです。ポーリング系は各状態を一度だけ確認し、
準備できていなければ `Timeout` を返します。ESP32 は IDF の実行タイムアウトを
0ms で呼び出します。ゼロでもコマンド発行と即時の状態確認は行います。
`generalCall(cmd)` は General Call アドレス `0x00` へ 1 バイトを書き込みます。
`select()` は対象バスを選択する公開メソッドです。
SDA/SCL ピンは ESP32 / RP2040・RP2350 / Renesas RA では `BusTraits` の
`sdaPin` / `sclPin` で指定できますが、**Classic AVR / megaAVR では固定ピン
（ハードウェアの TWI ルート）で指定不可**です。AVR/megaAVR で
`sdaPin` / `sclPin` に `-1` 以外を指定すると、黙って無視されるのではなく
`static_assert` でコンパイルエラーになります（既定の `-1` のままに
してください）。
指定できるバックエンドでも、次は `static_assert` でコンパイルエラーに
なります: `-1` 以外の負数（既定ピンへの黙ったフォールバック防止）、
片側だけ指定したピンがもう片側の既定ピンと衝突する場合、および
RP2040/RP2350 でそのバスの I2C ピンでない場合（I2C0 SDA は GPIO%4==0、
SCL は GPIO%4==1、I2C1 SDA は GPIO%4==2、SCL は GPIO%4==3）。
Renesas RA で IIC チャネルの SDA/SCL ペアにならないピンの組み合わせは、
初期化時に `Status::InvalidArg` になります。

`Bus` は次の公開コンパイル時定数も持ちます: `sclHz`, `timeoutUs`, `loops`,
`speed`, `twbr`, `prescalerBits`, `busNo`, `sdaPin`, `sclPin`。
`speed` の型 `SpeedConfig` は `twbr`, `prescalerBits`, `actualHz`, `valid`
を持ち、計算された速度設定を表します。

```cpp
using MainBus = wirestream::Bus<100000, 10000>;
wirestream::Status st = MainBus::begin();
if (st != wirestream::Status::Ok) {
  MainBus::recover();
}
```

## デバイス

```cpp
template <typename Addr, typename Traits = DefaultTraits,
          typename BusType = Bus<>>
struct Device;

static Status writeReg(uint64_t reg, uint8_t val, Stop stop = Stop::Yes);
static Status readReg(uint64_t reg, uint8_t &out);
static Status writeReg16(uint64_t reg, uint16_t val,
                         Stop stop = Stop::Yes);
static Status readReg16(uint64_t reg, uint16_t &out);
static Status write(uint64_t reg, const uint8_t *buf, uint16_t len,
                    Stop stop = Stop::Yes);
template <typename Gen>
static Status writeGen(uint64_t reg, uint16_t len, Gen gen,
                       Stop stop = Stop::Yes);
#if !defined(WIRESTREAM_NO_PROGMEM)
static Status writeProgmem(uint64_t reg, const uint8_t *buf, uint16_t len,
                           Stop stop = Stop::Yes);
#endif
static Status read(uint64_t reg, uint8_t *buf, uint16_t len);
static Status writeRaw(const uint8_t *buf, uint16_t len,
                       Stop stop = Stop::Yes);
static Status readRaw(uint8_t *buf, uint16_t len);
static Status probe();
#if !defined(WIRESTREAM_NO_ACK_POLLING)
static Status waitReady(uint32_t timeoutUs);
#endif
```

```cpp
using Sensor = wirestream::Device<wirestream::Addr7<0x40>>;
uint8_t id = 0;
wirestream::Status st = Sensor::readReg(0x00, id);
if (st == wirestream::Status::Ok) {
  Sensor::writeReg(0x01, id);
}
```

- `writeReg` / `readReg` は 1 バイト、`write` / `read` はレジスタ指定の
  バースト転送です。レジスタ指定読み込みは Repeated START を使います。
  `regBytes == 1` で `reg > 0xFF`、`regBytes == 2` で `reg > 0xFFFF` の
  場合は転送前に `Status::InvalidArg` を返します（上記 Traits 節参照）。
  10bit アドレスの第2バイトへの NACK は、Classic AVR / megaAVR でも
  `DataNack` ではなく `AddrNack` として返ります。
- `writeReg16` / `readReg16` は 16bit データを扱い、順序は
  `Traits::dataLittleEndian` に従います。これはレジスタアドレス長とは別設定です。
- `writeGen` は `gen(i)` が返すバイトを順に送ります。
- `writeProgmem` は PROGMEM のバッファから送信します。
- `writeRaw` / `readRaw` はレジスタアドレスを送らない転送です。
- `probe` はデバイスの ACK を確認します。RP2040/RP2350 ではコントローラの
  制約により ACK 確認時に 1 バイトを読み捨てます。
- `waitReady(timeoutUs)` は `probe()` を繰り返す ACK ポーリングです。
  `AddrNack` はポーリング継続、ACK は `Ok`、タイムアウト到達は `Timeout`、
  それ以外のエラーはそのまま返します。`timeoutUs == 0` の場合も最初の
  `probe()` を一度だけ行い、NACKならポーリング間隔を待たず `Timeout` を返します。
  このprobe自体には `BusType::timeoutUs` が適用されます。時間計測は近似です。

`Device` は `loops`, `speed`, `twbr`, `prescalerBits` の公開コンパイル時定数も
持ちます。

## 実行時アドレス API

`wirestream::runtime` は 7bit アドレスを実行時に指定する API です。
テンプレート引数 `BusType` は省略可能で、既定は `Bus<>` です。

```cpp
template <typename BusType = Bus<>>
Status probe(uint64_t addr7);
template <typename BusType = Bus<>>
Status writeReg(uint64_t addr7, uint64_t reg, uint8_t val);
template <typename BusType = Bus<>>
Status readReg(uint64_t addr7, uint64_t reg, uint8_t &out);
template <typename BusType = Bus<>>
Status writeRaw(uint64_t addr7, const uint8_t *buf, uint16_t len,
                Stop stop = Stop::Yes, uint32_t sclHz = BusType::sclHz);
template <typename BusType = Bus<>>
Status readRaw(uint64_t addr7, uint8_t *buf, uint16_t len,
               Stop stop = Stop::Yes, uint32_t sclHz = BusType::sclHz);
```

```cpp
uint8_t value = 0;
wirestream::Status st = wirestream::runtime::readReg<>(0x40, 0x00, value);
```

`probe` / `writeReg` / `readReg` は 1 バイトレジスタアドレス専用です。
`writeRaw` / `readRaw` はレジスタアドレスを送らない任意長の転送で、
`Stop::No` により後続転送と Repeated START で連結できます。転送先バッファは
呼び出し側が所有し、Wirestream 本体はバッファを保持しません。`sclHz` は
転送ごとの速度で、省略時は `BusType::sclHz` です。書き込み長 0 はアドレスのみを
送信し、読み込み長 0 は転送しません。10bit アドレスや実行時アドレスの
レジスタ指定バースト API はありません。アドレスが 7bit の範囲外、または
`writeReg` / `readReg` のレジスタが `0xFF` を超える場合は、すべての
バックエンドで `InvalidArg` を返します（広い値は切り捨てません）。

## ストリーム構文（オプトイン）

`WirestreamStream.h` を明示的にインクルードすると、`Device` の単一レジスタ
読み書きにストリーム風の演算子を使えます。通常の `Wirestream.h` は変更せず、
引き続き無バッファです。

```cpp
#include <WirestreamStream.h>

using Pca9685 = wirestream::Device<wirestream::Addr7<0x40>>;

wirestream::Status writeStatus =
    wirestream::Stream<Pca9685>() << wirestream::reg(0x00) << (uint8_t)0x20;

uint8_t mode1 = 0;
wirestream::Status readStatus =
    wirestream::Stream<Pca9685>() >> wirestream::reg(0x00) >> mode1;
```

`reg(uint64_t)` がレジスタアドレスを表します。書き込みは最後の `<<` で
`Device::writeReg()` を呼び出すため、レジスタアドレスと値は1回の
トランザクションで送信され、その演算結果として `Status` が返ります。
読み出しは `Device::readReg()` を使い、Repeated START を含む転送結果の
`Status` を返します。`Stream` はデータバッファを持たず、途中の一時オブジェクトが
保持するのはレジスタアドレス（`uint64_t`）だけです。

この構文は1回の式につき1バイトの単一レジスタ読み書きに限られ、連続する複数値の
一括送信や16bit値の読み書きには対応しません。バースト転送には
`Device::write()` / `writeGen()` / `read()`、16bit値には `writeReg16()` /
`readReg16()` を使用してください。サンプルは
`examples/StreamSyntax/StreamSyntax.ino` です。

## Wire 互換シム（オプトイン）

固定長バッファが必要な場合は、別ヘッダを明示的にインクルードします。
Wirestream 本体は引き続き無バッファです。

```cpp
#include <WirestreamWireCompat.h>

wirestream::WireCompat<> WireCompat;  // 既定で送受信各 32 バイト

void setup() {
  WireCompat.begin();
  WireCompat.setClock(100000);
  WireCompat.beginTransmission(0x40);
  WireCompat.write((uint8_t)0x00);
  uint8_t result = WireCompat.endTransmission(false);
  if (result == 0 && WireCompat.requestFrom(0x40, 1) == 1) {
    uint8_t value = (uint8_t)WireCompat.read();
    (void)value;
  }
}
```

`WireCompat<BusType, BufferSize>` で bus 型とバッファ長（1～32767）を指定できます。
既定長は `WIRESTREAM_WIRE_COMPAT_BUFFER_SIZE`（32）で、ヘッダのインクルード前に
変更することもできます。送信・受信それぞれに固定長バッファを持つため、
2 つのバッファ領域で合計 `2 * BufferSize` バイトの RAM を使い、これとは別に
少量の状態領域を持ちます。
`setClock()` はバックエンドが実現可能な速度のみ受け付け、転送中または STOP なし
転送でバスを保持している間は `InvalidArg` です。`begin()` も送信準備中または
STOP なし転送でバスを保持中の場合は `InvalidArg` を返し、送信・受信バッファや
保持状態を変更しません。

API は `begin`、`setClock`、`beginTransmission`、`write`、`endTransmission(stop)`、
`requestFrom(addr, qty, stop)`、`available`、`read`、`peek`、`flush` を提供します。
`beginTransmission` / `requestFrom` のアドレスは `uint64_t` で受けるため、
`0x10040` のような広い値が `0x40` へ切り捨てられて別デバイスへ届くことは
なく、範囲外としてエラーになります。`requestFrom` の要求長も切り捨てず、
バッファ長までに制限されます。
`endTransmission()` の戻り値は Arduino Wire の慣習に合わせ、成功 `0`、
アドレス NACK `2`、データ NACK `3`、その他 `4`、タイムアウト `5` です。
`requestFrom()` は実際に受信したバイト数を返し、要求長はバッファ長までに制限
されます。受信エラーの詳細は `lastStatus()` で確認できます。`flush()` は同期
転送のため何もしません。スレーブモードおよび `onReceive()` / `onRequest()` は
未対応です。このシムは `Wire` オブジェクトを定義せず、`Wire.h` の完全互換でも
ありません。`Wire.h` と同じペリフェラルを同時に使うことも保証しません。

## 機能削減・設定マクロ

以下は `Wirestream.h` をインクルードする前に定義します。

| マクロ | 効果 |
| --- | --- |
| `WIRESTREAM_NO_RECOVERY` | バスリカバリ処理を無効化します。リカバリが必要な状態では成功を返さず、`BusStuck` になります。 |
| `WIRESTREAM_NO_ACK_POLLING` | `Device::waitReady()` を宣言しません。 |
| `WIRESTREAM_NO_PROGMEM` | `Device::writeProgmem()` を宣言しません。 |
| `WIRESTREAM_ALLOW_RESERVED_ADDR` | `Addr7` の予約アドレス範囲チェックを無効にします。 |
| `WIRESTREAM_ALLOW_LOW_TWBR` | クラシック AVR で推奨最小値未満の TWBR を許可します。 |
| `WIRESTREAM_BACKEND_AVR` / `WIRESTREAM_BACKEND_MEGAAVR` / `WIRESTREAM_BACKEND_RP2040` / `WIRESTREAM_BACKEND_ESP32` / `WIRESTREAM_BACKEND_RENESAS` | 対応アーキテクチャ判定の代わりにバックエンドを選択します。対象 MCU とコアが必要です。 |

## バックエンド識別と制約

`WIRESTREAM_BACKEND_ID` はヘッダーが選択したバックエンドを示します。
このマクロの値はコンパイル時の `#if` 条件などで利用できます。

| ID | バックエンド・対象 | SCL 要求上限 / Fast-mode Plus |
| ---: | --- | --- |
| `1` | クラシック AVR TWI: ATmega328P / 168P / 328PB / 2560 / 32U4 | Fast-mode は最大 400 kHz。1 MHz Fast-mode Plus は非対応です。標準の 16 MHz では 1 MHz に `TWBR=0` が必要となり、既定の `TWBR >= 10` チェックで拒否されます。`WIRESTREAM_ALLOW_LOW_TWBR` はこの安全チェックを解除しますが、FMP対応を有効にするものではありません。 |
| `2` | megaAVR TWI0: ATmega4809 | 最大要求速度 1 MHz。計算後の速度が 400 kHz を超える場合に `TWI0.CTRLA.FMPEN` を設定し、`MBAUD` はクロックと立ち上がり時間から計算します。実際の速度は要求値以下に丸められます。バス番号は `0` のみ。 |
| `3` | RP2040/RP2350 I2C: Pico / Pico 2（arduino-pico） | FS SCL カウンタで最大要求速度 1 MHz。カウント値はシステムクロックから計算されるため実際の速度は要求値以下になります。バス番号 `0` / `1`。`BusTraits` で SDA/SCL ピン指定可。`probe()` は 1 バイトを読み捨てます。 |
| `4` | ESP32 I2C: ESP32 / ESP32-S3 / ESP32-C3（ESP-IDF master driver） | ESP-IDF I2C master driver に要求速度を渡し、最大 1 MHz。バス番号は `0` / `1` かつ SoC に存在するポート。`BusTraits` で SDA/SCL ピン指定可。NACK は相を区別できず `AddrNack` として返ります。`writeGen()` は最大 256 バイトで、それを超えると `InvalidArg` です。 |
| `5` | Renesas RA IIC: RA4M1 / UNO R4 Minima・WiFi | 100 kHz / 400 kHz。Arduino RA4M1 コアでは `BSP_FEATURE_IIC_FAST_MODE_PLUS=0` のため 1 MHz は選択できません。バス番号 `0`～`2`。`BusTraits` で SDA/SCL ピン指定可。 |

指定速度がバックエンドで実現不能な場合やバス番号が範囲外の場合は
コンパイルエラーです。バックエンドにないボードはヘッダーインクルード時に
エラーになります。速度計算の詳細と動作確認状況は
[Wirestream_Spec.md](Wirestream_Spec.md) を参照してください。

Fast-mode Plus の 1 MHz は megaAVR、RP2040/RP2350、ESP32 で選択できます。
上記の速度は要求上限であり、クロック分周によって実際の SCL は低くなる場合が
あります。Classic AVR と現在の Renesas RA4M1 コアでは 1 MHz を選択できません。
Hs-mode（3.4 MHz）はどのバックエンドでも未対応で、今回の対応対象外です。
