/*
 * cxx-const-test.cpp: cpfe folds constants and writes its output.
 *
 *	eccp -o cxx-const-test cxx-const-test.cpp && ./cxx-const-test
 *
 * cpfe was translated to C on a machine whose long double has 80 bits, and
 * read FLT_MAX and DBL_MAX in that format into a long double of 8 bytes: two
 * bytes too many.  Beside them lay the flag that says not to write any output,
 * once the linker laid the data out in another order: no message, no file, and
 * success as status, for everything with 1+2 in it.  The limits were wrong too.
 * So the first question is whether this file compiles at all.
 */
#include <stdio.h>

static int fails;
static void check(const char *w, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", w); if (!ok) fails++; }

static int a[(256 + 31) / 32];
constexpr float fmax = 3.40282347e+38;
constexpr float fmin = -3.40282347e+38;
constexpr double dmax = 1.7976931348623157e+308;
constexpr float third = 1.0 / 3.0;
constexpr long double ld = 0.1L;
constexpr float small = 1e-45;
static_assert(1.5f + 2.5f == 4.0f, "float");
static_assert(dmax > 1e308, "double");
static_assert((float)16777217.0 == 16777216.0f, "rounding");

int main()
{
	volatile double d;
	volatile float f;
	check("an array of (256+31)/32", sizeof a / sizeof a[0] == 8);
	f = 3.40282347e+38;
	check("FLT_MAX", fmax == f && fmin == -f);
	d = 1.7976931348623157e+308;
	check("DBL_MAX", dmax == d);
	d = 1.0; d /= 3.0; f = d;
	check("a double constant to float", third == f);
	d = 0.1;
	check("a long double constant", sizeof ld != sizeof d || ld == d);
	check("the smallest float", small > 0 && small / 2 == 0);
	printf("cxx-const-test: %d failure(s)\n", fails);
	return fails;
}
