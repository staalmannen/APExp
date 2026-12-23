#include <complex.h>

float
cimagf(float complex z)
{
	return *((float*)&z + 1);
}
