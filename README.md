English version: [README.en.md](README.en.md)

# Wirestream

Arduino 向け、I2C マスター専用の超軽量・低メモリ・高速ライブラリです。
`Wire.h` の置き換えを目指し、Servostream 内蔵の `MiniTWI.h` を切り出して一般化します。

- マスター専用・ヘッダオンリー。通常の `read` / `write` は呼び出し側バッファを直接利用
- アドレスを `Addr7<0x40>` / `Addr10<0x1A3>` 型でコンパイル時定数化
- SCL 速度・タイムアウトも `constexpr` で確定し、誤用はコンパイルエラーで検出
- 戻り値はステータス列挙（AddrNack / DataNack / Timeout / BusStuck 等）
- デバイスごとに SCL 速度を切り替え可能（traits の `sclHz`）

公開 API のシグネチャとバックエンド別制約は
[docs/API.md](docs/API.md) を参照してください。
よくある質問とトラブルシューティングは
[docs/FAQ.md](docs/FAQ.md) を参照してください。

## 状態

v1.9.1 です。対応バックエンドと検証対象は次のとおりです。

| バックエンド | 対応ボード | 方式 | SCL 上限 / FMP | ホストテスト / CI コンパイル対象 |
| --- | --- | --- | --- | --- |
| Classic AVR TWI | ATmega328P / 168P / 328PB / 2560 / 32U4 | TWI レジスタ直接操作 | 400 kHz。TWBR制約により1 MHz非対応 | ホストモック / Uno・Nano・Mega・Leonardo |
| megaAVR TWI0 | ATmega4809 / Arduino Nano Every | TWI0 レジスタ直接操作 | 1 MHz。FMPENを設定 | ホストモック / Nano Every |
| RP2040/RP2350 I2C | Raspberry Pi Pico / Pico 2 | I2C レジスタ直接操作（arduino-pico） | 1 MHz。FSカウンタで生成 | ホストモック / Pico・Pico 2 |
| ESP32 I2C | ESP32 / ESP32-S3 / ESP32-C3 | ESP-IDF I2C master driver | 1 MHz。IDFドライバに指定 | ホストモック / ESP32・M5Stack Core・XIAO ESP32-S3 |
| Renesas RA IIC | RA4M1 / Arduino UNO R4 Minima / WiFi | FSP 初期化 + レジスタ直接ポーリング | 400 kHz。RA4M1コアでFMP無効 | ホストモック / UNO R4 Minima・WiFi |

1 MHz は megaAVR、RP2040/RP2350、ESP32 で選択できます。SCL の分周値は
クロックから計算されるため、実際の速度は要求値より低くなる場合があります。
Classic AVR はTWBR制約、RA4M1 はコア設定（`BSP_FEATURE_IIC_FAST_MODE_PLUS=0`）
により1 MHz非対応です。Hs-mode（3.4 MHz）は今回の対象外で、全バックエンドで
未対応です。`Device` の既定 `maxSclHz` は400kHzのままです。対応バックエンドで
1MHzを使うときは、デバイスの仕様を確認し `sclHz` と `maxSclHz` の両方を
1MHzに設定してください。

5バックエンドすべてにホストモックテストがあります。CI は表の最終列に記載した
ボードごとに全 example のコアコンパイルを行う構成です。**5バックエンドすべて、
実機での動作は未確認です。** 実バス波形、SCL 精度、エラー復帰後の再利用性は
実機で確認が必要です。ホストテストは通常実行に加えて AddressSanitizer と
UndefinedBehaviorSanitizer を有効にした実行も CI で行います。

ESP32 core は 3.3.13 と 4.0.0 の両方で使える想定です（`write.data` の
const 有無の違いを吸収しています）。ESP32 は `Wire` に依存せず、
`driver/i2c_master.h` を使用します。7/10bit
アドレス、最大1MHz、タイムアウト、traitsによるピン指定、ドライバの
バスリセットによるリカバリに対応します。既定ピンはvariantの `SDA` / `SCL` で、
`Bus` の第4テンプレート引数で変更できます。RP2040/RP2350 の既定ピンは
variantの `SDA` / `SCL`（なければ `PIN_WIRE0_SDA` / `PIN_WIRE0_SCL`）で、
同様に変更できます。RPのI2Cペリフェラルは10bitアドレスに対応しますが、
最大1MHzの Fast-mode Plus までFSタイミングカウンタで設定できます。`probe()` は
ACK確認のため1バイトを読み出して破棄します。

Renesas RA4M1（`arduino:renesas_uno`）は Wire ライブラリに依存せず、
FSP IIC マスタードライバで初期化したレジスタを直接ポーリングします。
7/10bitアドレス、100/400kHzに対応します。現在のArduino RA4M1コアは
`BSP_FEATURE_IIC_FAST_MODE_PLUS=0` のため、
1MHz Fast-mode Plusには対応しません。
タイムアウト、最大9パルスのバスリカバリに対応します。既定ピンはvariantの
`WIRE_SDA_PIN` / `WIRE_SCL_PIN` で、`Bus` の第4テンプレート引数で変更できます。
コアの FSP 設定は10bitモードを無効にしているため、10bitの標準アドレス
シーケンスはレジスタを直接操作して送信します。

ESP-IDF driver API はNACKをアドレス相/データ相に分けて報告しないため、
ESP32バックエンドではNACKを `Status::AddrNack` として返します。
`writeGen()` は同ドライバAPIの連続データ領域要件のため、最大256バイトを
スタック上へ一時生成し、それを超える長さは `Status::InvalidArg` になります。
通常の `write()` / `read()` は
呼び出し側バッファを直接ドライバへ渡し、ライブラリ側でコピーしません。

## 使い方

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

### Wire 風 API（オプトイン）

`Wire.h` の代わりに固定長バッファを使いたい場合は、互換シムだけを
インクルードします。Wirestream 本体は引き続き無バッファです。

```cpp
#include <WirestreamWireCompat.h>

wirestream::WireCompat<> WireCompat; // 送受信各32バイト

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

`WireCompat<BusType, BufferSize>` またはインクルード前の
`WIRESTREAM_WIRE_COMPAT_BUFFER_SIZE` でバッファ長を変更できます。送受信に
それぞれ固定バッファを持ち、合計 `2 * BufferSize` バイトの RAM を使用します
（バッファ領域の合計。別途少量の状態領域が必要。長さは1～32767）。
`endTransmission()` は成功 `0`、アドレス NACK `2`、データ NACK `3`、
その他 `4`、タイムアウト `5` を返します。`setClock()` はバックエンドが
実現できる速度のみ受け付け、STOPなしでバスを保持している間は変更できません。
要求長は受信バッファ長までに制限されます。
詳細なエラーは `lastStatus()` で確認できます。`flush()` は何もしません。
スレーブモードと `onReceive()` / `onRequest()` は未対応です。`Wire` オブジェクトは
定義せず、`Wire.h` の完全互換ではありません。`Wire.h` との同時利用も保証しません。

### ストリーム構文（オプトイン）

単一レジスタの1バイト読み書きには、別ヘッダでストリーム風構文を利用できます。
本体は無バッファのままで、各演算結果から `Status` を取得できます。

```cpp
#include <WirestreamStream.h>

using Pca9685 = wirestream::Device<wirestream::Addr7<0x40>>;

wirestream::Status st =
    wirestream::Stream<Pca9685>() << wirestream::reg(0x00) << (uint8_t)0x20;
uint8_t mode1 = 0;
st = wirestream::Stream<Pca9685>() >> wirestream::reg(0x00) >> mode1;
```

送信はレジスタアドレスと値を1回のトランザクションにまとめます。バッファは持たず、
途中で保持するのはレジスタアドレスのみです。複数値の一括転送や16bit値には
対応しないため、`Device::write()` / `writeGen()` / `read()` または
`writeReg16()` / `readReg16()` を使用してください。詳細は
[API リファレンス](docs/API.md#ストリーム構文オプトイン)を参照してください。

サンプルは [examples/Basic_PCA9685](examples/Basic_PCA9685/Basic_PCA9685.ino) と
[examples/PCA9685_Burst16](examples/PCA9685_Burst16/PCA9685_Burst16.ino)（16チャンネルを一括更新）、
[examples/EEPROM_24C32](examples/EEPROM_24C32/EEPROM_24C32.ino)（16bit アドレスと ACK ポーリング）、
[examples/MixedSpeed](examples/MixedSpeed/MixedSpeed.ino)（traits でデバイスごとの速度を指定）、
[examples/BusScan](examples/BusScan/BusScan.ino)（runtime API の I2C スキャナ）、
[examples/WireCompat](examples/WireCompat/WireCompat.ino)（Wire 風 API）、
[examples/StreamSyntax](examples/StreamSyntax/StreamSyntax.ino)（ストリーム構文）、
ホストテストは `bash tests/run_host_tests.sh` で実行できます。
AddressSanitizer と UndefinedBehaviorSanitizer を有効にする場合は
`WIRESTREAM_SANITIZE=1 bash tests/run_host_tests.sh` を実行してください。
