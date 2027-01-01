/*
 * memorder-test.c -- do loads and stores stay in the order that matters?
 *
 *	pcc -o memorder-test memorder-test.c && ./memorder-test
 *
 * 7c fills the slot after a load by changing the next two instructions about,
 * if one does not need the other (7c/peep.c, independent()).  It took
 *	b.i[1] = p[1]; return b.j;
 * for two that have nothing to do with each other, since their offsets are 4
 * apart and the store is 4 wide, and it never compared two stores:
 *	*q = *x; *s = k;
 * left *x in *q where q and s are the same.  ocaml found it on arm64: every
 * Int64 had lost its upper half, because caml_Int64_val() is such a union.
 *
 * And an address and a number of more than 32 bits, in an expression and in
 * data: jc refused clisp's tagged pointers.
 */
#include <stdio.h>

typedef long long vlong;
typedef unsigned long long uvlong;

int failures;

void
ok(char *name, int good)
{
	printf("  %s %s\n", good? "PASS": "FAIL", name);
	if(!good)
		failures++;
}

vlong rd4(int *p){ union { int i[2]; vlong j; } b; b.i[0]=p[0]; b.i[1]=p[1]; return b.j; }
vlong rd2(short *p){ union { short i[4]; vlong j; } b; b.i[0]=p[0]; b.i[1]=p[1]; b.i[2]=p[2]; b.i[3]=p[3]; return b.j; }
void wr4(int *p, vlong x){ union { int i[2]; vlong j; } b; b.j=x; p[0]=b.i[0]; p[1]=b.i[1]; }
double rdd(int *p){ union { int i[2]; double j; } b; b.i[0]=p[0]; b.i[1]=p[1]; return b.j; }
int lo(vlong *p, int k){ union { int i[2]; vlong j; } b; b.i[1]=k; b.j=*p; b.i[1]=k; return b.i[0]; }

void ss(int *x, int *q, int *s, int k){ *q = *x; *s = k; }
void sz(int *x, int *q, int *s){ *q = *x; *s = 0; }
int sl(int *x, int *q, int *s){ *q = *x; return *s; }
int ls(int *x, int *q, int *s){ int a; a = *x + 1; *q = a; a = *s; *q = 5; return a; }
void sb(int *x, int *q, char *s){ *q = *x; s[3] = 1; }
int inc(int *x, int *q, int *s){ *q = *x; return *s++ + *s; }
int idx(int *x, int *q, int *s, vlong i){ *q = *x; return s[i]; }

struct big { int a[100]; } big;
void *tag(int i){ return (char*)&big.a[i] + ((uvlong)1<<48); }
void *tag5(void){ return (char*)&big.a[5] + ((uvlong)3<<48); }
int istag5(void *p){ return p == (void*)((char*)&big.a[5] + ((uvlong)3<<48)); }

int
main(void)
{
	union { int i[2]; short s[4]; vlong j; double d; } u;
	int x, v, w[4];

	u.j = 0x123456789abcdef0LL;
	ok("two halves, read whole", rd4(u.i) == u.j);
	ok("four quarters, read whole", rd2(u.s) == u.j);
	ok("whole, read by halves", (wr4(w, u.j), rd4(w) == u.j));
	ok("the low half", lo(&u.j, 7) == u.i[0]);
	u.d = 3.25;
	ok("two halves of a double", rdd(u.i) == 3.25);

	x = 1;
	v = 9; ss(&x, &v, &v, 2); ok("two stores to one place", v == 2);
	v = 9; sz(&x, &v, &v); ok("the second one of 0", v == 0);
	v = 9; ok("a store and a load", sl(&x, &v, &v) == 1);
	v = 9; ok("a load and a store", ls(&x, &v, &v) == 2 && v == 5);
	v = 0; sb(&x, &v, (char*)&v); ok("a byte in a word", v == 0x01000001);
	w[0] = 10; w[1] = 20; ok("through s++", inc(&x, &w[1], w) == 11);
	w[2] = 9; ok("by an index", idx(&x, &w[2], w, 2) == 1);

	if(sizeof(void*) == 8){
		ok("&a[i] and a tag", (uvlong)tag(3) == (uvlong)&big.a[3] + ((uvlong)1<<48));
		ok("&a[5] and a tag", (uvlong)tag5() == (uvlong)&big.a[5] + ((uvlong)3<<48));
		ok("a comparison with one", istag5(tag5()) && !istag5(tag(5)));
#ifdef __APEXP__
		{
			static uvlong t[2] = {
				(uvlong)&big.a[7] + ((uvlong)2<<48), (uvlong)&big };

			ok("one in data", t[0] == (uvlong)&big.a[7] + ((uvlong)2<<48)
				&& t[1] == (uvlong)&big);
		}
#endif
	}
	printf("memorder-test: %d failure(s)\n", failures);
	return failures;
}
