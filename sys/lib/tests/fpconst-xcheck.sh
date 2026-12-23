#!/bin/sh
# fpconst-xcheck.sh -- how floating constants become bits, beside gcc.
#
# ieeedtod (cc/pswt.c, 1c/swt.c, 2c/swt.c) writes a double constant into
# the object file and ieeedtof (all ten linkers' obj.c) turns it into a
# float.  1e-308 used to come out of the first as a NaN, and the second
# called every subnormal float an overflow.  This cuts the real functions
# out of the sources and compares them with the host's own conversion.
#
#	sh fpconst-xcheck.sh		exit status: files that fail
here=$(cd "$(dirname "$0")" && pwd); src=$here/../../src/cmd
t=$(mktemp -d) || exit 9
trap 'rm -rf "$t"' EXIT
cat >"$t/main.c" <<'X'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
typedef struct { int32_t l, h; } Ieee;
static int over;
static void diag(const char *s) { (void)s; over = 1; }
static int fpnegzero(double d) { return d == 0 && signbit(d); }
#define long int	/* 32 bits, as in kencc */
#ifdef TOD
void
#else
long
#endif
#include "fn.c"
#undef long
static long n, bad;
static void one(uint64_t b)
{
	double d; float f; uint32_t w; Ieee e;
	memcpy(&d, &b, 8); n++;
#ifdef TOD
	uint64_t r;
	if(!isfinite(d)) return;
	ieeedtod(&e, d);
	r = (uint64_t)(uint32_t)e.h<<32 | (uint32_t)e.l;
	if(r != b && bad++ < 5) printf("  %a: got %016llx, want %016llx\n", d, (unsigned long long)r, (unsigned long long)b);
#else
	uint32_t r;
	e.h = b>>32; e.l = b; over = 0;
	r = ieeedtof(&e);
	f = d; memcpy(&w, &f, 4);
	if(isnan(d)) w = 0x7fc00000 | (b>>63)<<31;
	if((r != w || over != (isinf(f) && !isinf(d))) && bad++ < 5)
		printf("  %a: got %08x, want %08x, overflow said %d\n", d, r, w, over);
#endif
}
int main(void)
{
	static const double v[] = { 0, 1, 1e-308, 4.9e-324, 2.2250738585072014e-308,
		2.225073858507201e-308, 1e-40, 1.4e-45, 7.1e-46, 7.0064923216240854e-46,
		1.1754943508222875e-38, 1.1754943157898259e-38, 16777217, 16777219,
		3.4028234663852886e38, 3.4028235677973366e38, 3.4028235677973362e38, 5e38, 1e300, 0.1 };
	uint64_t b; int i, k;
	for(i = 0; i < (int)(sizeof v/sizeof v[0]); i++) { memcpy(&b, &v[i], 8); one(b); one(b|1ULL<<63); }
	one(0x7ffULL<<52); one(0xfffULL<<52); one(0x7ff8ULL<<48);
	srand(1);
	for(i = 0; i < 2000000; i++) {
		b = (uint64_t)rand()<<42 ^ (uint64_t)rand()<<21 ^ rand();
		if(i%2) {	/* around the floats, with ties */
			k = 1023-160 + rand()%300;
			b = (b & 0x800fffffffffffffULL) | (uint64_t)k<<52;
			if(i%4 == 1) b = (b & ~0x1fffffffULL) | 0x10000000;
			if(i%8 == 1) b &= ~((1ULL<<(28+rand()%24))-1);
		} else if(i%4 == 0)
			b &= 0x800fffffffffffffULL;	/* subnormal doubles */
		one(b);
	}
	printf("%ld values, %ld wrong\n", n, bad);
	return bad != 0;
}
X
fails=0
for f in "$src"/cc/pswt.c "$src"/1c/swt.c "$src"/2c/swt.c "$src"/[1-9kqv]l/obj.c; do
	case $f in *swt.c) fn=ieeedtod d=-DTOD;; *) fn=ieeedtof d=;; esac
	awk "/^$fn\\(/{p=1} p{print} p&&/^}/{exit}" "$f" >"$t/fn.c"
	printf '%s: ' "${f#$src/}"
	if [ ! -s "$t/fn.c" ]; then echo "no $fn found"; fails=$((fails+1)); continue; fi
	${CC:-cc} -O1 -w $d -o "$t/x" "$t/main.c" -lm && "$t/x" || fails=$((fails+1))
done
echo "$fails file(s) wrong"
exit $fails
