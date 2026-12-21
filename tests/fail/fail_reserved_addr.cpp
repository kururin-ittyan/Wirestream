#include "../mock_twi.h"
#include "../../src/Wirestream.h"
typedef wirestream::Device<wirestream::Addr7<0x00> > Bad;
int main() { Bad bad; (void)bad; return (int)Bad::probe(); }
