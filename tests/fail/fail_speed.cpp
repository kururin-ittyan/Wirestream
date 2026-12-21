#include "../mock_twi.h"
#include "../../src/Wirestream.h"
typedef wirestream::Bus<800000> Bad;
int main() { return (int)Bad::begin(); }
