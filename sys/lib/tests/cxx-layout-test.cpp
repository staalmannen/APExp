/*
 * cxx-layout-test.cpp -- cpfe and kencc agree about the layout of a class
 *
 *	eccp -o cxx-layout-test cxx-layout-test.cpp && ./cxx-layout-test
 *	g++ -o x cxx-layout-test.cpp && ./x
 *
 * cpfe computes sizeof and offsetof itself and writes numbers into its C;
 * kencc then lays the same struct out by its own rules (cc/dcl.c, swt.c).
 * Nothing compares the two, and a difference is an allocation that is too
 * short or a field read in the wrong place.  Its target description is ours:
 * sys/src/external/edg/kencc_targ.h.  Here cpfe's number meets the distance
 * between two addresses at run time.  Exit status: the number of failures.
 */
#include <stddef.h>
extern "C" int printf(const char *, ...);

static int fails;
static long (*volatile dist)(const volatile void *, const volatile void *);
static long d(const volatile void *a, const volatile void *b) { return (const char *)b - (const char *)a; }

static void check(const char *s, long cpfe, long kencc)
{
	if(cpfe == kencc) { printf("PASS %s: %ld\n", s, cpfe); return; }
	printf("FAIL %s: cpfe %ld, kencc %ld\n", s, cpfe, kencc);
	fails++;
}

#define SIZE(T) do { static T a[2]; check("sizeof " #T, sizeof(T), dist(&a[0], &a[1])); } while(0)
#define OFF(T, m) do { static T a; check(#T "." #m, offsetof(T, m), dist(&a, &a.m)); } while(0)

struct CD { char c; double d; };
struct CV { char c; long long v; };
struct CP { char c; void *p; };
struct CL { char c; long double l; };
struct CS { char c; short s; };
struct CF { char c; float f; };
struct C5 { char c[5]; };
struct In { char c; C5 i; };
struct Dd { char c; CD d; char e; };
struct DC { double d; char c; };
struct VC { long long v; char c; };
struct AD { char c; double d[3]; char e; };
struct WC { char c; wchar_t w; };
struct B1 { unsigned a : 3; unsigned b : 7; char c; };
struct B2 { char c; unsigned a : 5; };
struct B3 { short s; unsigned a : 20; unsigned b : 20; };
struct B4 { unsigned long long a : 40; long long b : 30; char e; };
struct B5 { unsigned a : 4; unsigned : 0; unsigned b : 4; };
struct B6 { int a : 3, : 6, b : 7; char e; };
struct B7 { char c; int : 7; char e; };
struct B8 { char c : 3; };
struct B9 { char a; int : 0; };
struct Ba0 { char c; short a : 5; char e; };
enum E8 { E0, E7 = 7 };
struct B10 { E8 e : 3; unsigned long long l : 40; int i : 3; };
struct Bb0 { char c; char : 0; char e; };
union U1 { char c; double d; };
union U2 { char c[5]; short s; };
struct UU { char c; U1 u; char e; };
struct Vt { virtual int f() { return 1; } char c; };
struct VD { virtual int f() { return 1; } char c; double d; };
struct Ba { int i; char c; };
struct De : Ba { char d; };
struct VB : virtual Ba { char d; };
struct Em { };
struct DE : Em { int i; };
struct PM { char c; int (Vt::*m)(); char e; };
struct PD { char c; int Ba::*m; char e; };

int main()
{
	dist = d;
	SIZE(CD); OFF(CD, d);
	SIZE(CV); OFF(CV, v);
	SIZE(CP); OFF(CP, p);
	SIZE(CL); OFF(CL, l);
	SIZE(CS); OFF(CS, s);
	SIZE(CF); OFF(CF, f);
	SIZE(C5); SIZE(In); OFF(In, i);
	SIZE(Dd); OFF(Dd, d); OFF(Dd, e);
	SIZE(DC); SIZE(VC);
	SIZE(AD); OFF(AD, d); OFF(AD, e);
	SIZE(WC); OFF(WC, w);
	SIZE(B1); OFF(B1, c);
	SIZE(B2); SIZE(B3);
	SIZE(B5); SIZE(B6); OFF(B6, e);
	{
		B10 b;

		b.e = E7; b.l = 0x9876543210ULL; b.i = -3;
		check("an enum in 3 bits", b.e, 7);
		check("40 bits", b.l >> 8, 0x98765432UL);
		check("a signed one", -b.i, 3);
	}
	SIZE(B4); OFF(B4, e); SIZE(B7); OFF(B7, e); SIZE(B8); SIZE(B9);
	SIZE(Ba0); OFF(Ba0, e); SIZE(Bb0); OFF(Bb0, e);
	SIZE(U1); SIZE(U2); SIZE(UU); OFF(UU, u); OFF(UU, e);
	SIZE(Vt); SIZE(VD);
	SIZE(Ba); SIZE(De); SIZE(VB); SIZE(Em); SIZE(DE);
	SIZE(PM); OFF(PM, m); OFF(PM, e);
	SIZE(PD); OFF(PD, m); OFF(PD, e);
	check("sizeof size_t", sizeof(sizeof(int)), sizeof(void *));
	printf("cxx-layout-test: %d failure(s)\n", fails);
	return fails;
}
