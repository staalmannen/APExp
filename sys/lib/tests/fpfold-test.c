/*
 * fpfold-test.c -- what a compiler may not do with floating constants.
 *
 * kencc folded (x + 0x1p52) - 0x1p52, the usual way to round, to x; 0*x to 0,
 * so round(-0.1) was 0 and not -0 and 0*inf was no NaN; and x + 0.0 to x.
 * Addition is not associative in floating point.
 *
 *	pcc -o fpfold-test fpfold-test.c && ./fpfold-test
 *	gcc -o t fpfold-test.c && ./t
 */
#include <stdio.h>
#include <float.h>
#include <string.h>

static int nfail;

static void
check(char *what, double got, double want)
{
	int ok;

	ok = memcmp(&got, &want, sizeof got) == 0 || (got != got && want != want);
	printf("%s: %s", ok ? "PASS" : "FAIL", what);
	if(!ok)
		printf(" (%.17g, not %.17g)", got, want);
	printf("\n");
	nfail += !ok;
}

static double rnd(double x) { return (x + 4503599627370496.0) - 4503599627370496.0; }
static double rnd2(double x) { return 4503599627370496.0 + x - 4503599627370496.0; }
static float rndf(float x) { return (x + 8388608.0f) - 8388608.0f; }
static double assoc(double x) { return (x + 0.1) + 0.2; }
static double mulas(double x) { return (x * 1e300) * 1e-300; }
static double mul0(double x) { return 0*x; }
static double mul0r(double x) { return x*0.0; }
static double add0(double x) { return x + 0.0; }
static double add0l(double x) { return 0.0 + x; }
static double sub0(double x) { return x - 0.0; }
static double addm0(double x) { return x + -0.0; }
static double from0(double x) { return 0.0 - x; }
static double mul1(double x) { return 1.0*x; }
static int intfold(int x) { return (x + 3) + 4 + 0*x - 0; }

int
main(void)
{
	volatile double big = 1e300, mz = 0.0, inf, tenth = 0.1, z = 0.0;

	mz = -mz;
	inf = big*big;
	check("(x + 2^52) - 2^52 rounds", rnd(2.75), 3.0);
	check("(2^52 + x) - 2^52 rounds", rnd2(2.25), 2.0);
	if(FLT_EVAL_METHOD == 0)	/* the x87 unit has more digits, and larger exponents */
		check("and so does the float one", rndf(2.75f), 3.0);
	check("(x + 0.1) + 0.2 is added in that order", assoc(0.1), (tenth + tenth) + 0.2);
	if(FLT_EVAL_METHOD == 0)
		check("(x*1e300)*1e-300 overflows", mulas(1e10), inf);
	check("0*-1 is -0", mul0(-1.0), mz);
	check("-1*0.0 is -0", mul0r(-1.0), mz);
	check("0*inf is NaN", mul0(inf), inf - inf);
	check("-0 + 0.0 is 0", add0(mz), z);
	check("0.0 + -0 is 0", add0l(mz), z);
	check("-0 - 0.0 is -0", sub0(mz), mz);
	check("-0 + -0.0 is -0", addm0(mz), mz);
	check("0.0 - 0 is 0", from0(z), z);
	check("1.0*-0 is -0", mul1(mz), mz);
	check("integers are folded as before", intfold(5), 12);
	printf("%d failure(s)\n", nfail);
	return nfail;
}
