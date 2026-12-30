/*
 * bigdata-test.c -- variables more than 16 MB into the data segment.
 *
 * 7l wrote `MOV R, sym(SB)' as an ADD of the offset's high part and a store.
 * The ADD holds 24 bits, and the linker compared the offset divided by the
 * operand's size: from 16 MB on, everything wider than a byte went to
 * (offset mod 16 MB), with no message. cpfe, EDG's C++ front end, has 17 MB
 * of data and stopped with `bad init of opname_names'.
 *
 * Every access is made twice: with a constant offset, which the linker
 * writes, and through a pointer computed at run time.
 */
#include <stdio.h>
#include <stddef.h>

static int nfail;

static void
check(char *what, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		nfail++;
}

struct set {
	signed char c;
	unsigned char uc;
	short s;
	unsigned short us;
	int i;
	unsigned int ui;
	long long v;
	float f;
	double d;
	char *p;
	char odd[9];
};

/* the distances: below 16 MB, just above, far above */
struct big {
	struct set near;
	char gap1[(16<<20) - 2*sizeof(struct set)];
	struct set edge[3];
	char gap2[3<<20];
	struct set far;
	char gap3[20<<20];
	struct set far2;
};

struct big big;
char *volatile base = (char*)&big;

#define AT(m)	((struct set*)(base + offsetof(struct big, m)))

#define WRITE(m, k) \
	(big.m.c = -1-(k), big.m.uc = 200+(k), big.m.s = -300-(k), \
	big.m.us = 60000+(k), big.m.i = -70000-(k), big.m.ui = 4000000000u+(k), \
	big.m.v = -5000000000ll-(k), big.m.f = 1.5f+(k), big.m.d = -2.25-(k), \
	big.m.p = big.m.odd+1, big.m.odd[7] = 'a'+(k))

#define SAME(x, k) \
	((x).c == -1-(k) && (x).uc == 200+(k) && (x).s == -300-(k) && \
	(x).us == 60000+(k) && (x).i == -70000-(k) && (x).ui == 4000000000u+(k) && \
	(x).v == -5000000000ll-(k) && (x).f == 1.5f+(k) && (x).d == -2.25-(k) && \
	(x).p == (x).odd+1 && (x).odd[7] == 'a'+(k))

int
main(void)
{
	WRITE(near, 0);
	WRITE(edge[0], 1);
	WRITE(edge[1], 2);
	WRITE(edge[2], 3);
	WRITE(far, 4);
	WRITE(far2, 5);

	check("near, written directly", SAME(*AT(near), 0));
	check("16 MB, written directly", SAME(*AT(edge[0]), 1)
		&& SAME(*AT(edge[1]), 2) && SAME(*AT(edge[2]), 3));
	check("19 MB, written directly", SAME(*AT(far), 4));
	check("39 MB, written directly", SAME(*AT(far2), 5));

	check("near, read directly", SAME(big.near, 0));
	check("16 MB, read directly", SAME(big.edge[0], 1)
		&& SAME(big.edge[1], 2) && SAME(big.edge[2], 3));
	check("19 MB, read directly", SAME(big.far, 4));
	check("39 MB, read directly", SAME(big.far2, 5));

	printf("%d failures\n", nfail);
	return nfail;
}
