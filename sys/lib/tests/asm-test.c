/*
 * asm-test.c -- GNU's asm statement with operands, on amd64 and 386.
 *
 *	pcc -o asm-test asm-test.c && ./asm-test
 *
 * kencc used to skip an asm, and since 0.7 refused one that has an output.
 * Since 0.8 6c and 8c assemble it themselves (cc/gasm.c, cc/x86enc.c).  This
 * asks for the operands: what goes in, what comes out, and that nothing else
 * changes.  The instructions' encoding is asm-xcheck.sh's question.
 * gcc must answer the same: gcc -O2 and gcc -O2 -m32.
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#if !defined(__x86_64__) && !defined(__i386__) && !defined(__386__)
int
main(void)
{
	printf("asm-test: this architecture has no asm statement\n0 failures\n");
	return 0;
}
#else

static int fails;

static void
ck(const char *what, unsigned long long got, unsigned long long want)
{
	if(got == want)
		printf("PASS: %s\n", what);
	else {
		printf("FAIL: %s: %#llx, not %#llx\n", what, got, want);
		fails++;
	}
}

static uint32_t
bswap32(uint32_t x)
{
	uint32_t r;

	__asm__ volatile("bswap %0" : "=r"(r) : "0"(x));
	return r;
}

static inline int
fetchadd(volatile int *p, int n)
{
	__asm__ __volatile__("lock; xaddl %0, %1" : "+r"(n), "+m"(*p) : : "memory", "cc");
	return n;
}

static inline unsigned char
cas(volatile int *p, int old, int set)
{
	unsigned char ok;

	__asm__ volatile("lock;" "cmpxchgl %3, %1;" "sete %0;"
		: "=a"(ok) : "m"(*p), "a"(old), "r"(set) : "memory");
	return ok;
}

struct pt { char c; short s; int i; unsigned char b[4]; };

static struct pt gpt;
static int counter;

static int
next(void)
{
	return ++counter;
}

int
asmcallee(int x)
{
	return x*3;
}

static int
bigfun(int a, int b, int c, int d, int e)
{
	int i, s, t;

	/* variables that live in registers around the asm */
	s = 0;
	for(i = 0; i < 10; i++) {
		asm("leal (%1,%2,2), %0" : "=r"(t) : "r"((intptr_t)a), "r"((intptr_t)b));
		s += t + c*i + d - e;
	}
	return s;
}

static long
strlenasm(const char *s)
{
	long n;
	const char *e = s;

	asm volatile("cld\n\trepne scasb" : "+D"(e), "=c"(n) : "1"(-1L), "a"(0) : "cc", "memory");
	return ~n - 1;
}

static double
dsqrt(double x)
{
	double r;

	asm("sqrtsd %1, %0" : "=x"(r) : "x"(x));
	return r;
}

int
main(void)
{
	unsigned a, b, c, d;
	int i, j, n, arr[4];
	unsigned lo, hi;
	unsigned long long q;
	unsigned char uc;
	signed char sc;
	unsigned short us;
	short ss;
	volatile int v;
	char vendor[13], buf[16], src[16];
	double x, y;
	float f, g;
	void *p;
	size_t w, z;

	setvbuf(stdout, 0, _IOLBF, 0);

	ck("1a =r and a matching input", bswap32(0x12345678), 0x78563412);
	ck("1b the same of an expression", bswap32(bswap32(0x01020304) + 1), 0x02020304);
	i = 41;
	asm("incl %0" : "+r"(i));
	ck("1c +r", i, 42);
	asm("incl %0" : "+m"(i));
	ck("1d +m", i, 43);
	asm("addl %1, %0" : "+rm"(i) : "ri"(7));
	ck("1e +rm and a constant", i, 50);
	asm("" : "=r"(j) : "0"(i));
	ck("1f an empty template", j, 50);
	i = 1; j = 2;
	asm("xchgl %0, %1" : "=r"(i), "=r"(j) : "0"(i), "1"(j));
	ck("1g two of them, exchanged", i*10 + j, 21);
	n = 5;
	asm("movl %[in], %[out]\n\tshll $2, %[out]" : [out]"=&r"(n) : [in]"r"(n) : "cc");
	ck("1h names and an early clobber", n, 20);
	n = 7;
	asm("addl %1, %0" : [acc]"=r"(n) : "r"(3), "[acc]"(n));
	ck("1i a matching constraint by name", n, 10);

	v = 10;
	ck("2a lock xadd", fetchadd(&v, 5), 10);
	ck("2b ... was done", v, 15);
	ck("2c cmpxchg", cas(&v, 15, 99), 1);
	ck("2d ... was done", v, 99);
	ck("2e cmpxchg of another value", cas(&v, 15, 1), 0);
	ck("2f ... was not", v, 99);

	uc = 0x80; sc = 1; us = 0x1234; ss = -2;
	asm("rolb $1, %0" : "+q"(uc));
	ck("3a a byte", uc, 1);
	asm("negb %0" : "+q"(sc));
	ck("3b a signed byte", sc == -1, 1);
	asm("rolw $8, %0" : "+r"(us));
	ck("3c a short", us, 0x3412);
	asm("xchgb %b0, %h0" : "+Q"(us));
	ck("3d %b and %h", us, 0x1234);
	asm("movswl %w1, %k0" : "=r"(n) : "r"(ss));
	ck("3e %w and %k", n == -2, 1);
	gpt.c = 11; gpt.s = 22; gpt.i = 33; memset(gpt.b, 0x44, 4);
	asm("addw $1, %0; addb $1, %1" : "+m"(gpt.s), "+q"(gpt.b[2]));
	ck("3f members", gpt.c == 11 && gpt.s == 23 && gpt.i == 33 && gpt.b[1] == 0x44 && gpt.b[2] == 0x45 && gpt.b[3] == 0x44, 1);

	asm("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
	memcpy(vendor, &b, 4);
	memcpy(vendor+4, &d, 4);
	memcpy(vendor+8, &c, 4);
	vendor[12] = 0;
	for(i = 0; i < 12; i++)
		if(vendor[i] < ' ' || vendor[i] > '~')
			break;
	ck("4a cpuid has a name", i, 12);
	asm("mull %3" : "=a"(lo), "=d"(hi) : "0"(0x80000001U), "rm"(6U) : "cc");
	ck("4b mull, two outputs", lo == 6 && hi == 3, 1);
	asm("divl %4" : "=a"(lo), "=d"(hi) : "0"(7U), "1"(1U), "r"(16U) : "cc");
	ck("4c divl", lo == 0x10000000 && hi == 7, 1);
#ifdef __x86_64__
	asm("rdtsc" : "=a"(lo), "=d"(hi));
	q = (unsigned long long)hi<<32 | lo;
	asm("bswapq %q0" : "=r"(q) : "0"(0x0102030405060708ULL));
#else
	asm("rdtsc" : "=A"(q));
	asm("bswap %%eax; bswap %%edx; xchgl %%eax, %%edx" : "+A"(q) : : "cc");
	asm("" : "=A"(q) : "0"(0x0807060504030201ULL));
#endif
	ck("4d 64 bits", q, 0x0807060504030201ULL);

	memset(buf, 0, sizeof buf);
	strcpy(src, "hello, world");
	p = buf;
	{
		void *s = src;
		size_t cnt = 13;

		asm volatile("rep movsb" : "+D"(p), "+S"(s), "+c"(cnt) : : "memory");
		ck("5a rep movsb", strcmp(buf, "hello, world") == 0 && cnt == 0 && (char*)p == buf+13 && (char*)s == src+13, 1);
	}
	ck("5b repne scasb", strlenasm("abcdefg"), 7);
	for(i = 0; i < 4; i++)
		arr[i] = i+1;
	asm("movl 8+%1, %0" : "=r"(n) : "m"(arr[0]));
	ck("5c an offset to memory", n, 3);
	asm("addl $100, %0" : "+m"(*(arr+1)));
	ck("5d an array's element", arr[1], 102);
	asm("movl $0, (%0)" : : "r"(arr) : "memory");
	ck("5e an array as an address", arr[0], 0);
	w = 5; z = 0;
	asm("lea 3(%1,%1,4), %0" : "=r"(z) : "r"(w));
	ck("5f lea", z, 28);

	/* a loop, with labels of every kind */
	n = 10; j = 0;
	asm("1:\taddl %1, %0\n\tdecl %1\n\tjnz 1b" : "+r"(j), "+r"(n) : : "cc");
	ck("6a a loop, 1b", j, 55);
	asm("testl %1, %1\n\tjz 2f\n\tmovl $1, %0\n\tjmp 3f\n2:\tmovl $2, %0\n3:" : "=&r"(j) : "r"(n) : "cc");
	ck("6b 2f and 3f", j, 2);
	n = 3; j = 0;
	asm("# a comment\n.Ltop%=:\n\taddl $2, %0 /* and\n another */\n\tsubl $1, %1; jnz .Ltop%=" : "+r"(j), "+r"(n) : : "cc");
	ck("6c %=", j, 6);

	x = 2.0;
	ck("7a sqrtsd", dsqrt(16.0) == 4.0, 1);
	asm("addsd %1, %0" : "+x"(x) : "x"(0.5));
	ck("7b +x", x == 2.5, 1);
	f = 1.5f;
	asm("mulss %1, %0" : "=x"(g) : "x"(f), "0"(4.0f));
	ck("7c float", g == 6.0f, 1);
	asm("fsqrt" : "=t"(y) : "0"(6.25));
	ck("7d the 387", y == 2.5, 1);
	asm("fsincos" : "=t"(x), "=u"(y) : "0"(0.0));
	ck("7e two from it", x == 1.0 && y == 0.0, 1);
	asm("fpatan" : "=t"(x) : "0"(1.0), "u"(0.0) : "st(1)");
	ck("7f two to it", x == 0.0, 1);
	x = -3.75;
	asm("cvttsd2si %1, %0" : "=r"(n) : "x"(x));
	ck("7g from it to an int", n == -3, 1);

	counter = 0;
	asm("addl %1, %0" : "=r"(n) : "r"(next()), "0"(next()));
	ck("8a operands with calls", n, 3);
	ck("8b ... once", counter, 2);
	ck("8c what is in registers around it", bigfun(1, 2, 3, 4, 5), 175);
	n = 0;
	for(i = 0; i < 5; i++)
		if(i & 1)
			asm("addl %1, %0" : "+r"(n) : "r"(i));
		else
			asm("subl $1, %0" : "+r"(n));
	ck("8d after if and else", n, 1);
	asm volatile("" : : : "memory");
	asm volatile("nop");
	__asm __volatile ("pause");
	{
#ifdef __x86_64__
		register intptr_t r8v asm("r8") = 6;
		register intptr_t r9v __asm__("r9") = 7;
		intptr_t r;

		asm("movq %%r8, %0; imulq %%r9, %0" : "=&r"(r) : "r"(r8v), "r"(r9v));
		ck("8e register variables", r, 42);
#else
		register long r8v asm("esi") = 6;
		register long r9v __asm__("edi") = 7;
		long r;

		asm("movl %%esi, %0; imull %%edi, %0" : "=&a"(r) : "r"(r8v), "r"(r9v));
		ck("8e register variables", r, 42);
#endif
	}
	asm("cmpl %2, %1" : "=@ccb"(i), "+r"(n) : "r"(5));
	ck("8f a flag as output", i, 1);
	asm("cmpl %2, %1" : "=@ccz"(uc) , "+r"(n) : "r"(5));
	ck("8g ... that is not set", uc, 0);
	{
		int (*fn)(int) = asmcallee;

		ck("8h a name of a declaration", fn(4), 12);
	}
	asm("movl $%c1, %0" : "=r"(n) : "i"(sizeof(int)*3));
	ck("8i a constant without $", n, 12);
	asm("add{l %1, %0| %0, %1}" : "+r"(n) : "r"(1));
	ck("8j two dialects", n, 13);

	printf("asm-test: %d failures\n", fails);
	return fails;
}
#endif
