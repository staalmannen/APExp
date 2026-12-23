/*
 * nancmp-test.c -- comparisons with a NaN.
 *
 * WHERE IT CAME FROM.  sscanf("nan") could not be checked with x != x: that
 * was false.  6c compared with UCOMISD, which sets the flags of "equal"
 * and of "below" when an operand is a NaN, and branched on those alone; so
 * ==, > and >= were true of a NaN, and != false.  Also fabs(-0.0) was
 * -0.0, and fabs of a NaN kept its sign.
 *
 * Every comparison is made four ways, since each is another branch: as a
 * value, as a condition, negated, and with a constant.
 *
 *	pcc -o nancmp-test nancmp-test.c && ./nancmp-test
 *	gcc -o t nancmp-test.c -lm && ./t
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int fail;

static void
check(const char *what, int got, int want)
{
	if(got != want) {
		printf("FAIL  %s: %d\n", what, got);
		fail++;
	}
}

#define OP(T, name, op)						\
static int name##v(T a, T b) { return a op b; }			\
static int name##c(T a, T b) { if(a op b) return 1; return 0; }	\
static int name##n(T a, T b) { if(!(a op b)) return 0; return 1; } \
static int name##k(T a) { return a op 1.5f; }			\
static int name##l(T a) { return 1.5f op a; }			\
static int name##w(T a, T b) { int i = 0; while(a op b && i < 3) i++; return i; } \
static int name##a(T a, T b) { return a op b && b op a; }	\
static int name##o(T a, T b) { return a op b || b op a; }

#define TYPE(T, p)						\
OP(T, p##eq, ==) OP(T, p##ne, !=) OP(T, p##lt, <)		\
OP(T, p##le, <=) OP(T, p##gt, >) OP(T, p##ge, >=)		\
static int p##t(T a) { return a ? 1 : 0; }			\
static int p##f(T a) { if(!a) return 1; return 0; }

TYPE(double, d)
TYPE(float, f)

/* W: what A op B is; R: what B op A is */
#define ONE(name, A, B, W, R) do {				\
	check(#name " as a value", name##v(A, B), W);		\
	check(#name " as a condition", name##c(A, B), W);	\
	check(#name " negated", name##n(A, B), W);		\
	check(#name " in a loop", name##w(A, B), (W) ? 3 : 0);	\
	check(#name " &&", name##a(A, B), (W) && (R));		\
	check(#name " ||", name##o(A, B), (W) || (R));		\
} while(0)
/* E: equal, L: less, G: greater */
#define ALL(P, A, B, E, L, G) do {				\
	ONE(P##eq, A, B, E, E);					\
	ONE(P##ne, A, B, !(E), !(E));				\
	ONE(P##lt, A, B, L, G);					\
	ONE(P##gt, A, B, G, L);					\
	ONE(P##le, A, B, (L)||(E), (G)||(E));			\
	ONE(P##ge, A, B, (G)||(E), (L)||(E));			\
} while(0)

int
main(void)
{
	double nan = strtod("nan", NULL), inf = HUGE_VAL, z = 0, d;
	float fnan = nan;
	unsigned char b[8], c[8];

	ALL(d, 1.0, 2.0, 0, 1, 0);
	ALL(d, 2.0, 1.0, 0, 0, 1);
	ALL(d, 2.0, 2.0, 1, 0, 0);
	ALL(d, 0.0, -0.0, 1, 0, 0);
	ALL(d, -inf, inf, 0, 1, 0);
	ALL(d, inf, inf, 1, 0, 0);
	ALL(d, nan, 1.0, 0, 0, 0);
	ALL(d, 1.0, nan, 0, 0, 0);
	ALL(d, nan, nan, 0, 0, 0);
	ALL(d, nan, inf, 0, 0, 0);
	ALL(f, 1.0f, 2.0f, 0, 1, 0);
	ALL(f, 2.0f, 1.0f, 0, 0, 1);
	ALL(f, 2.0f, 2.0f, 1, 0, 0);
	ALL(f, fnan, 1.0f, 0, 0, 0);
	ALL(f, 1.0f, fnan, 0, 0, 0);
	ALL(f, fnan, fnan, 0, 0, 0);
	check("nan == 1.5", deqk(nan) + dltk(nan) + dlek(nan) + dgtk(nan) + dgek(nan), 0);
	check("nan != 1.5", dnek(nan) + dnel(nan) + fnek(nan) + fnel(nan), 4);
	check("1.5 == nan", deql(nan) + dltl(nan) + dlel(nan) + dgtl(nan) + dgel(nan), 0);
	check("1.5 with 2", deqk(2) + dltk(2) + dlek(2) + 10*dgtk(2) + 10*dgek(2) + 100*dgtl(2) + 1000*dltl(2), 1020);
	check("a NaN is true", dt(nan) + ft(fnan), 2);
	check("!nan", df(nan) + ff(fnan), 0);
	check("0.0, 1.0", dt(0) + dt(-0.0) + 10*dt(1) + 100*df(0) + 1000*df(1), 110);
	check("inf - inf", inf - inf == 0, 0);
	d = z / z;
	check("0/0 is a NaN", d != d, 1);
	check("isnan", isnan(nan) != 0 && !isnan(1.0) && isnan(d) != 0, 1);

	d = -0.0;
	d = fabs(d);
	memcpy(b, &d, 8);
	d = 0.0;
	memcpy(c, &d, 8);
	check("fabs(-0.0) is 0.0", memcmp(b, c, 8), 0);
	check("fabsf(-0.0)", 1/fabsf(-0.0f) > 0, 1);
	check("fabs(-1), fabs(-inf)", fabs(-1.0) == 1 && fabs(-inf) == inf && fabs(2.0) == 2, 1);
	check("fabs(-nan) is positive", signbit(fabs(-nan)) != 0, 0);
	check("fmin, fmax leave out a NaN", fmin(nan, 1) == 1 && fmax(1, nan) == 1, 1);

	printf("%d failure(s)\n", fail);
	return fail;
}
