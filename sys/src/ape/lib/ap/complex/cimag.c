#include <complex.h>

double
cimag(double complex z)
{
	return *((double*)&z + 1);
}
