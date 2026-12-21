// Runtime-address I2C scanner using Wirestream's untyped probe API.
// Hardware operation has not been verified on a physical board.
#include <Wirestream.h>

using ScanBus = wirestream::Bus<100000>;

const char *statusName(wirestream::Status status) {
  switch (status) {
  case wirestream::Status::Ok:
    return "Ok";
  case wirestream::Status::AddrNack:
    return "AddrNack";
  case wirestream::Status::DataNack:
    return "DataNack";
  case wirestream::Status::Timeout:
    return "Timeout";
  case wirestream::Status::BusStuck:
    return "BusStuck";
  case wirestream::Status::ArbitrationLost:
    return "ArbitrationLost";
  case wirestream::Status::InvalidArg:
    return "InvalidArg";
  }
  return "Unknown";
}

void printAddress(uint8_t address) {
  Serial.print("0x");
  if (address < 0x10) Serial.print("0");
  Serial.println(address, HEX);
}

void setup() {
  Serial.begin(115200);

  wirestream::Status status = ScanBus::begin();
  if (status != wirestream::Status::Ok) {
    Serial.print("I2C bus initialization failed: ");
    Serial.println(statusName(status));
    return;
  }

  Serial.println("Scanning I2C addresses 0x08-0x77...");
  for (uint8_t address = 0x08; address <= 0x77; ++address) {
    status = wirestream::runtime::probe<ScanBus>(address);
    if (status == wirestream::Status::Ok) {
      printAddress(address);
    } else if (status != wirestream::Status::AddrNack) {
      Serial.print("Probe at ");
      printAddress(address);
      Serial.print(" failed: ");
      Serial.println(statusName(status));
    }
  }
  Serial.println("Scan complete.");
}

void loop() {}
