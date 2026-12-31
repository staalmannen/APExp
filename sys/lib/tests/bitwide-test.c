/*
 * bitwide-test.c -- bit-fields as C and the ABI want them.
 *
 * kencc used a unit of 32 bits for every bit-field, whatever its type. So
 *
 *	unsigned long long a : 40;		was refused,
 *	struct { char c; int : 7; char e; }	had 2 bytes and not 3,
 *	struct { char a : 3; }			had 4 bytes and not 1,
 *
 * and in C++ the front end, which has gcc's rule, folded other sizes into
 * the code than kencc then laid out. Beside that x.f = -1 had the value 7
 * for a signed field of 3 bits, and an unsigned one was not promoted to int.
 *
 *	pcc -o bitwide-test bitwide-test.c && ./bitwide-test
 *
 * gcc and clang agree with every line, also with -m32.
 */
#include <stdio.h>
#include <stddef.h>
#include <string.h>

typedef unsigned long long U;
typedef long long L;

#define	P(a, b)	(sizeof(void *) == 8? (a): (b))

static int fails;

static void
eq(char *what, L got, L want)
{
	if(got == want) {
		printf("PASS  %s\n", what);
		return;
	}
	printf("FAIL  %s: %lld (0x%llx), want %lld\n", what, got, got, want);
	fails++;
}

struct W { char c; U a : 40; L b : 20; U d : 64; L e : 33; int f : 5; };
struct N1 { char c; int : 7; char e; };
struct N2 { int : 3; char e; };
struct N3 { char e; int : 9; };
struct N4 { short s; int : 0; };
struct N5 { char a : 1; int : 0; char e; };
struct N6 { char c; struct { int : 9; char x; } n; int : 20; char e; };
struct C1 { char a : 3; };
struct C2 { short a : 9; };
struct C3 { char c; unsigned short a : 5; char e; };
struct C4 { unsigned char a : 5, b : 5; };
struct L1 { int i; L a : 3; };
struct L2 { int i; U a : 40; };
struct I3 { unsigned u : 3; int s : 3; unsigned w : 32; U l : 3; };
union X { U a : 40; char c; };
enum E8 { E0, E1, E7 = 7 };
typedef enum { M1 = -1, M0, M3 = 3 } EM;
struct En { enum E8 e : 3; const enum E8 k : 3; EM m : 3; };

static struct W sw = { 'c', 0xfedcba9876ULL, -5, 0x123456789abcdef0ULL, -0x80000001LL, -3 };
static struct W aw[2] = { { 1, 2, 3, 4, 5, 6 }, { .f = 7, .a = 0xffffffffffULL, .b = -1, .b = 9 } };
static struct I3 si = { 5, -2, 0x80000001U, 6 };

static int calls;
static struct W *
wp(struct W *p)
{
	calls++;
	return p;
}

static int
clob(struct I3 *p)
{
	p->s = 1;	/* the container of the field that is being assigned */
	return 2;
}

int
main(void)
{
	struct W w = { 'c', 0xfedcba9876ULL, -5, 0x123456789abcdef0ULL, -0x80000001LL, -3 };
	struct W *p = &w;
	struct I3 i = { 5, -2, 7, 6 };
	union X x;
	double d;

	printf("-- 1: where they go\n");
	eq("char; int:7; char", sizeof(struct N1), 3);
	eq("  its last member", offsetof(struct N1, e), 2);
	eq("int:3; char", offsetof(struct N2, e), 1);
	eq("char; int:9", sizeof(struct N3), 3);
	eq("short; int:0", sizeof(struct N4), 4);
	eq("char:1; int:0; char", offsetof(struct N5, e), 4);
	eq("unnamed ones, struct in struct", sizeof(struct N6), 8);
	eq("  its last member", offsetof(struct N6, e), 7);
	eq("char:3", sizeof(struct C1), 1);
	eq("short:9", sizeof(struct C2), 2);
	eq("char; unsigned short:5; char", sizeof(struct C3), 4);
	eq("  its last member", offsetof(struct C3, e), 2);
	eq("unsigned char:5, :5", sizeof(struct C4), 2);
	eq("int; long long:3", sizeof(struct L1), 8);
	eq("int; long long:40", sizeof(struct L2), P(16, 12));
	eq("the wide struct", sizeof(struct W), P(32, 28));
	eq("union with long long:40", sizeof(union X), 8);

	printf("-- 2: more than 32 bits: automatic, static, designated\n");
	eq("w.a", w.a, 0xfedcba9876ULL);
	eq("w.b", w.b, -5);
	eq("w.d", w.d, 0x123456789abcdef0LL);
	eq("w.e", w.e, -0x80000001LL);
	eq("w.f", w.f, -3);
	eq("static a", sw.a, 0xfedcba9876ULL);
	eq("static b", sw.b, -5);
	eq("static d", sw.d, 0x123456789abcdef0LL);
	eq("static e", sw.e, -0x80000001LL);
	eq("static f", sw.f, -3);
	eq("static c", sw.c, 'c');
	eq("designated f", aw[1].f, 7);
	eq("designated a", aw[1].a, 0xffffffffffULL);
	eq("designated b, the last one counts", aw[1].b, 9);
	eq("designated e, not named", aw[1].e, 0);

	printf("-- 3: operations\n");
	p->a += 0x100000000ULL;
	eq("a += 2^32", p->a, 0xffdcba9876ULL);
	p->a <<= 8;
	eq("a <<= 8 loses the top", p->a, 0xdcba987600ULL);
	p->a = ~0ULL;
	eq("++a wraps", ++p->a, 0);
	eq("a-- has the old value", p->a--, 0);
	eq("  and leaves", p->a, 0xffffffffffLL);
	eq("the neighbours: c", w.c, 'c');
	eq("the neighbours: b", w.b, -5);
	eq("b = 2^19 is negative", p->b = 0x80000, -0x80000);
	p->e = -7;
	p->e /= 2;
	eq("e /= 2", p->e, -3);
	calls = 0;
	wp(p)->a ^= 0xff;
	eq("one call of the address", calls, 1);
	eq("  a ^= 0xff", p->a, 0xffffffff00LL);
	x.a = 0x123456789aULL;
	eq("union", x.a, 0x123456789aULL);

	printf("-- 4: values and promotions\n");
	eq("i.s = -1 is -1", i.s = -1, -1);
	eq("i.s = 7 is -1", i.s = 7, -1);
	eq("i.u - 6 < 0", i.u - 6 < 0, 1);
	eq("~i.u < 0", ~i.u < 0, 1);
	eq("i.l - 7 < 0", i.l - 7 < 0, 1);
	eq("i.w - 8 > 0", i.w - 8 > 0, 1);
	d = 2.5;
	i.u = 2;
	i.u *= d;
	eq("2 *= 2.5", i.u, 5);
	i.u = clob(&i);
	eq("the call that writes to the same word", i.s, 1);
	eq("  and the field", i.u, 2);
	{
		static struct En n = { E7, E7, M1 };
		enum E8 v;

		eq("enum 0..7 in 3 bits", n.e, 7);
		eq("  and const", n.k, 7);
		eq("enum -1..3 in 3 bits", n.m, -1);
		n.e = E0;
		eq("  e - 1 < 0", n.e - 1 < 0, 1);
		v = -1;
		eq("a variable of it", (int)v, -1);
	}
	eq("static u", si.u, 5);
	eq("static s", si.s, -2);
	eq("static w", si.w, 0x80000001LL);
	eq("static l", si.l, 6);

	printf("bitwide-test: %d failure(s)\n", fails);
	return fails;
}
