#include "../mock_i2c_rp2040.h"
#include "../../src/Wirestream.h"
// Issue #8: BusTraits pin validation.
struct PinTraits : wirestream::DefaultBusTraits {
  static constexpr int16_t sdaPin = 5;
  static constexpr int16_t sclPin = 9;
};
typedef wirestream::Bus<400000, 5000, 0, PinTraits> Bad;
int main() { return (int)Bad::begin(); }
