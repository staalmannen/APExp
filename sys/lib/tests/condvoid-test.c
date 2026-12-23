/*
 * condvoid-test.c -- two kencc front-end rules that Xaw's sources found,
 * both COMPILE errors on correct C, so the first result is whether this file
 * compiles at all; the PASS lines then check that what compiled is right.
 *
 *	pcc -o condvoid-test condvoid-test.c && ./condvoid-test
 *
 * Correct on gcc too, and checked there first:
 *	gcc -std=c99 -Wall -o condvoid-test condvoid-test.c && ./condvoid-test
 *
 * 1. `c ? (void *)a : (char *)b' IS A `void *'.  C99 6.5.15p6: one arm a
 *    pointer to void and the other a pointer to an object type gives a
 *    pointer to void.  Xaw's `Private.h:35' is
 *
 *	#define XawStackAlloc(size, stk_buffer) \
 *	((size) <= sizeof(stk_buffer) ? (XtPointer)(stk_buffer) \
 *	 : XtMalloc((Cardinal)(size)))
 *
 *    and `TextAction.c:2001' assigns that to an `XawTextPosition *':
 *    `incompatible types: "IND LONG" and "IND CHAR" for op "AS"'.
 *    `cc/com.c's OCOND asked `sametype()' first, which calls void * and
 *    char * the same and took the RIGHT arm's type -- so only the
 *    void-first order failed, which is why it went unseen.
 *
 * 2. A DECLARED `visible' or `hidden' IS A NAME.  `cc/lex.c' swallows the
 *    unprefixed GNU visibility attributes unless the previous token marks
 *    a declarator position -- but that previous token is tracked only for
 *    identifiers and keywords, never punctuation, so after `return', `if',
 *    `(' and every operator the swallow fired.  Xaw's `Text.c' has
 *    `Boolean visible;' then `if ((visible = ...))' and
 *    `return (visible);':  `syntax error, last name: visible'.  A name with
 *    a declaration in scope is never an attribute now.
 *    *Not tested*: `visible int g;' at file scope after a function -- the
 *    recorded limit of the same predicate, `docs/notes/kencc.md'.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;

static void
check(int ok, char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		fails++;
}

static char *
heapchars(int n)
{
	return malloc(n);
}

/* section 1: the void-first arm, the Xaw shape, both ways round */
static long *
stackalloc(int n, char *buf, int bufsize)
{
	long *p;

	p = (n <= bufsize ? (void *)buf : heapchars(n));
	return p;
}

static long *
stackalloc2(int n, char *buf, int bufsize)
{
	long *p;

	p = (n > bufsize ? heapchars(n) : (void *)buf);
	return p;
}

/* section 2: `visible' and `hidden' as ordinary names, in expressions */
struct item {
	int hidden;
	int visible;
};

static int
isvisible(int pos, int lo, int hi)
{
	int visible;

	if((visible = (pos >= lo && pos < hi)) != 0)
		return visible + 1;
	return visible;
}

static int
count(struct item *it, int n)
{
	int hidden, i;

	hidden = 0;
	for(i = 0; i < n; i++)
		hidden += !it[i].visible;
	return -hidden + 2 * hidden;
}

int
main(void)
{
	char buf[64];
	long *p;
	struct item it[3] = { { 0, 1 }, { 1, 0 }, { 1, 0 } };

	p = stackalloc(16, buf, sizeof buf);
	check((char *)p == buf, "1a: a small request takes the stack buffer (void * arm first)");
	p = stackalloc(4096, buf, sizeof buf);
	check(p != NULL && (char *)p != buf, "1b: a large request takes the heap");
	if(p != NULL && (char *)p != buf){
		p[511] = 42;
		check(p[511] == 42, "1c: the heap block is usable as long[]");
		free(p);
	}
	p = stackalloc2(16, buf, sizeof buf);
	check((char *)p == buf, "1d: the same, void * arm second");

	check(isvisible(5, 0, 10) == 2, "2a: `visible' assigned in an if, then returned");
	check(isvisible(50, 0, 10) == 0, "2b: and the other way");
	check(count(it, 3) == 2, "2c: `hidden' as a local in arithmetic, `visible' as a member");

	printf("%d failure(s)\n", fails);
	return fails;
}
