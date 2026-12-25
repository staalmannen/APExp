/*
 * deep64-test.c -- expressions of 64 bits that are deeper than there are
 * registers.
 *
 * 386 has seven registers and a value of 64 bits takes two. 8c kept one pair
 * for every level at which both operands were computed, and said `out of
 * fixed registers' for SHA-512 and Tiger as php writes them. An operand waits
 * on the stack now when registers are few (cgen64.c, fewregs()).
 *
 * There is still an end to it: comparisons inside an index into an array
 * of 64-bit values (X(E6) here) fail to compile.
 *
 * Every expression is computed twice: with operators, and with a call for
 * each of them, which is never deep. gcc and pcc: 0 failures.
 */
#include <stdio.h>

typedef unsigned long long U;
typedef long long S;

static int fails, n;

static U fadd(U a, U b){ return a + b; }
static U fsub(U a, U b){ return a - b; }
static U fxor(U a, U b){ return a ^ b; }
static U fand(U a, U b){ return a & b; }
static U for_(U a, U b){ return a | b; }
static U fmul(U a, U b){ return a * b; }
static U fshl(U a, int b){ return a << b; }
static U fshr(U a, int b){ return a >> b; }
static U fsar(U a, int b){ return (U)((S)a >> b); }
static U fcom(U a){ return ~a; }
static U fneg(U a){ return -a; }
static U flt(U a, U b){ return a < b; }
static U feq(U a, U b){ return a == b; }
static U fslt(U a, U b){ return (S)a < (S)b; }

#define oadd(a, b)	((a) + (b))
#define osub(a, b)	((a) - (b))
#define oxor(a, b)	((a) ^ (b))
#define oand(a, b)	((a) & (b))
#define oor_(a, b)	((a) | (b))
#define omul(a, b)	((a) * (b))
#define oshl(a, b)	((a) << (b))
#define oshr(a, b)	((a) >> (b))
#define osar(a, b)	((U)((S)(a) >> (b)))
#define ocom(a)		(~(a))
#define oneg(a)		(-(a))
#define olt(a, b)	((U)((a) < (b)))
#define oeq(a, b)	((U)((a) == (b)))
#define oslt(a, b)	((U)((S)(a) < (S)(b)))

#define P(o, f)		o##f
#define ROT(o, x, k)	P(o, or_)(P(o, shr)(x, k), P(o, shl)(x, 64 - (k)))
#define SIG(o, x, i, j, k) P(o, xor)(P(o, xor)(ROT(o, x, i), ROT(o, x, j)), ROT(o, x, k))
#define CH(o, x, y, z)	P(o, xor)(P(o, and)(x, y), P(o, and)(P(o, com)(x), z))

/* SHA-512's round */
#define E1(o) P(o, add)(P(o, add)(P(o, add)(P(o, add)(h, SIG(o, e, 14, 18, 41)), CH(o, e, f, g)), k[i]), w[i])
/* all of it on the right, which is the deep side of a minus */
#define E2(o) P(o, sub)(a, P(o, sub)(P(o, xor)(b, c), P(o, sub)(SIG(o, d, 1, 8, 7), P(o, sub)(CH(o, a, b, c), P(o, sub)(ROT(o, e, 33), P(o, add)(f, g))))))
/* both sides alike */
#define E3(o) P(o, sub)(SIG(o, a, 28, 34, 39), SIG(o, b, 19, 61, 6))
#define E4(o) P(o, xor)(P(o, sub)(P(o, mul)(P(o, add)(a, b), P(o, sub)(c, d)), P(o, mul)(P(o, xor)(e, f), P(o, or_)(g, h))), P(o, mul)(P(o, sub)(a, c), P(o, add)(b, d)))
/* Tiger's: indexes out of a value of 64 bits */
#define E5(o) P(o, sub)(a, P(o, xor)(P(o, xor)(P(o, xor)(k[(unsigned char)c & 7], w[(unsigned char)(((unsigned)c) >> 16) & 7]), k[(unsigned char)(c >> 32) & 7]), w[(unsigned char)(((unsigned)(c >> 32)) >> 16) & 7]))
/* comparisons, whose operands are pairs too */
#define E6(o) P(o, add)(P(o, lt)(SIG(o, a, 3, 5, 9), SIG(o, b, 4, 6, 8)), P(o, shl)(P(o, slt)(P(o, sub)(P(o, xor)(a, b), P(o, add)(c, d)), P(o, sub)(P(o, xor)(e, f), P(o, add)(g, h))), 1))
#define E7(o) P(o, eq)(P(o, sub)(P(o, xor)(a, b), P(o, add)(c, d)), P(o, sub)(P(o, xor)(b, a), P(o, add)(d, c)))
/* with a constant of 64 bits, a negation, arithmetic shifts */
#define E8(o) P(o, sub)(0x0123456789abcdefULL, P(o, xor)(P(o, neg)(P(o, add)(a, b)), P(o, sar)(P(o, sub)(c, P(o, xor)(d, e)), 23)))
#define E9(o) P(o, sub)(7ULL, P(o, sub)(P(o, xor)(a, b), P(o, xor)(P(o, add)(c, d), P(o, add)(e, f))))
/* a shift by a variable, which needs CX */
#define E10(o) P(o, xor)(P(o, shl)(P(o, add)(a, b), s), P(o, xor)(P(o, shr)(P(o, sub)(c, d), s), P(o, xor)(P(o, shl)(P(o, add)(e, f), t), P(o, shr)(P(o, sub)(g, h), t))))

static void
check(char *what, U got, U want)
{
	n++;
	if(got != want){
		printf("FAIL %s: %016llx, not %016llx\n", what, got, want);
		fails++;
	}
}

#define T(E) check(#E, E(o), E(f)); q[i] = E(o); check(#E " stored", q[i], E(f)); q[(i + 1) & 7] += E(o); check(#E " in a cast", (unsigned)(E(o)), (unsigned)(E(f)))
#define X(E) check(#E " in an index", k[(unsigned)(E(o)) & 7], k[(unsigned)(E(f)) & 7])

static U
rnd(void)
{
	static U x = 88172645463325252ULL;

	x ^= x << 13;
	x ^= x >> 7;
	x ^= x << 17;
	return x;
}

int
main(void)
{
	U a, b, c, d, e, f, g, h, k[8], w[8], q[8];
	int i, j, s, t, r;

	for(r = 0; r < 50; r++){
		for(j = 0; j < 8; j++){
			k[j] = rnd();
			w[j] = rnd();
			q[j] = 0;
		}
		a = rnd(); b = rnd(); c = rnd(); d = rnd();
		e = rnd(); f = rnd(); g = rnd(); h = rnd();
		if(r % 5 == 1)
			a = b;
		if(r % 5 == 2)
			c = (unsigned)c;
		i = r & 7;
		s = r % 40 + 1;
		t = 63 - r;
		if(t < 1)
			t = 1;
		T(E1); T(E2); T(E3); T(E4); T(E5);
		T(E6); T(E7); T(E8); T(E9); T(E10);
		X(E1); X(E2); X(E3); X(E4); X(E5); X(E7); X(E8); X(E9); X(E10);
	}
	printf("%s: %d checks, %d failure(s)\n", fails ? "FAIL" : "PASS", n, fails);
	return fails != 0;
}
