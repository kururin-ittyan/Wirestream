#include "../mock_twi_megaavr.h"
#include "../../src/Wirestream.h"
// Issue #5: megaAVR pins are fixed; BusTraits pin selection must be
// rejected at compile time instead of silently ignored.
struct PinTraits : wirestream::DefaultBusTraits {
  static constexpr int16_t sdaPin = 2;
  static constexpr int16_t sclPin = 3;
};
typedef wirestream::Bus<400000, 5000, 0, PinTraits> Bad;
int main() { return (int)Bad::begin(); }
