#include <WirestreamStream.h>

typedef wirestream::Device<wirestream::Addr7<0x40> > Pca9685;

void setup() {
  if (wirestream::Bus<>::begin() != wirestream::Status::Ok) return;

  wirestream::Status status =
      wirestream::Stream<Pca9685>() << wirestream::reg(0x00) << (uint8_t)0x20;
  if (status != wirestream::Status::Ok) return;

  uint8_t mode1 = 0;
  status = wirestream::Stream<Pca9685>() >> wirestream::reg(0x00) >> mode1;
  if (status != wirestream::Status::Ok) return;
}

void loop() {}
