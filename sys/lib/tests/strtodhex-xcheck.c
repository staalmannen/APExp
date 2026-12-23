/*
 * strtodhex-xcheck.c -- strtod and strtof on what C99 added: hexadecimal,
 * infinity and NaN; and strtof on negative numbers halfway between floats.
 *
 * NOT A PLAN 9 TEST: it links libap's functions beside glibc's.
 *
 *	gcc -w -std=gnu99 -O2 -I../../src/ape/lib/ap/include \
 *		-o strtodhex-xcheck strtodhex-xcheck.c -lm && ./strtodhex-xcheck
 *
 * WHERE IT CAME FROM.  strtod knew decimal only, so printf's %a could not
 * be read back and strtod("inf") was 0.  And strtof rounded "-x" the wrong
 * way when x lay just off the middle of two floats: the comparison it asks
 * for was one of magnitudes.
 *
 * glibc 2.39 misrounds some hexadecimal numbers with a subnormal result,
 * so those are counted apart. There were 21 differences in 3 million cases;
 * exact arithmetic on the first 12 found glibc wrong in ten, and the other
 * two were only errno.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <errno.h>
#define IEEE_8087 1
#define strtod ap_strtod
#define strtof ap_strtof
#include "../../src/ape/lib/ap/stdio/_fconv.c"
#include "../../src/ape/lib/ap/string/strtod.c"
#include "../../src/ape/lib/ap/string/strtof.c"
#undef strtod
#undef strtof

static int
same(double a, double b)
{
	return memcmp(&a, &b, sizeof a) == 0 || isnan(a) && isnan(b);
}

static const char *fix[] = {
	"inf", "-INF", "infinity", "infinit", "+Infinity9", "nan", "NAN",
	"nan(", "nan(12_a)x", "nan(1-)", "0x", "0x.", "0x.p1", "0xg", "0x1p",
	"0x1p+", "0X.8P1", "-0x0p0", "0x1p99999999999999",
	"0x1p-99999999999999", "\n\v12", "1e5", "i", "in", "n", "-",
	"0x1.fffffffffffff8p1023", "0x1.fffffffffffff7p1023", "0x1p-1075",
	"0x1.0000001p-1075", "0x0.00001p5", ".5", "-x", "0x1..2", " -0x1.8p1z",
};
#define NFIX	(int)(sizeof fix/sizeof fix[0])

int
main(void)
{
	long i, bad = 0, sub = 0;
	int j, k, n, r;
	char b[200], *e1, *e2, *e3, *e4, *q;
	double a, c, m;
	float f, g;
	union { float f; uint32_t u; } u;

	srand(7);
	for(i = 0; i < 1000000; i++) {
		q = b;
		if(i < NFIX)
			strcpy(b, fix[i]);
		else {
			if(rand()%2)
				*q++ = '-';
			q += sprintf(q, "0x");
			n = rand()%24;
			k = rand()%25;
			for(j = 0; j < n; j++) {
				if(j == k)
					*q++ = '.';
				*q++ = rand()%3 ? "00000000088f1"[rand()%13] :
					"0123456789abcdefABCDEF"[rand()%22];
			}
			if(rand()%8) {
				r = rand()%3 ? rand()%300 - 150 : rand()%2300 - 1200;
				q += sprintf(q, "p%d", r);
			}
			*q = 0;
		}
		a = strtod(b, &e1);
		c = ap_strtod(b, &e2);
		f = strtof(b, &e3);
		g = ap_strtof(b, &e4);
		if(e1 != e2 || e3 != e4 || !same(a, c) && fabs(c) >= DBL_MIN ||
		   !same(f, g) && fabs(g) >= FLT_MIN) {
			if(bad++ < 10)
				printf("FAIL  \"%s\": %a, %a, not %a, %a\n", b, c, g, a, f);
		} else if(!same(a, c) || !same(f, g))
			sub++;
	}
	for(i = 0; i < 200000; i++) {
		u.u = 0x3f000000 + rand()%0x2000000;
		m = ((double)u.f + nextafterf(u.f, INFINITY))/2;
		sprintf(b, "-%.60f%s", m, rand()%2 ? "001" : "");
		f = strtof(b, 0);
		g = ap_strtof(b, 0);
		if(f != g && bad++ < 20)
			printf("FAIL  strtof(\"%s\"): %a, not %a\n", b, g, f);
	}
	printf("%ld subnormal difference(s), see above\n%ld failure(s)\n", sub, bad);
	return bad != 0;
}
