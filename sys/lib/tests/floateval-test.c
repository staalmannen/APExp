/*
 * floateval-test.c -- arithmetic on float and _Complex, and the frame.
 *
 * WHERE IT CAME FROM.  Three things found while testing compound
 * assignment on 9front:
 *  - f * 1.1 with a float f was computed in single precision, with
 *    (float)1.1: Plan 9's rule, not C's (6.3.1.8, FLT_EVAL_METHOD 0).
 *    pcc follows C now; 6c on its own keeps the old rule.
 *  - (float)3.3 as a constant expression kept all the digits of a double.
 *  - z * w with _Complex operands put its result, for a moment, on top of
 *    the function's own variables.
 *
 *	pcc -o floateval-test floateval-test.c && ./floateval-test
 *	gcc -o t floateval-test.c && ./t
 */
#include <stdio.h>
#include <float.h>

static int fail;

static void
check(const char *what, int ok)
{
	printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		fail++;
}

/* f * d through variables is certain to be done in double */
static float
muld(float f, double d)
{
	return f * d;
}

static void
get(double *a, double *b, double *c, int *i)
{
	*a = 1;
	*b = 2;
	*c = 3;
	*i = 4;
}

static double _Complex
mk(double re, double im)
{
	double _Complex z;

	((double*)&z)[0] = re;
	((double*)&z)[1] = im;
	return z;
}

static int
cplx(void)
{
	double a, b, c;
	int i;
	double _Complex z, w;
	double *p = (double*)&z;

	get(&a, &b, &c, &i);
	z = mk(1, 2);
	w = mk(3, -1);
	z = z * w;			/* 5 + 5i */
	if(p[0] != 5 || p[1] != 5)
		return 1;
	z = z / w;			/* 1 + 2i */
	if(p[0] < 0.999999 || p[0] > 1.000001 || p[1] < 1.999999 || p[1] > 2.000001)
		return 2;
	z = z * w + w - z;		/* 7 + 2i */
	if(p[0] < 6.999999 || p[0] > 7.000001 || p[1] < 1.999999 || p[1] > 2.000001)
		return 3;
	if(a != 1 || b != 2 || c != 3 || i != 4)
		return 4;
	return 0;
}

static const float table[] = { 3.3, 0.1 };

int
main(void)
{
	float f;
	double d;
	int i, bad, r;

	for(bad = 0, i = 1; i < 2000; i++) {
		f = i / 7.0f;
		if((float)(f * 1.1) != muld(f, 1.1))
			bad++;
	}
	check("float * 1.1 is computed in double", bad == 0);
	for(bad = 0, i = 1; i < 2000; i++) {
		volatile float v = i / 7.0f;
		float g = v, h = v;

		g *= 1.1;
		h = h * 1.1;
		if(g != muld(v, 1.1) || h != g)
			bad++;
	}
	check("float *= 1.1 is, too", bad == 0);
	f = 16777216;
	f = f + 0.5 + 0.5;
	check("16777216 + .5 + .5 in double, then rounded", f == 16777216);
	f = 16777217 * 1.0;
	check("an int times 1.0", f == 16777216);

	d = (float)3.3;
	check("(float)3.3 is not 3.3", d != 3.3);
	check("(float)3.3 == 3.3f", (float)3.3 == 3.3f);
	d = 3.3f;
	check("3.3f is not 3.3", d != 3.3);
	check("a float in a table", table[0] == 3.3f && (double)table[1] != 0.1);
	d = (float)16777217;
	check("(float)16777217", d == 16777216);
	d = 0.1f + 0.2f;
	f = 0.1f; f += 0.2f;
	check("0.1f + 0.2f folded as computed", (float)d == f);
	d = (float)1e-50;
	check("(float)1e-50 is 0", d == 0);

	r = cplx();
	printf("%s  _Complex arithmetic and the variables beside it (%d)\n",
		r ? "FAIL" : "PASS", r);
	fail += r != 0;
	printf("%d failure(s)\n", fail);
	return fail;
}
