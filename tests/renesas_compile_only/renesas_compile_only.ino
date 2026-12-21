#include <Wirestream.h>

typedef wirestream::Device<wirestream::Addr10<0x1A3> > TenBitDevice;

static void compileBackendOperations() {
  uint8_t bytes[2] = {0, 0};
  wirestream::Bus<>::begin();
  TenBitDevice::writeReg(0x10, 0xC3);
  TenBitDevice::readReg(0x10, bytes[0]);
  TenBitDevice::read(0x20, bytes, 2);
  TenBitDevice::writeRaw(bytes, 2);
  TenBitDevice::readRaw(bytes, 2);
  TenBitDevice::probe();
}

void setup() { (void)&compileBackendOperations; }
void loop() {}
