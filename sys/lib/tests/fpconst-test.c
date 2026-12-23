/*
 * fpconst-test.c -- floating constants smaller than the normal range.
 *
 * FROM: fenv-test, whose underflow case multiplied 1e-308 by itself and
 * got no underflow, because kencc had made 1e-308 a NaN.  The bits are
 * compared, so no arithmetic and no printf can hide it.  A subnormal
 * float did not link at all: "double fp to single fp overflow".
 *
 * fpconst-xcheck.sh is the same question asked of all the compilers and
 * linkers on the build host.
 *
 *   gcc -o fpconst-test fpconst-test.c
 *   pcc -o fpconst-test fpconst-test.c && ./fpconst-test
 */
#include <stdio.h>
#include <string.h>

static double sd[] = { 1e-308, 4.9e-324, 2.2250738585072014e-308, -1e-308, 1e308 };
static unsigned long long wd[] = { 0x000730d67819e8d2ULL, 1, 0x0010000000000000ULL,
	0x800730d67819e8d2ULL, 0x7fe1ccf385ebc8a0ULL };
static float sf[] = { 1e-40f, 1.4e-45f, 1.17549435e-38f, -1e-40f, 16777217.0f, 16777219.0f, 3.40282347e38f };
static unsigned int wf[] = { 0x000116c2, 1, 0x00800000, 0x800116c2, 0x4b800000, 0x4b800002, 0x7f7fffff };

int
main(void)
{
	int i, fails = 0;
	unsigned long long l;
	unsigned int w;
	double d;
	float f;

	for(i = 0; i < (int)(sizeof sd/sizeof sd[0]); i++){
		memcpy(&l, &sd[i], 8);
		printf("%s  double %d: %016llx\n", l == wd[i] ? "PASS" : "FAIL", i, l);
		fails += l != wd[i];
	}
	for(i = 0; i < (int)(sizeof sf/sizeof sf[0]); i++){
		memcpy(&w, &sf[i], 4);
		printf("%s  float %d: %08x\n", w == wf[i] ? "PASS" : "FAIL", i, w);
		fails += w != wf[i];
	}
	/* and as an operand rather than as data */
	d = 1e-308;
	memcpy(&l, &d, 8);
	printf("%s  double in an expression: %016llx\n", l == wd[0] ? "PASS" : "FAIL", l);
	fails += l != wd[0];
	f = 1e-40f;
	memcpy(&w, &f, 4);
	printf("%s  float in an expression: %08x\n", w == wf[0] ? "PASS" : "FAIL", w);
	fails += w != wf[0];
	printf("%d failure(s)\n", fails);
	return fails;
}
