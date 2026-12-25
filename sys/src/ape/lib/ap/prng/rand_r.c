#include <stdlib.h>
#include <stdint.h>

/* musl's, but RAND_MAX is 32767 here */
int
rand_r(unsigned int *seed)
{
	uint32_t x;

	x = *seed = *seed * 1103515245 + 12345;
	x ^= x>>11;
	x ^= x<<7 & 0x9D2C5680;
	x ^= x<<15 & 0xEFC60000;
	x ^= x>>18;
	return x>>17;
}
