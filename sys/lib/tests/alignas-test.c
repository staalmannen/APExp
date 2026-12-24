/*
 * alignas-test: _Alignas on members, statics and automatic variables.
 *
 *	pcc -o alignas-test alignas-test.c && ./alignas-test
 *	gcc -DHOST -o alignas-test alignas-test.c && ./alignas-test
 *
 * kencc takes 1, 2, 4 and 8, and 0, which does nothing; what is larger it
 * refuses ("rounding by 16").  Exits with the number of failures.
 */
#include <stdio.h>
#include <stddef.h>
#include <stdalign.h>

static int fails;

static void
want(const char *what, unsigned long long got, unsigned long long exp)
{
	printf("%s  %s: got %llu, want %llu\n", got == exp? "PASS": "FAIL", what, got, exp);
	if(got != exp)
		fails++;
}

struct M { char c; _Alignas(8) char d; char e; };
struct T { char c; _Alignas(double) char d; };
struct N { char c; struct M m; };
struct S { char c; _Alignas(8) int a[3]; char z; };
struct Z { char c; _Alignas(0) char d; };

static char pad1;
static alignas(8) char s1[3];
static char pad2;
static _Alignas(8) char s2[3];
_Alignas(8) char g1;

static void
autos(int depth)
{
	char a;
	static char p1;
	static _Alignas(8) char s1[1];
	static char p2;
	static _Alignas(8) char s2[1];
	_Alignas(8) char b;
	_Alignas(double) char c[5];

	a = b = p1 = p2 = 1;
	want("static in a block", (unsigned long long)s1 % 8, 0);
	want("static in a block, another", (unsigned long long)s2 % 8, 0);
	c[0] = a + b;
	want("automatic, 8", (unsigned long long)&b % 8, 0);
	want("automatic, double", (unsigned long long)c % 8, 0);
	if(depth > 0)
		autos(depth - 1);
}

int
main(void)
{
	want("member offset", offsetof(struct M, d), 8);
	want("member after it", offsetof(struct M, e), 9);
	want("struct size", sizeof(struct M), 16);
	want("struct alignment", alignof(struct M), 8);
	want("alignas(type)", offsetof(struct T, d), _Alignof(double));
	want("nested", offsetof(struct N, m), 8);
	want("nested size", sizeof(struct N), 24);
	want("array member", offsetof(struct S, a), 8);
	want("array struct size", sizeof(struct S), 24);
	want("alignas(0) is nothing", offsetof(struct Z, d), 1);
	want("static", (unsigned long long)s1 % 8, 0);
	want("static, another", (unsigned long long)s2 % 8, 0);
	want("global", (unsigned long long)&g1 % 8, 0);
	pad1 = pad2 = 0;
	autos(2);
	printf("%d failure(s)\n", fails);
	return fails;
}
