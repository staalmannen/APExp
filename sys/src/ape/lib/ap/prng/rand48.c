#include <stdlib.h>
#include <stdint.h>
#include <string.h>

/* from musl's prng/: X = aX + c mod 2^48, POSIX gives a and c */
static unsigned short seed[7] = { 0, 0, 0, 0xe66d, 0xdeec, 0x5, 0xb };

static uint64_t
step(unsigned short *xi)
{
	uint64_t a, x;

	x = xi[0] | (uint64_t)xi[1]<<16 | (uint64_t)xi[2]<<32;
	a = seed[3] | (uint64_t)seed[4]<<16 | (uint64_t)seed[5]<<32;
	x = a*x + seed[6];
	xi[0] = x;
	xi[1] = x>>16;
	xi[2] = x>>32;
	return x & 0xffffffffffffULL;
}

double
erand48(unsigned short xi[3])
{
	union {
		uint64_t u;
		double f;
	} x;

	x.u = 0x3ff0000000000000ULL | step(xi)<<4;
	return x.f - 1.0;
}

double
drand48(void)
{
	return erand48(seed);
}

long
nrand48(unsigned short xi[3])
{
	return step(xi) >> 17;
}

long
lrand48(void)
{
	return nrand48(seed);
}

long
jrand48(unsigned short xi[3])
{
	return (int32_t)(step(xi) >> 16);
}

long
mrand48(void)
{
	return jrand48(seed);
}

void
srand48(long s)
{
	seed[0] = 0x330e;
	seed[1] = s;
	seed[2] = s>>16;
	seed[3] = 0xe66d;	/* POSIX: these too, after lcong48() */
	seed[4] = 0xdeec;
	seed[5] = 0x5;
	seed[6] = 0xb;
}

unsigned short *
seed48(unsigned short *s)
{
	static unsigned short old[3];

	memcpy(old, seed, sizeof old);
	memcpy(seed, s, sizeof old);
	seed[3] = 0xe66d;
	seed[4] = 0xdeec;
	seed[5] = 0x5;
	seed[6] = 0xb;
	return old;
}

void
lcong48(unsigned short p[7])
{
	memcpy(seed, p, sizeof seed);
}
