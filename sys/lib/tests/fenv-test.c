/*
 * fenv-test.c -- <fenv.h> says and does something.
 *
 * FROM: 0.6's inventory.  Every architecture's fenv.s assembled to an
 * object without symbols, and musl's fallback for machines without a
 * floating point environment answered: no exception was ever raised and
 * fesetround() returned 0 and did nothing.  amd64 has a real one now
 * (lib/ap/fenv/fenv.c); on the others this test is EXPECTED TO FAIL.
 *
 *   gcc -frounding-math -o fenv-test fenv-test.c -lm
 *   pcc -o fenv-test fenv-test.c && ./fenv-test
 *
 * Exit status is the number of failures.
 */
#include <stdio.h>
#include <fenv.h>
#include <math.h>

static int fails;
/* volatile: the arithmetic must happen where it is written */
static volatile double one = 1, three = 3, zero = 0, huge = 1e308, tiny = 1e-308, r;

static void
ok(const char *what, long got, long want)
{
	printf("%s  %s: got %ld, want %ld\n",
		got == want ? "PASS" : "FAIL", what, got, want);
	if(got != want)
		fails++;
}

int
main(void)
{
	fenv_t e;
	fexcept_t x;
	double near, up, down, z;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("--- 1. exceptions ---\n");
	feclearexcept(FE_ALL_EXCEPT);
	ok("clear", fetestexcept(FE_ALL_EXCEPT), 0);
	r = one + one;
	ok("1+1 is exact", fetestexcept(FE_ALL_EXCEPT), 0);
	r = one / three;
	ok("1/3 is inexact", fetestexcept(FE_ALL_EXCEPT), FE_INEXACT);
	feclearexcept(FE_ALL_EXCEPT);
	r = one / zero;
	ok("1/0", fetestexcept(FE_ALL_EXCEPT), FE_DIVBYZERO);
	r = zero / zero;
	ok("0/0 besides", fetestexcept(FE_ALL_EXCEPT), FE_DIVBYZERO|FE_INVALID);
	feclearexcept(FE_DIVBYZERO);
	ok("clearing one leaves the other", fetestexcept(FE_ALL_EXCEPT), FE_INVALID);
	feclearexcept(FE_ALL_EXCEPT);
	r = huge * huge;
	ok("overflow", fetestexcept(FE_OVERFLOW) != 0, 1);
	feclearexcept(FE_ALL_EXCEPT);
	r = tiny * tiny;
	ok("underflow", fetestexcept(FE_UNDERFLOW) != 0, 1);
	feclearexcept(FE_ALL_EXCEPT);
	feraiseexcept(FE_OVERFLOW);
	ok("feraiseexcept", fetestexcept(FE_OVERFLOW) != 0, 1);

	printf("--- 2. rounding ---\n");
	ok("nearest at the start", fegetround(), FE_TONEAREST);
	near = one / three;
	ok("set upward", fesetround(FE_UPWARD), 0);
	ok("  and get it", fegetround(), FE_UPWARD);
	up = one / three;
	ok("rint(2.1) upward", (long)rint(2.1), 3);
	ok("set downward", fesetround(FE_DOWNWARD), 0);
	down = one / three;
	ok("rint(2.9) downward", (long)rint(2.9), 2);
	ok("lrint(-2.1) downward", lrint(-2.1), -3);
	ok("set toward zero", fesetround(FE_TOWARDZERO), 0);
	z = -one / three;
	ok("down < up", down < up, 1);
	ok("1/3 is nearest from below", near == down, 1);
	ok("-1/3 toward zero is -down", z == -down, 1);
	ok("no such mode", fesetround(12345) != 0, 1);
	fesetround(FE_TONEAREST);
	ok("rint(2.5) to even", (long)rint(2.5), 2);

	printf("--- 3. the whole environment ---\n");
	feclearexcept(FE_ALL_EXCEPT);
	feraiseexcept(FE_INVALID);
	fesetround(FE_UPWARD);
	fegetenv(&e);
	fesetenv(FE_DFL_ENV);
	ok("default: nearest", fegetround(), FE_TONEAREST);
	ok("default: no flags", fetestexcept(FE_ALL_EXCEPT), 0);
	r = one / zero;
	ok("  and no trap on 1/0", r > huge, 1);
	fesetenv(&e);
	ok("restored: upward", fegetround(), FE_UPWARD);
	ok("restored: the flag", fetestexcept(FE_ALL_EXCEPT), FE_INVALID);
	feholdexcept(&e);
	ok("feholdexcept clears", fetestexcept(FE_ALL_EXCEPT), 0);
	r = one / zero;
	feupdateenv(&e);
	ok("feupdateenv merges", fetestexcept(FE_ALL_EXCEPT), FE_INVALID|FE_DIVBYZERO);
	fegetexceptflag(&x, FE_ALL_EXCEPT);
	feclearexcept(FE_ALL_EXCEPT);
	fesetexceptflag(&x, FE_INVALID);
	ok("fesetexceptflag, one of two", fetestexcept(FE_ALL_EXCEPT), FE_INVALID);
	fesetenv(FE_DFL_ENV);

	printf("%d failure(s)\n", fails);
	return fails;
}
