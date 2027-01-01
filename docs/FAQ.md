# よくある質問

## Wire から移行するには？

`Wire.h` の代わりに `Wirestream.h` をインクルードし、まずバスを初期化します。
Wirestream の操作は `Status` を返すため、初期化・転送の両方で結果を確認してください。

```cpp
#include <Wirestream.h>

using MainBus = wirestream::Bus<400000>;
using Sensor =
    wirestream::Device<wirestream::Addr7<0x76>,
                       wirestream::DefaultTraits, MainBus>;

void setup() {
  wirestream::Status status = MainBus::begin();
  if (status != wirestream::Status::Ok) return;

  uint8_t chipId = 0;
  status = Sensor::readReg(0xD0, chipId);
  if (status != wirestream::Status::Ok) {
    // Handle the transfer error.
  }
}
```

固定長バッファを使う TwoWire 風の書き方が必要なら、
`WirestreamWireCompat.h` の `WireCompat` をオプトインできます。ただし `Wire`
オブジェクトの定義や完全互換を提供するものではなく、送受信バッファを持ちます。
スレーブ API など未対応の機能もあります。詳細は
[API リファレンス](API.md#wire-互換シムオプトイン)を参照してください。

## AddrNack / DataNack / Timeout / BusStuck が返ります

各値は転送で検出した状態を示します。まず返された `Status` を確認し、次の点を
切り分けてください。

| Status | 意味と確認事項 |
| --- | --- |
| `AddrNack` | アドレスフェーズで NACK です。指定アドレス、デバイスの接続・電源、SDA/SCL の配線を確認してください。ESP32 は IDF ドライバが NACK の相を区別しないため、データ相の NACK も `AddrNack` として返ります。 |
| `DataNack` | データフェーズで NACK です。送信したレジスタ・データと転送順序がデバイスの仕様に合っているか確認してください。ESP32 ではこの値に区別されません。 |
| `Timeout` | 転送の待機中にタイムアウトしました。`Bus` の `TimeoutUs`、デバイスがクロックストレッチ等で応答を遅らせていないか、バスの状態を確認してください。`TimeoutUs == 0` は待たずに即時判定します。 |
| `BusStuck` | バスが解放されない、またはリカバリに失敗しました。SDA/SCL の状態、配線、プルアップ、およびバスを保持しているデバイスがないか確認してください。`Bus::recover()` の戻り値も確認できます。 |

`Bus::begin()` と各転送の戻り値を捨てずに確認してください。バックエンドごとの
エラー処理や制約は [API リファレンス](API.md#バックエンド識別と制約)を参照して
ください。特に ESP32 の NACK はアドレス相とデータ相を区別できません。

## プルアップ抵抗と速度の関係は？

I2C の SDA/SCL はプルアップで High になる信号線です。抵抗値とバスの容量は信号の
立ち上がりに関係し、抵抗値を小さくすると立ち上がりは速くなる一方、Low 駆動時の
電流は増えます。抵抗値を大きくしたり、配線・接続デバイスによる容量が大きく
なったりすると、高速時に要求される立ち上がり時間を満たせないことがあります。

Wirestream は内部プルアップを有効にする `begin(true)` を提供しますが、外付け
プルアップを推奨しています。全ボード・配線に共通する抵抗値は定めていません。
使用する電圧、デバイスの電気的仕様、バス容量に合わせて選び、実際の波形を測定して
ください。

## 10bit アドレスはどう書きますか？

アドレスはコンパイル時定数で指定します。`Addr10` の範囲は `0x000`～`0x3FF` です。

```cpp
using Device10 =
    wirestream::Device<wirestream::Addr10<0x1A3>>;
```

7bit アドレス用の `Addr7` と混同しないでください。`Addr10` には7bit用の予約
アドレス範囲チェックは適用されません。アドレス型と各バックエンドの制約は
[API リファレンス](API.md#アドレス型)を参照してください。

## デバイスごとに速度を切り替えるには？

デバイスの traits で `sclHz` を指定します。同じバス型を `Device` の第3テンプレート
引数に指定し、初期化後に各 `Device` API を呼び出すと、そのデバイスの速度で転送
されます。`maxSclHz` はデバイスの上限として別に指定します。

```cpp
using SharedBus = wirestream::Bus<400000>;

struct SensorTraits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 100000;
  static constexpr uint32_t maxSclHz = 100000;
};
using Sensor =
    wirestream::Device<wirestream::Addr7<0x76>, SensorTraits, SharedBus>;

struct PwmTraits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 400000;
  static constexpr uint32_t maxSclHz = 400000;
};
using Pwm =
    wirestream::Device<wirestream::Addr7<0x40>, PwmTraits, SharedBus>;
```

要求速度はバックエンドで実現可能でなければなりません。1MHzを使う場合の対応
バックエンドと追加設定については [API リファレンス](API.md#traits)を確認して
ください。動作例は [MixedSpeed](../examples/MixedSpeed/MixedSpeed.ino) です。

## Wire と Wirestream を同じバスで併用できますか？

併用は保証されません。Wirestream はバックエンドに応じて I2C ペリフェラルを直接
操作するか、ドライバ API でバス資源を管理します。Wire と Wirestream の間で
ペリフェラル設定や転送を調停・同期する共通機構は提供していません。同じハードウェア
バスを両方から操作すると、設定や転送が競合する可能性があります。利用するバスは
どちらか一方に任せてください。

## スレーブモードは使えますか？

使えません。Wirestream は I2C マスター専用です。
`WirestreamWireCompat.h` にもスレーブモード、および `onReceive()` /
`onRequest()` はありません。

## 実機で確認されていますか？

現在、5つのバックエンドすべてで実機動作は未確認です。ホストモックテストと
Arduino コア上でのコンパイル検証はありますが、それらは実機での動作確認では
ありません。実際の SCL 波形・速度、Repeated START、10bit アドレス転送、エラー復帰後
のバス再利用性などは、対象ボードと接続デバイスで別途確認してください。

## XIAO ESP32-S3 (Sense) で使う場合

デフォルトの SDA/SCL は variant の定義どおり D4 (GPIO5) / D5 (GPIO6) です。
カメラ (OV2640) と PDM マイクのピンとは競合しません。別のピンを使う場合は
Bus traits の `sdaPin` / `sclPin` で指定してください。

## ESP32 core のバージョンはどれが使えますか？

3.3.13 と 4.0.0 の両方で使える想定です。`i2c_operation_job_t` の
`write.data` の型は core 4.0.0 で `const uint8_t *`、3.3.13 で
`uint8_t *` と異なるため、1.9.0 は 3.3.13 で const 変換エラーに
なっていました（Issue #2）。1.9.1 で両方の型に通る形に修正しています。
