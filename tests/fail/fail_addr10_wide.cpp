#include "../mock_twi.h"
#include "../../src/Wirestream.h"
typedef wirestream::Device<wirestream::Addr10<0x10000ULL> > Bad;
int main() { return (int)Bad::probe(); }
