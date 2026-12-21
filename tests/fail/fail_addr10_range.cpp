#include "../mock_twi.h"
#include "../../src/Wirestream.h"
typedef wirestream::Device<wirestream::Addr10<0x400> > Bad;
int main() { Bad bad; (void)bad; return (int)Bad::probe(); }
