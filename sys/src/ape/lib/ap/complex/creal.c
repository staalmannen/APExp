#include <complex.h>

double
creal(double complex z)
{
	return *((double*)&z);
}
