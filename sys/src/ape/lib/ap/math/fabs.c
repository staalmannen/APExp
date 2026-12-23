#include <math.h>
#include <stdint.h>

/* the sign bit, for -0.0 and a NaN have one too */
double
fabs(double x)
{
	union {double f; uint64_t i;} u;

	u.f = x;
	u.i &= 0x7fffffffffffffffULL;
	return u.f;
}
