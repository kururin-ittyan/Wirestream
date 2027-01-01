#include "../mock_iic_renesas.h"
#include "../../src/Wirestream.h"
// Issue #8: BusTraits pin validation.
struct PinTraits : wirestream::DefaultBusTraits {
  static constexpr int16_t sdaPin = -2;
  static constexpr int16_t sclPin = 19;
};
typedef wirestream::Bus<400000, 5000, 0, PinTraits> Bad;
int main() { return (int)Bad::begin(); }
