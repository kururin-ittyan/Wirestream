#include "../mock_i2c_esp32.h"
#include "../../src/Wirestream.h"
// Issue #8: BusTraits pin validation.
struct PinTraits : wirestream::DefaultBusTraits {
  static constexpr int16_t sdaPin = 40;
  static constexpr int16_t sclPin = 9;
};
typedef wirestream::Bus<400000, 5000, 0, PinTraits> Bad;
int main() { return (int)Bad::begin(); }
