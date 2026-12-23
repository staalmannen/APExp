#include <complex.h>

long double
cimagl(long double complex z)
{
	return *((long double*)&z + 1);
}
