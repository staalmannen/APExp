/*
 * What cc/builtin.c calls for __builtin_clz() and its family.  The names are
 * those of gcc's libgcc.  No header: the compiler brings the prototypes.
 */
typedef unsigned int u32;
typedef unsigned long long u64;

int
__popcountsi2(u32 v)
{
	v -= v>>1 & 0x55555555;
	v = (v & 0x33333333) + (v>>2 & 0x33333333);
	v = v + (v>>4) & 0x0f0f0f0f;
	return v*0x01010101 >> 24;
}

int
__popcountdi2(u64 v)
{
	return __popcountsi2((u32)v) + __popcountsi2((u32)(v>>32));
}

int
__paritysi2(u32 v)
{
	return __popcountsi2(v) & 1;
}

int
__paritydi2(u64 v)
{
	return __popcountdi2(v) & 1;
}

int
__clzsi2(u32 v)
{
	int n;

	if(v == 0)
		return 32;
	n = 0;
	if(!(v & 0xffff0000)) { n += 16; v <<= 16; }
	if(!(v & 0xff000000)) { n += 8; v <<= 8; }
	if(!(v & 0xf0000000)) { n += 4; v <<= 4; }
	if(!(v & 0xc0000000)) { n += 2; v <<= 2; }
	if(!(v & 0x80000000)) n++;
	return n;
}

int
__clzdi2(u64 v)
{
	if(v>>32)
		return __clzsi2((u32)(v>>32));
	return 32 + __clzsi2((u32)v);
}

int
__ctzsi2(u32 v)
{
	if(v == 0)
		return 32;
	return 31 - __clzsi2(v & -v);
}

int
__ctzdi2(u64 v)
{
	if((u32)v)
		return __ctzsi2((u32)v);
	return 32 + __ctzsi2((u32)(v>>32));
}

int
__ffssi2(u32 v)
{
	return v == 0? 0: __ctzsi2(v) + 1;
}

int
__ffsdi2(u64 v)
{
	return v == 0? 0: __ctzdi2(v) + 1;
}

int
__clrsbsi2(u32 v)
{
	if(v>>31)
		v = ~v;
	return __clzsi2(v) - 1;
}

int
__clrsbdi2(u64 v)
{
	if(v>>63)
		v = ~v;
	return __clzdi2(v) - 1;
}

/* __builtin_clzg(v, zero) of a type of `bits' bits */
int
_clzg(u64 v, int zero, int bits)
{
	return v == 0? zero: __clzdi2(v) - (64-bits);
}

int
_ctzg(u64 v, int zero, int bits)
{
	(void)bits;
	return v == 0? zero: __ctzdi2(v);
}

u32
__bswapsi2(u32 v)
{
	return v>>24 | v>>8&0xff00 | (v&0xff00)<<8 | v<<24;
}

u64
__bswapdi2(u64 v)
{
	return (u64)__bswapsi2((u32)v)<<32 | __bswapsi2((u32)(v>>32));
}

int
_isfin(double d)
{
	return d-d == 0;
}

/* <stdbit.h>: the highest bit alone; and the power of 2 that is not below v */
u64
__stdc_bit_floor(u64 v)
{
	return v == 0? 0: 1ULL << (63 - __clzdi2(v));
}

u64
__stdc_bit_ceil(u64 v)
{
	if(v <= 1)
		return 1;
	v = __clzdi2(v-1);
	return v == 0? 0: 1ULL << (64 - v);
}
