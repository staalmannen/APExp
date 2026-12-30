/*
 * What clisp takes from sp80386.d and ari80386.d on a 386 -- files of
 * assembly for GNU's as -- and calls even with NO_ASM and NO_ARI_ASM.
 */
typedef unsigned int uint32;
typedef unsigned long long uint64;

extern uint32 mulu32_high, divu_32_rest;	/* lisparit.d */

void*
getSP(void)
{
	long dummy;

	return &dummy;
}

uint32
mulu32_(uint32 x, uint32 y)
{
	uint64 p;

	p = (uint64)x * y;
	mulu32_high = p >> 32;
	return p;
}

/* xhi < y, so that the quotient has 32 bits */
uint32
divu_6432_3232_(uint32 xhi, uint32 xlo, uint32 y)
{
	uint64 x;
	uint32 q;

	x = (uint64)xhi << 32 | xlo;
	q = x / y;
	divu_32_rest = xlo - q * y;
	return q;
}
