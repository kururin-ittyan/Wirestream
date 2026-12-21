#include "../mock_twi.h"
#include "../../src/Wirestream.h"
struct Traits : wirestream::DefaultTraits {
  static constexpr uint32_t sclHz = 400000;
  static constexpr uint32_t maxSclHz = 100000;
};
typedef wirestream::Device<wirestream::Addr7<0x40>, Traits> Bad;
int main() { Bad bad; (void)bad; return (int)Bad::probe(); }
