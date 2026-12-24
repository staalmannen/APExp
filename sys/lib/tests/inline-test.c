/*
 * inline-test.c -- kencc's inline expansion (cc/inl.c), case by case.
 *
 *	cd sys/lib/tests && pcc -o inline-test inline-test.c && ./inline-test
 *
 * Prints PASS/FAIL per case and exits with the number of failures.
 * Correct on gcc too (`gcc -O0 -Wall inline-test.c'), which is the
 * control: every case asserts a C rule, not kencc behaviour.
 *
 * WHERE IT CAME FROM.  David Arroyo posted a 3-patch series adding
 * inline expansion to kencc on the 9front list; imported into APExp
 * with his authorship, it compiled small cases correctly and broke
 * 299 of php's 581 translation units.  The cases below are the bugs
 * that run turned up, each one numbered so a failure names it:
 *
 *   3, 4  replaydcl() shifted an inlined local by (old - new) instead
 *         of (new - old), putting `int t[4]' at POSITIVE offsets off
 *         SP -- outside the frame, a silent stack overwrite -- and
 *         shifted a name reused in sibling blocks twice.
 *   5     replaydcl() left nested blocks open, so the caller's scope
 *         stack never balanced and a struct defined later at file
 *         scope stopped completing its own typedef (php's
 *         `incomplete union element: op_array').
 *   7, 8  `p += f()' and `(uintptr_t)f()': the inlined `return v'
 *         became `nn = v' with nn typed like p, or retyped by the
 *         cast tcom folds into the call node.
 *   9,10  struct initialisers are tcom'd at PARSE time (isstruct), so
 *         their arguments were type-checked twice and `f->prev' lost
 *         its member.
 *   17    `inline' was a type QUALIFIER, landing on the base type:
 *         `inline char *f()' was never inlined and `inline const' was
 *         an unknown combination that dropped the const.
 *
 * WHAT IT CANNOT SHOW: whether anything was inlined at all.  A stock
 * compiler ignores `inline' and passes every case.  For that, look at
 * the code: `6c -S inline-test.c | grep CALL' should name none of the
 * small helpers below except rec(), vsum() and those reached through
 * fp -- the recursive, variadic and address-taken cases.
 */
#include <stdio.h>
#include <alloca.h>
#include <string.h>
#include <stdarg.h>

typedef unsigned long long uptr;

static int fails;

static void
check(int n, char *what, int ok)
{
	printf("%s %2d %s\n", ok ? "PASS" : "FAIL", n, what);
	if(!ok)
		fails++;
}

/* 1 */
static inline int sq(int x) { return x*x; }

/* 2 */
static inline int
clamp(int v, int lo, int hi)
{
	if(v < lo)
		return lo;
	if(v > hi)
		return hi;
	return v;
}

/* 3: a local array, written through, in a caller with its own */
static inline int
arrsum(int a)
{
	int t[4], i, s;

	for(i = 0; i < 4; i++)
		t[i] = a + i;
	s = 0;
	for(i = 0; i < 4; i++)
		s += t[i];
	return s;
}

/* 4: one name, two sibling blocks, two types */
static inline long
sib(int a)
{
	long r;

	r = 0;
	{
		int x;
		x = a;
		r += x;
	}
	{
		long x;
		x = a * 100L;
		r += x;
	}
	return r;
}

/* 5: nested blocks in an inline, then a struct defined AFTER a caller */
typedef struct Late Late;
static inline int
nest(int a)
{
	int r;

	r = 0;
	while(a > 0){
		if(a & 1){
			int k;
			k = a;
			r += k;
		}
		a--;
	}
	return r;
}
static int callnest(void) { return nest(5); }
struct Late { int a; long b; };
union Lu { Late l; int i; };

/* 6: labels, expanded twice in one function */
static inline int
lab(int x)
{
	if(x < 0)
		goto neg;
	return x;
neg:
	return -x;
}

/* 7, 8: pointer-typed destinations and folded casts */
static inline uptr off(int n) { return (uptr)n * 2; }
static inline void *self(void *p) { return p; }

/* 9, 10: struct return, struct initialisers */
typedef struct { void *ctx; int flags; long v; } Tr;
typedef struct { void *prev; } Fb;
static inline Tr
mk(void *c, int e)
{
	Tr t = { .ctx = c, .flags = e ? 1 : 0 };

	t.v = 77;
	return t;
}
typedef struct { int k; Tr eng; long std; } Eng;
static inline Eng *engof(void *o) { return (Eng*)((char*)o - 8); }

/* 11: arguments evaluated once each (the ORDER is unspecified in C:
   gcc goes right to left, which is how this case's first draft was
   caught asserting it) */
static int order[4], norder;
static int note(int v) { order[norder++] = v; return v; }
static inline int sub2(int a, int b) { return a - b; }

/* 12: a parameter named like the caller's variables */
static inline int swp(int a, int b) { return a*10 + b; }

/* 13: inline calling inline */
static inline int sq2(int x) { return sq(x) + sq(x+1); }

/* 14: recursion still works, through the emitted copy */
static inline int rec(int n) { return n <= 1 ? 1 : n * rec(n-1); }

/* 15: address taken */
static int (*fp)(int) = sq;

/* 16: variadic stays a call */
static inline int
vsum(int n, ...)
{
	va_list ap;
	int s;

	va_start(ap, n);
	s = 0;
	while(n-- > 0)
		s += va_arg(ap, int);
	va_end(ap);
	return s;
}

/* 17: `inline const char *' -- inlined AND still const */
static inline const char *greet(int i) { return i ? "yes" : "no"; }

/* 18: a static local is one object */
static inline int counter(void) { static int c; return ++c; }

/* 19: conversions on the way out */
static inline double half(int a) { return a / 2.0; }

/* 20: statement-level call with a side effect */
static int bumped;
static inline void bump(int *p) { (*p)++; }

/* 21: in a loop condition */
static inline int more(int *p) { return (*p)-- > 0; }

/* 22-24: space on the stack goes when the function returns, so a function
 * that takes some is not expanded; a VLA in one that is not, beside one that is */
static inline int
stk(int n)
{
	char *p = alloca(n);
	int i, t = 0;

	for(i = 0; i < n; i += 1000)
		p[i] = i/1000;
	for(i = 0; i < n; i += 1000)
		t += p[i];
	return t;
}

static inline int
vsumsq(int n)
{
	int v[n], i, t = 0;

	for(i = 0; i < n; i++)
		v[i] = sq(i);
	for(i = 0; i < n; i++)
		t += v[i];
	return t + sizeof v/sizeof v[0];
}

static inline int bumpa(int *p) { return (*p)++; }
static inline int bumpb(int *p) { return *p += 10; }
static inline int bumpc(int *p) { if(*p > 1<<20) return 0; return 1 + (*p = *p + 100); }
static inline int bumpd1(int *p) { *p += 500; return 1; }
static inline int bumpd(int *p) { return bumpd1(p) ? 1 : 2; }

static int
invla(int n)
{
	int v[n], i;

	for(i = 0; i < n; i++)
		v[i] = sq(i) + vsumsq(3);
	return v[n-1];
}

int
main(void)
{
	int canary[8], i, ok, x, a, b, n;
	char buf[16], *p, *q;
	Fb fb;
	Eng e;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("inline-test: starting\n");

	check(1, "simple expression", sq(7) == 49 && sq(-3) + 1 == 10);
	check(2, "several returns", clamp(-5, 0, 10) == 0 &&
		clamp(50, 0, 10) == 10 && clamp(4, 0, 10) == 4);

	for(i = 0; i < 8; i++)
		canary[i] = 0x5a5a0000 + i;
	x = arrsum(10);
	ok = x == 46;
	for(i = 0; i < 8; i++)
		if(canary[i] != 0x5a5a0000 + i)
			ok = 0;
	check(3, "inlined local array stays in the frame", ok);

	check(4, "one name in two sibling blocks", sib(3) == 303);
	check(5, "nested blocks keep file scope intact",
		callnest() == 9 && sizeof(union Lu) >= sizeof(Late));
	check(6, "labels in two expansions", lab(-4) + lab(5) == 9);

	p = buf;
	p += off(3);
	check(7, "p += f()", p == buf + 6);
	q = buf + 5;
	check(8, "cast of a pointer-returning call",
		(uptr)self(q) == (uptr)(buf + 5) && (uptr)self(buf) <= (uptr)q);

	fb.prev = buf;
	{
		Tr t = mk(fb.prev, 3);
		check(9, "struct return into an initialiser",
			t.ctx == buf && t.flags == 1 && t.v == 77);
	}
	memset(&e, 0, sizeof e);
	e.eng.v = 1234;
	{
		Tr t2 = engof((char*)&e + 8)->eng;
		check(10, "member of a call's result in an initialiser",
			t2.v == 1234);
	}

	norder = 0;
	n = sub2(note(10), note(3));
	check(11, "arguments evaluated once each",
		n == 7 && norder == 2 && order[0] + order[1] == 13);

	a = 1;
	b = 2;
	check(12, "parameter names shadow nothing", swp(b, a) == 21);
	check(13, "inline calling inline", sq2(2) == 13);
	check(14, "recursive inline", rec(5) == 120);
	check(15, "address of an inline", fp(9) == 81);
	check(16, "variadic inline", vsum(3, 1, 2, 3) == 6);
	check(17, "inline const char *",
		strcmp(greet(1), "yes") == 0 && strcmp(greet(0), "no") == 0);
	counter();
	counter();
	check(18, "static local shared across expansions", counter() == 3);
	x = half(7);
	check(19, "double result into an int", x == 3 && half(7) == 3.5);
	bumped = 0;
	bump(&bumped);
	bump(&bumped);
	check(20, "statement-level call", bumped == 2);
	n = 0;
	x = 3;
	while(more(&x))
		n++;
	check(21, "call in a loop condition", n == 3 && x == -1);

	/* and with every kind of thing that a `return' can do */
	n = 0;
	norder = 0;
	bumpa(&n);
	bumpb(&n);
	bumpc(&n);
	(void)bumpc(&n);
	bumpd(&n), bumpd(&n);
	check(25, "effects of a result that is thrown away", n == 1 + 10 + 200 + 1000 && norder == 0);

	n = 0;
	for(x = 0; x < 20000; x++)
		n += stk(10000);
	check(22, "alloca in a loop, 200 MB in all", n == 20000*45);
	check(23, "VLA in an inline function", vsumsq(4) == 18);
	check(24, "inline calls beside a VLA", invla(5) == 24);

	printf("inline-test: %d failure(s)\n", fails);
	return fails;
}
