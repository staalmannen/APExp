/*
 * GNU's builtins, <stdckdint.h> and <stdbit.h>.
 *
 * kencc's lexer replaced every __builtin_x(...) by the constant 0:
 * `if(__builtin_expect(x != 0, 1))' was never taken, __builtin_clz(x) was 0,
 * and nothing said so.  cc/builtin.c does them now, or it is an error.
 *
 *	pcc -o builtin-test builtin-test.c && ./builtin-test
 *	gcc -o builtin-test builtin-test.c -lm	(needs gcc 14 for -std=c23's
 *	headers and the g forms; without them, those sections are left out)
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include <stddef.h>
#if !defined(__GNUC__) || __GNUC__ >= 14
#include <stdckdint.h>
#include <stdbit.h>
#define NEW 1
#endif

static int bad;

#define ok(e) do{ if(e) printf("PASS: %s\n", #e); else{ printf("FAIL: %s (line %d)\n", #e, __LINE__); bad++; } }while(0)

/* values that the compiler does not know */
volatile int vi = 0x00f0;
volatile unsigned vu = 0x12345678;
volatile unsigned long long vq = 0x0123456789abcdefULL;
volatile long long vneg = -1;
volatile unsigned char vc = 1;
volatile double vd = 1.5, vz = 0;

/* a program's own bswap32, which must not call itself */
static unsigned
bswap32(unsigned x)
{
	return __builtin_bswap32(x);
}

/* in initializers: constants */
static int k1 = __builtin_popcount(0xff), k2 = __builtin_clz(1), k3 = __builtin_ctzll(1ULL<<40);
static unsigned k4 = __builtin_bswap32(0x11223344);
struct S { char c; int a[4]; struct { short x, y; } in[3]; };
static size_t off = __builtin_offsetof(struct S, in[2].y);
static char sel[__builtin_choose_expr(1, 3, 5)];

static int calls;
static int
once(int x)
{
	calls++;
	return x;
}

static int
sw(int x)
{
	switch(x){
	case 1:
		return 10;
	case 2:
		return 20;
	}
	__builtin_unreachable();
}

/* a op b in type T as gcc defines it, against 128 bits by hand is overkill: */
#define OVF(op, T, a, b, want, res) do{ \
	T r_; int o_ = __builtin_##op##_overflow(a, b, &r_); \
	if(o_ == want && r_ == (T)(res)) printf("PASS: %s %s %s %s\n", #T, #a, #op, #b); \
	else{ printf("FAIL: %s %s %s %s: overflow %d, %lld (line %d)\n", #T, #a, #op, #b, o_, (long long)r_, __LINE__); bad++; } \
}while(0)

int
main(void)
{
	int i, n;
	char buf[32], *p;

	printf("1. expect and the like\n");
	n = 0;
	if(__builtin_expect(vi != 0, 1))
		n = 1;
	ok(n == 1);
	n = 0;
	if(__builtin_expect(vi == 0, 0))
		n = 1;
	ok(n == 0);
	ok(__builtin_expect(once(7), 7) == 7 && calls == 1);
	ok(__builtin_constant_p(3+4) == 1);
	ok(__builtin_constant_p(vi) == 0);
	ok(__builtin_types_compatible_p(int, int) == 1);
	ok(__builtin_types_compatible_p(int, char *) == 0);
	ok(__builtin_types_compatible_p(char *, char *) == 1);
	ok(off == offsetof(struct S, in[2].y));
	ok(__builtin_offsetof(struct S, a) == offsetof(struct S, a));
	ok(sizeof sel == 3);
	ok(sw(2) == 20);

	printf("2. bits\n");
	ok(k1 == 8 && k2 == 31 && k3 == 40 && k4 == 0x44332211);
	ok(__builtin_popcount(vu) == 13);
	ok(__builtin_popcountll(vq) == 32);
	ok(__builtin_popcountll(vneg) == 64);
	ok(__builtin_parity(vu) == 1);
	ok(__builtin_parityll(vq) == 0);
	ok(__builtin_clz(vu) == 3);
	ok(__builtin_clz(vi) == 24);
	ok(__builtin_clzll(vq) == 7);
	ok(__builtin_clzll(vneg) == 0);
	ok(__builtin_ctz(vu) == 3);
	ok(__builtin_ctz(vi) == 4);
	ok(__builtin_ctzll(vq<<32) == 32);
	ok(__builtin_ffs(vi) == 5);
	ok(__builtin_ffs(vi-vi) == 0);
	ok(__builtin_ffsll(vq<<32) == 33);
	ok(__builtin_clrsb(vi) == 23);
	ok(__builtin_clrsbll(vneg) == 63);
	n = 0;
	for(i = 0; i < 32; i++)
		if(__builtin_clz(1u<<i) != 31-i || __builtin_ctz(1u<<i) != i || __builtin_ctz(~0u<<i) != i)
			n++;
	for(i = 0; i < 64; i++)
		if(__builtin_clzll(1ull<<i) != 63-i || __builtin_ctzll(1ull<<i) != i || __builtin_ffsll(1ull<<i) != i+1)
			n++;
	ok(n == 0);
	ok(__builtin_bswap16(vu) == 0x7856);
	ok(__builtin_bswap32(vu) == 0x78563412);
	ok(__builtin_bswap64(vq) == 0xefcdab8967452301ULL);
	ok(bswap32(vu) == 0x78563412);

	printf("3. overflow\n");
	OVF(add, int, INT_MAX-(vi-vi), 1, 1, INT_MIN);
	OVF(add, int, vi, 1, 0, 0xf1);
	OVF(sub, int, INT_MIN+(vi-vi), 1, 1, INT_MAX);
	OVF(sub, unsigned, vi, 0xf1, 1, UINT_MAX);
	OVF(sub, int, vi, 0xf1, 0, -1);
	OVF(mul, int, 65536, vi<<8, 1, 0xf0000000);
	OVF(mul, int, -vi, vi, 0, -57600);
	OVF(mul, long long, vi, 1000, 0, 240000);
	OVF(add, unsigned char, vi, 0xf, 0, 0xff);
	OVF(add, unsigned char, vi, 0x10, 1, 0);
	OVF(add, signed char, -vi, 0, 1, 0x10);
	OVF(add, unsigned, vneg, 1u, 0, 0);
	OVF(add, unsigned, vneg, 0, 1, UINT_MAX);
	OVF(add, unsigned long long, vneg, vq, 0, vq-1);
	OVF(add, unsigned long long, ULLONG_MAX, (unsigned)vi, 1, 0xef);
	OVF(add, long long, ULLONG_MAX, vneg, 1, -2);
	OVF(add, long long, LLONG_MAX, vneg, 0, LLONG_MAX-1);
	OVF(sub, long long, 0, LLONG_MIN+(vi-vi), 1, LLONG_MIN);
	OVF(sub, long long, vneg, LLONG_MIN, 0, LLONG_MAX);
	OVF(sub, long long, vneg, LLONG_MAX, 0, LLONG_MIN);
	OVF(mul, long long, vq, 0x70, 0, vq*0x70);
	OVF(mul, long long, vq, 0x71, 1, vq*0x71);
	OVF(mul, unsigned long long, vq, 0xe1, 0, vq*0xe1);
	OVF(mul, unsigned long long, vq, 0xe2, 1, vq*0xe2);
	OVF(mul, unsigned long long, 0xffffffffULL+vc, 0xffffffffULL, 0, 0xffffffff00000000ULL);
	OVF(mul, unsigned long long, 0xffffffffULL+vc, 0x100000000ULL, 1, 0);
	OVF(mul, long long, LLONG_MIN, vneg, 1, LLONG_MIN);
	OVF(mul, long long, LLONG_MIN, vc, 0, LLONG_MIN);
	OVF(mul, unsigned long long, vneg, vneg, 0, 1);
	{
		unsigned long long ur; long long lr; int ir; unsigned r;

		ok(__builtin_umulll_overflow(vq, 0xe2, &ur) == 1);
		ok(__builtin_smulll_overflow(vq, 2, &lr) == 0 && lr == (long long)vq*2);
		ok(__builtin_sadd_overflow(INT_MAX, vi, &ir) == 1 && ir == INT_MIN+0xef);
		ok(__builtin_usub_overflow(vi, vi, &r) == 0 && r == 0);
		ok(__builtin_uadd_overflow(vneg, vi, &r) == 1 && r == 0xef);
	}
	calls = 0;
	ok(__builtin_add_overflow(once(2), once(3), &i) == 0 && i == 5 && calls == 2);

	printf("4. floating point\n");
	ok(__builtin_isnan(vz/vz) && !__builtin_isnan(vd));
	ok(__builtin_isinf(vd/vz) && !__builtin_isinf(vd));
	ok(__builtin_isfinite(vd) && !__builtin_isfinite(vd/vz) && !__builtin_isfinite(vz/vz));
	ok(__builtin_signbit(-vz) && !__builtin_signbit(vz));
	ok(__builtin_inf() == vd/vz && -__builtin_inff() == (float)(-vd/vz));
	ok(__builtin_huge_val() == vd/vz);
	ok(__builtin_nan("") != __builtin_nan("") && __builtin_nanf("") != 0);
	ok(__builtin_fabs(-vd) == 1.5);
	ok(__builtin_sqrt(vd*vd) == 1.5);
	ok(__builtin_isgreater(vd, vz) && !__builtin_isless(vd, vz) && !__builtin_isgreater(vz/vz, vd));

	printf("5. the library's functions\n");
	ok(__builtin_strlen("four") == 4);
	__builtin_memset(buf, 'x', sizeof buf);
	ok(buf[31] == 'x');
	p = __builtin_memcpy(buf, "hello", 6);
	ok(p == buf && __builtin_strcmp(buf, "hello") == 0);
	__builtin_memmove(buf+1, buf, 6);
	ok(memcmp(buf, "hhello", 7) == 0);
	p = __builtin_strchr(buf, 'l');
	ok(p == buf+3);
	p = __builtin_alloca(64);
	memset(p, 'a', 64);
	ok(p[63] == 'a' && ((size_t)p&7) == 0);
	ok(__builtin_assume_aligned(p, 8) == p);
	__builtin_prefetch(p);
	ok(__builtin_object_size(p, 0) != 1);

#ifdef NEW
	printf("6. <stdckdint.h> and <stdbit.h>\n");
	{
		int r; unsigned char uc;

		ok(ckd_add(&r, INT_MAX, vi) && !ckd_add(&r, 1, vi) && r == 0xf1);
		ok(ckd_sub(&uc, 0, vc) && uc == 255);
		ok(ckd_mul(&uc, 16, vi) && uc == 0);
	}
	ok(stdc_leading_zeros(vc) == 7);
	ok(stdc_leading_zeros_uc(0) == 8);
	ok(stdc_leading_zeros_ui(0) == 32);
	ok(stdc_leading_ones_uc(0xe0) == 3);
	ok(stdc_leading_ones_us(0xffff) == 16);
	ok(stdc_trailing_zeros_uc(0) == 8);
	ok(stdc_trailing_zeros_ull(vq<<40) == 40);
	ok(stdc_trailing_ones_ui(0xff) == 8);
	ok(stdc_count_ones_us(0xffff) == 16);
	ok(stdc_count_zeros_uc(1) == 7);
	ok(stdc_has_single_bit_ui(64) && !stdc_has_single_bit_ui(65) && !stdc_has_single_bit_ui(0));
	ok(stdc_first_leading_one_uc(0x40) == 2);
	ok(stdc_first_leading_zero_uc(0xff) == 0);
	ok(stdc_first_trailing_one_ui(vi) == 5);
	ok(stdc_first_trailing_zero_ui(7) == 4);
	ok(stdc_bit_width_ui(vi) == 8 && stdc_bit_width_ui(0) == 0);
	ok(stdc_bit_floor_ui(vi) == 128 && stdc_bit_floor_ui(0) == 0);
	ok(stdc_bit_ceil_ui(vi) == 256 && stdc_bit_ceil_ui(0) == 1 && stdc_bit_ceil_ull(1ULL<<63) == 1ULL<<63);
#endif
	printf("builtin-test: %d failures\n", bad);
	return bad;
}
