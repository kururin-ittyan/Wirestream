#include "../mock_twi.h"
#include "../../src/Wirestream.h"
typedef wirestream::Device<wirestream::Addr7<0x140> > Bad;
int main() { return (int)Bad::probe(); }
