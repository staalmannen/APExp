/*
 * vla-test: variable-length arrays, and alloca() that is stack.
 *
 *	pcc -o vla-test vla-test.c && ./vla-test
 *	gcc -w -o vla-test vla-test.c && ./vla-test	(the rules are C's)
 *
 * `char a[n]' compiled and had NO STORAGE: the type was made, the hidden
 * variable for its size was declared, and nothing ever set the one or
 * allocated the other. Writing a[0] wrote on the next auto, without a word
 * from the compiler. alloca() was libap's, from the heap: correct, but a
 * program that measures its stack with it (chicken: `C_alloca(0)' against
 * a limit) was told that it had used none, and ran off the end.
 *
 * Section 7 is the one that a wrong frame shows in first: many variables,
 * calls with many arguments and temporaries, before and after SP moves.
 * Section 8 needs the storage back in every turn: 100000 turns of 64K.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <setjmp.h>
#include <alloca.h>

int nfail;

void
ok(int c, char *s)
{
	printf("%s %s\n", c? "PASS": "FAIL", s);
	if(!c)
		nfail++;
}

int	opaque(int x) { return x; }
int	(*vol)(int) = opaque;

void
fill(void *p, int c, int n)
{
	memset(p, c, n);
}

int
all(void *p, int c, int n)
{
	unsigned char *s = p;

	while(n-- > 0)
		if(*s++ != c)
			return 0;
	return 1;
}

int
basic(int n)
{
	int before = 11;
	char a[n];
	int mid = 22;
	int b[n+1];
	int after = 33;

	fill(a, 'a', n);
	fill(b, 'b', sizeof b);
	return before == 11 && mid == 22 && after == 33
		&& all(a, 'a', n) && all(b, 'b', (n+1)*4)
		&& sizeof a == n && sizeof b == (n+1)*sizeof(int);
}

struct big { long long x[5]; };

struct big
structs(int n, struct big in)
{
	struct big v[n], r;
	int i;

	for(i = 0; i < n; i++){
		v[i] = in;
		v[i].x[2] = i;
	}
	r = v[n-1];
	r.x[0] += v[0].x[1];
	return r;
}

int
evalonce(int n)
{
	int k = n;
	char a[k++];

	k += 100;
	return sizeof a == n && k == n+101;
}

int
twod(int n)
{
	int m[n][3], i, j, s;

	for(i = 0; i < n; i++)
		for(j = 0; j < 3; j++)
			m[i][j] = 10*i+j;
	s = 0;
	for(i = 0; i < n; i++)
		s += m[i][2];
	return s == 10*(n*(n-1)/2) + 2*n && sizeof m == n*12 && sizeof m[0] == 12;
}

long long
many(int a, long long b, char *c, double d, int e, int f, long long g)
{
	return a + b + strlen(c) + (long long)d + e + f + g;
}

int
frame(int n, char *s, double d)
{
	int i1 = n+1, i2 = n+2, i3 = n+3;
	long long l1 = 1LL<<40, l2 = 1LL<<41;
	double d1 = d*2, d2 = d*3;
	char *p, *q, *r;

	p = alloca(vol(n));
	fill(p, 'p', n);
	l1 += many(vol(1), l2, s, d1, vol(i1), vol(i2), many(1, 2, "3", 4, 5, 6, vol(7)));
	q = alloca(vol(3*n));
	fill(q, 'q', 3*n);
	{
		short v[vol(n)];

		fill(v, 'v', sizeof v);
		r = memcpy(alloca(strlen(s)+1), s, strlen(s)+1);
		if(!all(v, 'v', 2*n))
			return 0;
	}
	return all(p, 'p', n) && all(q, 'q', 3*n) && strcmp(r, s) == 0
		&& i3 == n+3 && d1 == 2*d && d2 == 3*d
		&& l1 == (1LL<<40) + (1LL<<41) + 1 + strlen(s) + (long long)(2*d) + 2*n+3 + 26
		&& ((unsigned long long)p & 15) == 0 && ((unsigned long long)q & 15) == 0;
}

int
loops(int turns)
{
	int i, j, bad;

	bad = 0;
	for(i = 0; i < turns; i++){
		char a[65536 - vol(i&7)];

		a[0] = i;
		a[sizeof a - 1] = i+1;
		if(i%3 == 0)
			continue;
		if(a[0] != (char)i || a[sizeof a - 1] != (char)(i+1))
			bad++;
	}
	i = 0;
	while(i < turns){
		char b[vol(60000)];

		b[59999] = i++;
		if(i&1)
			continue;
		j = 0;
		do{
			int c[vol(1000)];

			c[999] = j;
			if(c[999] != j)
				bad++;
			if(j == 2)
				break;
		}while(++j < 4);
		if(b[59999] != (char)(i-1))
			bad++;
	}
	return bad == 0;
}

int
va(char *fmt, ...)
{
	va_list ap;
	int n, s;

	va_start(ap, fmt);
	n = va_arg(ap, int);
	{
		int v[n], i;

		s = 0;
		for(i = 0; i < n; i++)
			v[i] = va_arg(ap, int);
		while(--n >= 0)
			s = s*10 + v[n];
	}
	va_end(ap);
	return s;
}

struct ops { char *name; int n; unsigned char u; long long *v; };

int
members(struct ops *o, int big)
{
	int *a = (int*)(big? malloc(1): alloca(sizeof(int) * o->n));
	long long v[o->v[1]];
	char c[o->u + o->n], *d = alloca(strlen(o->name) + 1);

	fill(a, 1, o->n * sizeof(int));
	fill(v, 2, sizeof v);
	fill(c, 3, sizeof c);
	strcpy(d, o->name);
	return all(a, 1, o->n * sizeof(int)) && sizeof v == 8 * o->v[1]
		&& sizeof c == o->u + o->n && all(v, 2, sizeof v) && all(c, 3, sizeof c)
		&& strcmp(d, o->name) == 0;
}

jmp_buf jb;

void
jump(char *p)
{
	p[0] = 'j';
	longjmp(jb, 1);
}

int
jumping(int n)
{
	volatile int k = 5;
	char a[n];

	a[1] = 'x';
	if(setjmp(jb) == 0){
		char b[n*2];

		b[0] = 0;
		k = 6;
		jump(a);
	}
	return a[0] == 'j' && a[1] == 'x' && k == 6;
}

int
recur(int n)
{
	int v[n+1], i, s;

	for(i = 0; i <= n; i++)
		v[i] = n;
	s = n == 0? 0: recur(n-1);
	for(i = 0; i <= n; i++)
		if(v[i] != n)
			return -1000000;
	return s+n;
}

int
sizes(int n)
{
	int k = 3;

	return sizeof(int[n]) == n*sizeof(int) && sizeof(char[n+k]) == n+3;
}

int
typedefs(int n)
{
	typedef short T[n];
	T a, b;

	n = 1;
	fill(a, 1, sizeof a);
	fill(b, 2, sizeof b);
	return sizeof a == 14 && all(a, 1, 14) && all(b, 2, 14);
}

char*
depth(void)
{
	char *p = alloca(vol(1));

	return p;
}

int
isstack(void)
{
	char here, *p = alloca(vol(100));
	char *q = alloca(0);
	long long d = &here - p;

	return d > -10000 && d < 10000 && q <= p + 100;
}

/*
 * Results that wait for another call, in frames of two sizes: on arm64
 * one of them has 8 bytes of padding, and the wait was in the place that
 * remembers the frame.  ls -l died of it.
 */
static long long id(long long x) { return x + vol(0); }
static char *ptr(char *p, int a, int b) { return p + vol(a - b); }
static int len(char *p, int f) { return p[0] + f; }

#define	WAIT(name, extra) \
static int \
name(int n, char *s) \
{ \
	char *p, buf[8]; \
	long long e[extra]; \
	int before, after; \
\
	e[extra-1] = n; \
	buf[0] = 3; \
	before = len(ptr(buf, n, n), 4) + (int)id(id(1) + id(2)*id(3)); \
	p = alloca(n); \
	memset(p, 'x', n); \
	after = len(ptr(buf, n, n), 4) + (int)id(id(1) + id(2)*id(3)); \
	return before == 14 && after == 14 && e[extra-1] == n \
		&& p[n-1] == 'x' && buf[0] == 3 && strcmp(s, "s") == 0; \
}
WAIT(wait1, 1)
WAIT(wait2, 2)

/*
 * The compiler's own variables, made while it generates code: they lay on the
 * place where the function keeps its frame pointer (GNU make's envp was nil)
 * or its old SP. A bit-field of a call's result needs one; _Complex too.
 */
struct flags { int pad; unsigned a:4, b:1, c:3; } fl;
struct flags *getfl(int *n) { ++*n; return &fl; }

int
hidden(int k, char **last)
{
	int n, i, sum;
	char *p;

	n = 0;
	getfl(&n)->b = 1;
	getfl(&n)->c = 5;
	if(last == NULL || strcmp(last[0], "last") != 0 || n != 2)
		return 0;
	p = alloca(k);
	memset(p, 1, k);
	getfl(&n)->a = 9;
	sum = 0;
	for(i = 0; i < 1000; i++) {
		int v[k+i%7];
		memset(v, 0, sizeof v);
		getfl(&n)->a += 1;
		{
			char w[k];
			memset(w, 2, k);
			getfl(&n)->c = i;
			getfl(&n)->b ^= 1;
			sum += w[k-1] + v[k-1];
		}
		getfl(&n)->a++;
	}
	return n == 4003 && sum == 2000 && p[k-1] == 1 && strcmp(last[0], "last") == 0 &&
		fl.a == ((9+2000)&15) && fl.b == 1 && fl.c == (999&7);
}

int
main(void)
{
	struct big b, r;
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	ok(basic(7) && basic(1) && basic(1000), "1 storage of its own, sizeof");
	for(i = 0; i < 5; i++)
		b.x[i] = 100+i;
	r = structs(9, b);
	ok(r.x[0] == 201 && r.x[2] == 8 && r.x[4] == 104, "2 of structs, and one returned");
	ok(evalonce(6), "3 the size is computed once");
	ok(twod(8), "4 int m[n][3]");
	ok(sizes(5), "5 sizeof(int[n])");
	ok(typedefs(7), "6 a typedef of one");
	ok(frame(50, "hello, world", 2.5) && frame(1, "", 1e9), "7 the rest of the frame");
	ok(loops(100000), "8 storage given back in loops");
	ok(va("x", 4, 1, 2, 3, 4) == 4321, "9 in a function of variable arguments");
	ok(jumping(40), "10 longjmp");
	ok(recur(300) == 300*301/2, "11 recursion");
	ok(isstack(), "12 alloca is stack");
	{
		static long long vv[2] = { 1, 6 };
		static struct ops o = { "members", 5, 200, vv };

		ok(members(&o, 0), "13 sizes out of a struct");
	}
	ok(wait1(40, "s") && wait2(40, "s"), "14 results that wait for a call");
	{
		char *l = "last";
		ok(hidden(30, &l), "15 variables that the compiler makes");
	}
	depth();
	printf("%d failures\n", nfail);
	return nfail;
}
