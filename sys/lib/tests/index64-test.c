/*
 * index64-test.c -- an array index of 64 bits, computed and not a variable.
 *
 * Where a pointer has 32 bits only the low half of the index matters, and
 * cc/sub.c's lowhalf() computes no more than that. Before, 8c computed all
 * of it in register pairs: `out of fixed registers' in perl's regcomp.c, so
 * on 386 the first result is whether this compiles.
 *
 * gcc and pcc on every architecture: 0 failures.
 */
#include <stdio.h>
#include <string.h>

typedef unsigned long long UV;
typedef long long IV;

static int fails;

static void
check(char *what, UV got, UV want)
{
	if(got == want)
		printf("PASS %s\n", what);
	else{
		printf("FAIL %s: %llu, not %llu\n", what, got, want);
		fails++;
	}
}

static UV
dist(UV *s, UV i, UV j, unsigned long y, UV w)
{
	UV m;

	m = s[i*(y+2)+j];
	if(s[(i+1)*(y+2)+j] < m)
		m = s[(i+1)*(y+2)+j];
	if(s[i*(y+2)+(j+1)] < m)
		m = s[i*(y+2)+(j+1)];
	s[(i+1)*(y+2)+(j+1)] = (w < m+1) ? w : m+1;
	return s[(i+1)*(y+2)+(j+1)];
}

/* webp's quant_enc.c: `unknown vlong INDEX', for an element of 64 bits that
 * the compiler looks at twice */
struct score {
	IV score;
	unsigned short *cost;
};
static const unsigned short cost[4] = {5, 6, 7, 8};

static __inline__ int
bitcost(int bit, unsigned char p)
{
	return !bit ? cost[p] : cost[3-p];
}

static __inline__ IV
score(int lambda, IV rate, IV d)
{
	return rate * lambda + 256 * d;
}

static IV
scores(struct score *cur, int ctx, unsigned char p, int lambda)
{
	int m;

	for(m = -1; m <= 1; m++){
		const IV rate = (ctx == 0) ? bitcost(1, p) : 0;
		cur[m].score = score(lambda, rate, 0);
	}
	return cur[-1].score + cur[0].score * cur[1].score;
}

static int calls;
static UV
next(void)
{
	return ++calls;
}

int
main(void)
{
	UV a[64], i, j;
	IV n;
	signed char c;
	unsigned char b[8];
	int k;

	setvbuf(stdout, NULL, _IONBF, 0);
	for(k = 0; k < 64; k++)
		a[k] = 100 + k;
	i = 2;
	j = 3;
	n = -1;
	c = -2;
	check("i*5 + (j+1)", a[i*5 + (j+1)], 114);
	check("i*j - 1", a[i*j - 1], 105);
	check("a negative one", (&a[8])[n], 107);
	check("from a signed char", (&a[8])[(IV)c * 2], 104);
	check("i << 3 | j", a[i << 3 | j], 119);
	check("i ^ j", a[i ^ j], 101);
	check("~n", a[~n], 100);
	check("(i << 34) >> 34", a[(i << 34) >> 34], 102);
	check("a shift by more than 31 stays", a[(i << 33) >> 33 & 7], 102);
	check("/ and %", a[(i*100 + j) / 100 + (i*100 + j) % 100], 105);
	check("a big one divided", a[0x500000000ULL / 0x100000000ULL * (i-1)], 105);
	check("a conditional", a[i > j ? i : j + 1], 104);
	check("a comparison of 64 bits", a[(i + 0x100000000ULL > j) + 1], 102);
	check("a function's result, once", a[next() + 1], 102);
	check("... once", calls, 1);
	check("i-- as an index", a[i-- + 1], 103);
	check("... and i", i, 1);
	check("p - i", *(&a[8] - (i + 1)), 106);
	b[0] = 7;
	b[5] = 9;
	check("bytes", b[(i + 1) * 2 + 1], 9);
	a[(i+1)*4 + 2] = 5;
	check("a store", a[10], 5);
	a[(i+1)*4 + 2] += 6;
	check("+=", a[10], 11);
	for(k = 0; k < 64; k++)
		a[k] = 100 + k;
	check("perl's edit_distance", dist(a, 1, 2, 3, 500), 108);
	check("... the other arm", dist(a, 1, 2, 3, 50), 50);
	{
		struct score sc[3];

		check("an element of 64 bits, set in a loop", scores(&sc[1], 0, 1, 3), 21 + 21*21);
	}
	printf("index64-test: %d failure(s)\n", fails);
	return fails;
}
