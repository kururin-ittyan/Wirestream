#include "../mock_twi.h"
#include "../../src/Wirestream.h"
// Issue #5: Classic AVR pins are fixed; BusTraits pin selection must be
// rejected at compile time instead of silently ignored.
struct PinTraits : wirestream::DefaultBusTraits {
  static constexpr int16_t sdaPin = 18;
  static constexpr int16_t sclPin = 19;
};
typedef wirestream::Bus<400000, 5000, 0, PinTraits> Bad;
int main() { return (int)Bad::begin(); }
