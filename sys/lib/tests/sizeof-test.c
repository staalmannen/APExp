/*
 * sizeof-test.c -- sizeof has the type size_t, in every place it can stand.
 *
 * It was an unsigned long, which has 32 bits here also where size_t has 64:
 * php asked for 4 GB at every exit(), ocaml read 4 GB away from its heap
 * (sizeofneg-test.c). This one asks what a wider sizeof could break instead:
 * varargs, enums, switches, functions without a prototype, initialisers.
 *
 * gcc and pcc, every architecture: 0 failures.
 */
#include <stdio.h>
#include <stddef.h>
#include <stdarg.h>
#include <string.h>

static int fails;

static void
ck(char *what, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		fails++;
}

typedef struct { char c[24]; } S;
enum { Esize = sizeof(S), Enext, Eneg = -1 };
enum E2 { E2a = sizeof(int), E2b };
struct withenum { enum E2 e; int i; };
enum { Eshift = 1LL << 3 };

static int sint = sizeof(S);
static short sshort = sizeof(S);
static double sdbl = sizeof(S);
static size_t ssz = -sizeof(S);
static char pad[64 - sizeof(S)];
static char neg[sizeof(S) == 24 ? 3 : -1];
struct bits { unsigned b : sizeof(int) * 2; unsigned c : 8; };

/* as old code has it, no prototype */
static int
kr(a, b, c)
	int a, b, c;
{
	return a*10000 + b*100 + c;
}

static size_t
second(char *a, size_t n, int i)
{
	return i == 7 ? n : 0;
}

static int
ints(int n, ...)
{
	va_list ap;
	int i, r;

	r = 0;
	va_start(ap, n);
	for(i = 0; i < n; i++)
		r = r*100 + va_arg(ap, int);
	va_end(ap);
	return r;
}

static int
sw(size_t n)
{
	switch(n){
	case sizeof(char):	return 1;
	case sizeof(int):	return 4;
	case sizeof(S):		return 24;
	}
	return 0;
}

static int
swi(int n)
{
	switch(n){
	case sizeof(char):	return 1;
	case sizeof(int):	return 4;
	case sizeof(S):		return 24;
	}
	return 0;
}

int
main(void)
{
	char buf[200];
	int i, k, m1 = -1, n = 3;
	S s[5];
	char vla[n];
	volatile int one = 1;
	unsigned long long big;

	setvbuf(stdout, 0, _IONBF, 0);
	ck("1a sizeof(sizeof x) is sizeof(size_t)", sizeof(sizeof(int)) == sizeof(size_t));
	ck("1b also of a VLA", sizeof(sizeof vla) == sizeof(size_t) && sizeof vla == 3);
	ck("1c and _Alignof", sizeof(_Alignof(int)) == sizeof(size_t));
	ck("1d and of an offsetof", sizeof(offsetof(struct withenum, i)) == sizeof(size_t));

	ck("2a sizeof(T) * (n - 1) + size, n == 0",
		sizeof(S) * (one - 2) + 40 == (size_t)16);
	big = sizeof(S) * (size_t)-1;
	ck("2b the product keeps all of size_t", big == (unsigned long long)(size_t)-24);
	ck("2c -sizeof(T) in an initialiser", ssz == (size_t)-24);
	ck("2d ~sizeof", ~sizeof(char) == (size_t)-2);
	ck("2e (int)-1 < sizeof is false", !(m1 < sizeof(S)));
	ck("2f sizeof(a)/sizeof(a[0]) with an int", (int)(sizeof s/sizeof s[0]) == 5);
	k = 0;
	for(i = 0; i < sizeof s/sizeof s[0]; i++)
		k += i;
	ck("2g a loop over it", k == 10);
	k = sizeof s;
	k -= sizeof(S);
	k /= sizeof(S);
	ck("2h int op= sizeof", k == 4);
	k = -48;
	k += sizeof(S);
	ck("2i and with a negative int", k == -24);
	ck("2j a shift by it", 1 << sizeof(int) == 16);
	ck("2k pointer - sizeof", (char*)&s[1] - sizeof(S) == (char*)&s[0]);

	ck("3a an enum of it is an int", sizeof(Esize) == sizeof(int));
	ck("3b and its neighbours", Esize == 24 && Enext == 25 && Eneg < 0);
	ck("3c signed", m1 < Enext);
	ck("3d an enum type", sizeof(enum E2) == sizeof(int) && sizeof(struct withenum) == 8);
	ck("3e also from a long long", sizeof(Eshift) == sizeof(int) && Eshift == 8);

	/* the format is a variable: gcc checks a literal */
	{
		char *f = "%d %u %d %s";
		sprintf(buf, f, sizeof(S), sizeof(int), 77, "end");
	}
	ck("4a %d of a sizeof, and what follows it", strcmp(buf, "24 4 77 end") == 0);
	snprintf(buf, sizeof buf, "%zu %zd %d %s", sizeof(S), sizeof(int), 77, "end");
	ck("4b %zu", strcmp(buf, "24 4 77 end") == 0);
	memset(buf, 0xFF, sizeof buf);
	second(buf, (size_t)-1, 7);
	snprintf(buf, sizeof buf, "%d %d %d %d %d %zu", 1, 2, 3, 4, 5, sizeof(S));
	ck("4c %zu, late in the list", strcmp(buf, "1 2 3 4 5 24") == 0);
	ck("4d va_arg(int)", ints(3, (int)sizeof(S), 11, (int)sizeof(int)) == 241104);
	if(sizeof(void*) == 4 || sizeof(S) == 24)
		ck("4e no prototype", kr((int)sizeof(S), 11, (int)sizeof(int)) == 241104);
	ck("4f a size_t parameter", second(buf, sizeof(S), 7) == 24);
	ck("4g a conditional", second(buf, one ? sizeof(S) : 0, 7) == 24);

	ck("5a switch on a size_t", sw(sizeof(S)) == 24 && sw(4) == 4 && sw(5) == 0);
	ck("5b switch on an int", swi(sizeof(S)) == 24 && swi(1) == 1 && swi(-1) == 0);

	ck("6a initialisers", sint == 24 && sshort == 24 && sdbl == 24.0);
	ck("6b array bounds", sizeof pad == 40 && sizeof neg == 3);
	ck("6c a bit field", sizeof(struct bits) == 4);
	ck("6d to a double", (double)sizeof(S) * one == 24.0);

	printf("sizeof-test: %d failures\n", fails);
	return fails;
}
