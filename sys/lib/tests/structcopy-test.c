/*
 * structcopy-test.c -- copy structures of 1 to 80 bytes: by assignment, as
 * an argument and as a result, with what is beside them left alone.
 *
 * With -J a structure of chars is as large as its chars. 7c copied the bytes
 * after the last long and then took the longs from the wrong place, so one
 * of 6 bytes kept its old first two; 5c, 9c, kc, qc and vc did not copy those
 * bytes at all.
 *
 *	pcc -o structcopy-test structcopy-test.c && ./structcopy-test
 */
#include <stdio.h>
#include <string.h>

static int fails;

static void
look(char *how, int n, char *b, int changed)
{
	int i, want;

	for(i = 0; i < 3*n; i++) {
		want = 0x55;
		if(i >= n && i < 2*n)
			want = i-n+1;
		if(i-n == changed)
			want ^= 1;
		if(b[i] != want) {
			printf("FAIL  %s of %d bytes: byte %d is %d, want %d\n", how, n, i-n, b[i], want);
			fails++;
			return;
		}
	}
}

#define	T(n) \
struct T##n { char c[n]; }; \
static struct T##n a##n[3]; \
static struct T##n g##n(struct T##n x, int k){ struct T##n y; y = x; y.c[k] ^= 1; return y; } \
static void t##n(void) \
{ \
	struct T##n l[3], *p = &l[1]; \
	int i; \
	memset(l, 0x55, sizeof l); \
	for(i = 0; i < n; i++) \
		a##n[1].c[i] = i+1; \
	*p = a##n[1]; \
	look("a copy", n, (char*)l, -1000); \
	*p = g##n(a##n[1], n/2); \
	look("a call", n, (char*)l, n/2); \
}
#define	T8(a,b,c,d,e,f,g,h)	T(a) T(b) T(c) T(d) T(e) T(f) T(g) T(h)
#define	C8(a,b,c,d,e,f,g,h)	t##a(); t##b(); t##c(); t##d(); t##e(); t##f(); t##g(); t##h();
#define	ALL(X) \
	X(1,2,3,4,5,6,7,8) X(9,10,11,12,13,14,15,16) \
	X(17,18,19,20,21,22,23,24) X(25,26,27,28,29,30,31,32) \
	X(33,34,35,36,37,38,39,40) X(41,42,43,44,45,46,47,48) \
	X(49,50,51,52,53,54,55,56) X(57,58,59,60,61,62,63,64) \
	X(65,66,67,68,69,70,71,72) X(73,74,75,76,77,78,79,80)

ALL(T8)

int
main(void)
{
	ALL(C8)
	if(fails == 0)
		printf("PASS  structures of 1 to 80 bytes\n");
	printf("structcopy-test: %d failure(s)\n", fails);
	return fails;
}
