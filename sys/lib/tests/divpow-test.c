#include <stdio.h>
/*
 * Signed division by a constant power of 2, which a compiler does with a
 * shift: against the same division by a variable, for every power.  7c made
 * the (1<<t)-1 it adds in an int, so x/(1LL<<32) and above were wrong on
 * arm64, and x/INT_MIN on arm too.
 */
static int fail;
static volatile int is[] = {0, 1, -1, 2, -2, 3, 7, -7, 8, -8, 100, -100, 65535, -65536, 65537,
	0x3fffffff, 0x40000000, -0x40000000, 0x7fffffff, -0x7fffffff, -0x7fffffff-1};
static volatile long long ls[] = {0, 1, -1, 5, -5, 0x7fffffffLL, 0x80000000LL, -0x80000000LL,
	0xffffffffLL, -0xffffffffLL, 0x100000000LL, -0x100000000LL, 0x123456789abcdLL, -0x123456789abcdLL,
	0x3fffffffffffffffLL, -0x4000000000000000LL, 0x7fffffffffffffffLL, -0x7fffffffffffffffLL,
	-0x7fffffffffffffffLL-1};
static volatile int id;
static volatile long long ld;
#define NI	(int)(sizeof(is)/sizeof(is[0]))
#define NL	(int)(sizeof(ls)/sizeof(ls[0]))

static void
bad(const char *what, int t, int i, long long got, long long want)
{
	if(fail++ < 8)
		printf("FAIL  %s 2^%d, value %d: %lld, not %lld\n", what, t, i, got, want);
}

#define I(t, c)	id = c; for(i = 0; i < NI; i++) { x = is[i]; \
	if(x / (c) != x / id) bad("int /", t, i, x / (c), x / id); \
	if(x % (c) != x % id) bad("int %", t, i, x % (c), x % id); }
#define L(t, c)	ld = c; for(i = 0; i < NL; i++) { y = ls[i]; \
	if(y / (c) != y / ld) bad("long long /", t, i, y / (c), y / ld); \
	if(y % (c) != y % ld) bad("long long %", t, i, y % (c), y % ld); }

int
main(void)
{
	int i, x;
	long long y;

	I(1, 1<<1)
	I(2, 1<<2)
	I(3, 1<<3)
	I(4, 1<<4)
	I(5, 1<<5)
	I(6, 1<<6)
	I(7, 1<<7)
	I(8, 1<<8)
	I(9, 1<<9)
	I(10, 1<<10)
	I(11, 1<<11)
	I(12, 1<<12)
	I(13, 1<<13)
	I(14, 1<<14)
	I(15, 1<<15)
	I(16, 1<<16)
	I(17, 1<<17)
	I(18, 1<<18)
	I(19, 1<<19)
	I(20, 1<<20)
	I(21, 1<<21)
	I(22, 1<<22)
	I(23, 1<<23)
	I(24, 1<<24)
	I(25, 1<<25)
	I(26, 1<<26)
	I(27, 1<<27)
	I(28, 1<<28)
	I(29, 1<<29)
	I(30, 1<<30)
	I(31, -0x7fffffff-1)
	L(1, 1LL<<1)
	L(2, 1LL<<2)
	L(3, 1LL<<3)
	L(4, 1LL<<4)
	L(5, 1LL<<5)
	L(6, 1LL<<6)
	L(7, 1LL<<7)
	L(8, 1LL<<8)
	L(9, 1LL<<9)
	L(10, 1LL<<10)
	L(11, 1LL<<11)
	L(12, 1LL<<12)
	L(13, 1LL<<13)
	L(14, 1LL<<14)
	L(15, 1LL<<15)
	L(16, 1LL<<16)
	L(17, 1LL<<17)
	L(18, 1LL<<18)
	L(19, 1LL<<19)
	L(20, 1LL<<20)
	L(21, 1LL<<21)
	L(22, 1LL<<22)
	L(23, 1LL<<23)
	L(24, 1LL<<24)
	L(25, 1LL<<25)
	L(26, 1LL<<26)
	L(27, 1LL<<27)
	L(28, 1LL<<28)
	L(29, 1LL<<29)
	L(30, 1LL<<30)
	L(31, 1LL<<31)
	L(32, 1LL<<32)
	L(33, 1LL<<33)
	L(34, 1LL<<34)
	L(35, 1LL<<35)
	L(36, 1LL<<36)
	L(37, 1LL<<37)
	L(38, 1LL<<38)
	L(39, 1LL<<39)
	L(40, 1LL<<40)
	L(41, 1LL<<41)
	L(42, 1LL<<42)
	L(43, 1LL<<43)
	L(44, 1LL<<44)
	L(45, 1LL<<45)
	L(46, 1LL<<46)
	L(47, 1LL<<47)
	L(48, 1LL<<48)
	L(49, 1LL<<49)
	L(50, 1LL<<50)
	L(51, 1LL<<51)
	L(52, 1LL<<52)
	L(53, 1LL<<53)
	L(54, 1LL<<54)
	L(55, 1LL<<55)
	L(56, 1LL<<56)
	L(57, 1LL<<57)
	L(58, 1LL<<58)
	L(59, 1LL<<59)
	L(60, 1LL<<60)
	L(61, 1LL<<61)
	L(62, 1LL<<62)
	L(63, -0x7fffffffffffffffLL-1)
	printf("divpow-test: %d failure(s)\n", fail);
	return fail != 0;
}
