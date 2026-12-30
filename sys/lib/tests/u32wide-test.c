/*
 * u32wide-test.c -- an unsigned int that becomes 64 bits wide has no sign,
 * and no more than 32 bits.
 *
 * WHERE IT CAME FROM.  xz on arm64 wrote files that nothing could read:
 * its range coder adds a 32-bit product to a 64-bit number, and the carry
 * was gone.  7c's peephole pass made MOVWU, which clears the upper half,
 * into MOVW, which extends the sign, when the value was "extended already";
 * and the product was UMULL's, all 64 bits of it.  On other machines these
 * are ordinary checks.
 *
 *	pcc -o u32wide-test u32wide-test.c && ./u32wide-test
 *	gcc -o t u32wide-test.c && ./t
 */
#include <stdio.h>

typedef unsigned int u32;
typedef unsigned long long u64;
typedef unsigned short u16;
typedef unsigned char u8;

struct rc { u64 low; u32 range; };
static int fail;

static void
ok(const char *what, u64 got, u64 want)
{
	if(got == want)
		printf("PASS %s\n", what);
	else {
		printf("FAIL %s: %llx, not %llx\n", what, got, want);
		fail++;
	}
}

/* the range coder's own */
static void
bit1(struct rc *r, u16 *p)
{
	u16 q = *p;
	const u32 b = q * (r->range >> 11);

	r->low += b;
	r->range -= b;
	q -= q >> 5;
	*p = q;
}

static void mul(struct rc *r, u32 q) { u32 b = q * r->range; r->low += b; }
static void add(struct rc *r, u32 q) { u32 b = q + r->range; r->low += b; r->range = b; }
static void sub(struct rc *r, u32 q) { u32 b = r->range - q; r->low += b; r->range = b; }
static void shl(struct rc *r, int n) { u32 b = r->range << n; r->low += b; r->range = b; }
static void not(struct rc *r) { u32 b = ~r->range; r->low += b; r->range = b; }
static void load(struct rc *r, u32 *p) { u32 b = *p, c = b; r->low += b; r->range = c ^ 1; *p = c; }
static u64 square(u32 a) { return a * a; }
static u64 wsquare(u32 a) { return (u64)a * a; }
static u64 idx(u32 a, u32 b) { u32 c = a * b; u64 s = c; return s + c / 2 + (c > 5); }
static long long slow(int a, int b) { int c = a * b; long long s = c; return s + c; }
static u64 bytes(u8 *p) { u8 a = *p, b = a; u64 s = a; s = s << 8 | b; p[1] = b; return s + a; }
static long long shorts(short *p) { short a = *p, b = a; long long s = a; p[1] = b; return s * 2 + b; }

int
main(void)
{
	struct rc r;
	u16 p = 1700;
	u32 w = 0xfffffffeU;
	u8 c[2] = { 0xfe, 0 };
	short h[2] = { -3, 0 };

	r.low = 0x80000001U; r.range = 0xffffffffU;
	bit1(&r, &p);
	ok("the range coder", r.low, 0x1547ff95dULL);
	ok("and its range", r.range, 0x2b8006a3);
	r.low = 1; r.range = 0x90000001U;
	mul(&r, 3);
	ok("a product", r.low, 0xb0000004ULL);
	r.low = 1; r.range = 0x70000000U;
	add(&r, 0x20000000U);
	ok("a sum", r.low, 0x90000001ULL);
	r.low = 1; r.range = 1;
	sub(&r, 2);
	ok("a difference", r.low, 0x100000000ULL);
	r.low = 1; r.range = 0xc0000001U;
	shl(&r, 1);
	ok("a shift", r.low, 0x80000003ULL);
	r.low = 1; r.range = 0;
	not(&r);
	ok("a complement", r.low, 0x100000000ULL);
	r.low = 2;
	load(&r, &w);
	ok("a load", r.low, 0x100000000ULL);
	ok("a square is cut off", square(0x10001U), 0x20001ULL);
	ok("a wide one is not", wsquare(0x10001U), 0x100020001ULL);
	ok("a product used twice", idx(0xffffffffU, 2), 0x17ffffffeULL);
	ok("signed", slow(-7, 9) == -126, 1);
	ok("bytes", bytes(c), 0xfefe + 0xfe);
	ok("shorts", shorts(h) == -9, 1);
	printf("%d failure(s)\n", fail);
	return fail;
}
