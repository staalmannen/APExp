/*
 * compound-assign-test.c -- mixed-signedness compound assignment.
 *
 * C99 6.5.16.2p3: "A compound assignment of the form E1 op= E2 is
 * equivalent to the simple assignment expression E1 = E1 op (E2)",
 * bar evaluating E1 once. So the usual arithmetic conversions apply to
 * "E1 op (E2)" first, and only then is the result converted back to
 * the type of E1. When E1 is vlong and E2 is uvlong, the operation is
 * therefore UNSIGNED.
 *
 * This came out of cpp's #if evaluator, which had
 *
 *   vlong rv1; ... rv1 /= (uvlong)rv2;
 *
 * to divide unsigned. It divided signed, so UINTMAX_MAX / 2 evaluated
 * to 0 rather than INTMAX_MAX, and GNU tar's
 *
 *   #if ! (INTMAX_MAX <= UINTMAX_MAX / 2)
 *   # error "sysinttostr: uintmax_t cannot represent all intmax_t values"
 *
 * fired. cpp no longer relies on the implicit conversion, so tar builds
 * either way; this is here to say whether the compiler itself is right.
 *
 * The last case is the interesting comparison: the same operands via a
 * simple assignment work. If that one passes and the compound ones
 * fail, the fault is specifically in how op= converts its operands --
 * most likely converting E2 to the type of E1 before operating, rather
 * than after.
 *
 * Build and run:  pcc -o compound-assign-test compound-assign-test.c
 * Prints "PASS" per case; exit status is the number of failures.
 */

#include <stdio.h>

typedef long long vlong;
typedef unsigned long long uvlong;

static int failures;

static void
check(const char *what, uvlong got, uvlong want)
{
	if (got == want)
		printf("PASS  %s\n", what);
	else {
		printf("FAIL  %s: got %llu, want %llu\n", what,
		       (unsigned long long)got, (unsigned long long)want);
		failures++;
	}
}

int
main(void)
{
	vlong rv1;
	vlong rv2;
	uvlong u;

	/* -1 as a vlong is UINTMAX_MAX as a uvlong. */
	rv1 = -1;
	rv2 = 2;

	rv1 /= (uvlong)rv2;
	check("vlong /= (uvlong): -1 / 2", (uvlong)rv1, 0x7fffffffffffffffULL);

	rv1 = -1;
	rv2 = 2;
	rv1 %= (uvlong)rv2;
	check("vlong %= (uvlong): -1 % 2", (uvlong)rv1, 1);

	rv1 = -1;
	rv2 = 2;
	rv1 = (vlong)((uvlong)rv1 / (uvlong)rv2);
	check("vlong = (uvlong)/(uvlong) [both cast]",
	      (uvlong)rv1, 0x7fffffffffffffffULL);

	/* Simple assignment, one operand cast: the conversions should make
	   the whole division unsigned here too. This is the case cpp's
	   comparisons rely on, and it was working. */
	rv1 = -1;
	rv2 = 2;
	u = (uvlong)rv1 / rv2;
	check("uvlong = (uvlong)vlong / vlong [simple assign]",
	      u, 0x7fffffffffffffffULL);

	/* The comparison form, for completeness: this one was already
	   right, which is why cpp's <= worked while its / did not. */
	rv1 = -1;
	check("(uvlong)vlong > 0", (uvlong)((uvlong)rv1 > 0), 1);

	/* *= shares the OASDIV case in cc/com.c, so it takes the same
	   path. Signed and unsigned multiply agree in the low bits, so
	   this cannot tell them apart -- it is here to catch the block
	   being broken outright. */
	rv1 = -1;
	rv2 = 3;
	rv1 *= (uvlong)rv2;
	check("vlong *= (uvlong): -1 * 3", (uvlong)rv1, (uvlong)(vlong)-3);

	/* Shifts have their own block and were already right: C99
	   6.5.7p3 gives the result the promoted LEFT operand's type, so
	   reading the lvalue's type there is correct. Controls. */
	rv1 = -1;
	rv1 >>= 1;
	check("vlong >>= 1 stays arithmetic", (uvlong)rv1, (uvlong)(vlong)-1);

	u = ~0ULL;
	u >>= 1;
	check("uvlong >>= 1 is logical", u, 0x7fffffffffffffffULL);

	/*
	 * The operation happens in the type both sides promote to, not in
	 * the type of E1.  This was a known limitation until `c /= 257'
	 * was measured: it divided by (unsigned char)257, which is 1.
	 */
	{
		unsigned char c, a[4] = { 250, 251, 252, 253 };
		signed char sc;
		unsigned short us;
		int i, n;
		unsigned ui;
		float f;
		double d = 1.1;
		_Bool b;
		struct { int pad; unsigned x : 5; short s; } st = { 0, 30, -9 };
		long lv = -1;
		uvlong d2 = 2;
		unsigned char *p;

		n = 257;
		c = 250; c /= 257; check("uchar /= 257", c, 0);
		c = 250; c /= n; check("uchar /= int 257", c, 0);
		c = 250; c %= 300; check("uchar %= 300", c, 250);
		c = 250; c /= 7; check("uchar /= 7", c, 35);
		sc = -100; sc /= 1000; check("schar /= 1000", sc, 0);
		sc = -100; sc %= 7u; check("schar %= 7u", sc, (signed char)((unsigned)-100 % 7u));
		us = 60000; us /= 65537; check("ushort /= 65537", us, 0);
		i = -8; i /= 4294967294LL; check("int /= 4294967294LL", i, 0);
		i = 100; i %= 0x100000007LL; check("int %= 0x100000007LL", i, 100);
		i = -7; i /= 2; check("int /= 2", i, -3);
		ui = 7; ui /= -3; check("unsigned /= -3", ui, 0);
		lv /= d2;
		check("long /= uvlong", lv, (long)(((uvlong)(long)-1) / 2));
		lv = -1; lv /= 2ULL;
		check("long /= 2ULL", lv, (long)(((uvlong)(long)-1) / 2));
		f = 3; f *= 1.1;
		check("float *= double constant", f == (float)(3 * 1.1), 1);
		f = 7; f /= d;
		check("float /= double", f == (float)(7 / d), 1);
		f = 16777216; f += 1; check("float += 1", f == 16777216, 1);
		/* E1 has side effects: once, and the value is the new one */
		p = a; i = *p++ /= 257;
		check("*p++ /= 257: value", i, 0);
		check("*p++ /= 257: p moved once", p - a, 1);
		check("*p++ /= 257: stored", a[0] == 0 && a[1] == 251, 1);
		i = 1; a[i++] %= 1000 + n;
		check("a[i++] %= big: i", i, 2);
		check("a[i++] %= big: a[1]", a[1], 251);
		st.x /= 257; check("bit field /= 257", st.x, 0);
		st.s /= 100000; check("short member /= 100000", st.s, 0);
		b = 1; b += 2; check("bool += 2", b, 1);
		b = 0; b |= 4; check("bool |= 4", b, 1);
		b = 1; b -= 1; check("bool -= 1", b, 0);
		b = 0; b |= n == 257; check("bool |= comparison", b, 1);
	}

	if (failures)
		printf("\n%d failure(s)\n", failures);
	else
		printf("\nall ok\n");
	return failures;
}
