#include <math.h>

/* the old name of lgamma, as in BSD and glibc; signgam has the sign */
double
gamma(double x)
{
	return lgamma(x);
}
