/*
 * complex-test.c -- _Complex arithmetic.
 *
 * WHERE IT CAME FROM.  There was no test of _Complex here, and none of it
 * worked: every operator was turned into a list of assignments that code
 * generation skipped, so z * w was whatever lay in the frame, and the
 * temporaries lay on top of the function's own variables.  The programs
 * compiled without a word.
 *
 *	pcc -o complex-test complex-test.c && ./complex-test
 *	gcc -o t complex-test.c && ./t
 */
#include <stdio.h>
#include <complex.h>

typedef double _Complex Z;
typedef float _Complex C;

static int fail;

static int
near(double a, double b)
{
	double d = a - b;

	return d < 1e-6 && d > -1e-6;
}

static void
is(const char *what, Z z, double re, double im)
{
	double *p = (double*)&z;
	int ok = near(p[0], re) && near(p[1], im);

	printf("%s  %s", ok ? "PASS" : "FAIL", what);
	if(!ok) {
		printf(": %g%+gi, not %g%+gi", p[0], p[1], re, im);
		fail++;
	}
	printf("\n");
}

static void
check(const char *what, int ok)
{
	printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		fail++;
}

static Z
mk(double re, double im)
{
	Z z;

	((double*)&z)[0] = re;
	((double*)&z)[1] = im;
	return z;
}

static C
mkf(float re, float im)
{
	C z;

	((float*)&z)[0] = re;
	((float*)&z)[1] = im;
	return z;
}

static int calls;

static Z
count(Z z)
{
	calls++;
	return z;
}

static Z real(double d) { return d; }
static double part(Z z) { return z; }
static Z wide(C z) { return z; }
static C narrow(Z z) { return z; }
static Z sum(int a, Z x, double d, Z y) { return x + y * d + a; }

struct S { int a; Z z; int b; };
static Z global;
static Z sreal = 3;
static C sfl = 1.5;
static Z sboth = 1 + 2 * I, stab[] = { I, -3 * I, (1 + I) / (1 - I), 7 / 2 };

int
main(void)
{
	double a = 1, b = 2;
	int i = 3;
	Z z = mk(1, 2), w = mk(3, -1), arr[3], ini = 4, two[2] = { 1, 2 }, *p;
	C f = mkf(1, 2), g = mkf(3, -1);
	struct S s;
	double d;

	is("a value", z, 1, 2);
	is("+", z + w, 4, 1);
	is("-", z - w, -2, 3);
	is("*", z * w, 5, 5);
	is("/", z / w, 0.1, 0.7);
	is("unary -", -z, -1, -2);
	is("a chain", (z + w) * (z - w) / w, (-11 * 3 - 10) / 10.0, (10 * 3 - 11) / 10.0);
	check("the variables beside them", a == 1 && b == 2 && i == 3);

	is("complex + double", z + a, 2, 2);
	is("double - complex", b - z, 1, -2);
	is("complex * int", z * i, 3, 6);
	is("complex / int", z / 2, 0.5, 1);
	is("int / complex", 10 / w, 3, 1);

	is("float: +", f + g, 4, 1);
	is("float: *", f * g, 5, 5);
	is("float: /", f / g, 0.1, 0.7);
	is("float * double complex", f * w, 5, 5);
	is("float complex + float", f + 0.5f, 1.5, 2);

	check("==", z == mk(1, 2) && !(z == w) && !(z == mk(1, 3)));
	check("!=", z != w && !(z != mk(1, 2)) && z != mk(0, 2));
	check("== a real", mk(4, 0) == 4 && mk(4, 1) != 4);
	check("float == double", f == z);

	z += w;
	is("+=", z, 4, 1);
	z -= w;
	is("-=", z, 1, 2);
	z *= w;
	is("*=", z, 5, 5);
	z /= w;
	is("/=", z, 1, 2);
	z *= 2;
	is("*= int", z, 2, 4);
	z = z + 1;
	is("z = z + 1", z, 3, 4);
	f *= w;
	is("float *= double complex", f, 5, 5);

	arr[0] = mk(1, 1);
	arr[1] = mk(2, 2);
	arr[2] = mk(3, 3);
	p = arr;
	*p++ *= 2;
	is("*p++ *= 2", arr[0], 2, 2);
	check("p moved once", p == arr + 1);
	arr[i - 1] += arr[1];
	is("an element", arr[2], 5, 5);
	calls = 0;
	is("f(z) * f(w)", count(mk(1, 2)) * count(w), 5, 5);
	check("each called once", calls == 2);

	s.a = 7;
	s.b = 8;
	s.z = 0;
	s.z += 1.5;
	is("a member", s.z, 1.5, 0);
	check("its neighbours", s.a == 7 && s.b == 8);
	global = w;
	global = global * global;
	is("a global", global, 8, -6);

	is("a real returned", real(4), 4, 0);
	check("a complex returned as real", part(mk(6, 7)) == 6);
	d = mk(8, 9);
	check("a complex assigned to a double", d == 8);
	i = mk(8.5, 9);
	check("and to an int", i == 8);
	d = (double)(mk(1, 2) * mk(3, -1));
	check("a cast of a product", d == 5);
	is("float to double", wide(g), 3, -1);
	is("double to float", narrow(mk(3, -1)), 3, -1);
	is("arguments", sum(1, mk(1, 2), 2, mk(3, 4)), 8, 10);
	is("?:", i ? mk(1, 2) : mk(3, 4), 1, 2);
	check("in a condition", mk(0, 1) ? 1 : 0);
	check("! and &&", !mk(0, 0) && mk(1, 0) && !(mk(0, 0) || 0));
	check("sizeof", sizeof(Z) == 16 && sizeof(C) == 8 && sizeof(z * f) == 16 && sizeof(f * 2.0f) == 8);

	is("Z z = 4", ini, 4, 0);
	is("in an array", two[1], 2, 0);
	is("static Z = 3", sreal, 3, 0);
	is("static C = 1.5", sfl, 1.5, 0);
	is("static Z = 1 + 2 * I", sboth, 1, 2);
	is("a static table", stab[0] + stab[1] + stab[2] + stab[3], 3, -1);

	/* <complex.h> */
	is("1 + 2 * I", 1 + 2 * I, 1, 2);
	check("creal, cimag", creal(mk(1, 2)) == 1 && cimag(mk(1, 2)) == 2);
	check("crealf, cimagf", crealf(mkf(1, 2)) == 1 && cimagf(mkf(1, 2)) == 2);
	is("conj", conj(mk(1, 2)), 1, -2);
	check("cabs", near(cabs(mk(3, 4)), 5));
	check("cabsf", near(cabsf(mkf(3, 4)), 5));
	check("carg", near(carg(mk(0, 1)), 1.5707963267948966));
	is("csqrt(-4)", csqrt(-4), 0, 2);
	is("csqrt(3 + 4i)", csqrt(3 + 4 * I), 2, 1);
	is("cexp(i pi)", cexp(3.14159265358979323846 * I), -1, 0);
	is("clog(cexp(1 + i))", clog(cexp(1 + I)), 1, 1);
	is("cpow(1 + 2i, 2)", cpow(mk(1, 2), 2), -3, 4);
	is("csin^2 + ccos^2", csin(mk(1, 2)) * csin(mk(1, 2)) + ccos(mk(1, 2)) * ccos(mk(1, 2)), 1, 0);
	is("ctan", ctan(mk(0.5, 0.25)) * ccos(mk(0.5, 0.25)) - csin(mk(0.5, 0.25)), 0, 0);
	is("csinh, ccosh", ccosh(mk(1, 2)) * ccosh(mk(1, 2)) - csinh(mk(1, 2)) * csinh(mk(1, 2)), 1, 0);
	is("ctanh", ctanh(mk(1, 2)) * ccosh(mk(1, 2)) - csinh(mk(1, 2)), 0, 0);
	is("casin(csin)", casin(csin(mk(0.5, 0.25))), 0.5, 0.25);
	is("cacos(ccos)", cacos(ccos(mk(0.5, 0.25))), 0.5, 0.25);
	is("catan(ctan)", catan(ctan(mk(0.5, 0.25))), 0.5, 0.25);
	is("casinh(csinh)", casinh(csinh(mk(0.5, 0.25))), 0.5, 0.25);
	is("cacosh(ccosh)", cacosh(ccosh(mk(0.5, 0.25))), 0.5, 0.25);
	is("catanh(ctanh)", catanh(ctanh(mk(0.5, 0.25))), 0.5, 0.25);
	is("csqrtf", csqrtf(mkf(3, 4)), 2, 1);
	is("cexpf", cexpf(mkf(0, 1.5707963f)), 0, 1);

	printf("%d failure(s)\n", fail);
	return fail;
}
