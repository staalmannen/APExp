/*
 * _Atomic, <stdatomic.h>, __atomic_* and __sync_*.
 *
 * kencc dropped the word _Atomic, so x++ was a load, an add and a store; and
 * <stdatomic.h> handed every object that was not a long long to a function for
 * int, so atomic_exchange() of a byte wrote four, and of a pointer on amd64
 * half of it.  JavaScript's Atomics on a Uint8Array went that way (quickts).
 *
 *	pcc -o atomic-test atomic-test.c && ./atomic-test
 *	gcc -o atomic-test atomic-test.c -lpthread
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <stdatomic.h>

static int bad;

#define ok(e) do{ if(e) printf("PASS: %s\n", #e); else{ printf("FAIL: %s (line %d)\n", #e, __LINE__); bad++; } }while(0)

enum { N = 100000, T = 4 };

atomic_int ai;
_Atomic long long aq;
_Atomic(unsigned char) ab[4];
_Atomic short as;
int gi;
unsigned long long gq;
atomic_flag fl = ATOMIC_FLAG_INIT;
int locked;
atomic_int go, seen;

static void*
work(void *v)
{
	int i, old;

	(void)v;
	for(i = 0; i < N; i++){
		ai++;
		aq += 0x100000001LL;
		ab[1]--;
		as ^= 1;
		__sync_fetch_and_add(&gi, 1);
		__atomic_add_fetch(&gq, 3, __ATOMIC_SEQ_CST);
		if(i%16 == 0){
			while(atomic_flag_test_and_set(&fl))
				usleep(0);
			locked++;
			atomic_flag_clear(&fl);
		}
		old = atomic_load(&seen);
		while(!atomic_compare_exchange_weak(&seen, &old, old+1))
			;
	}
	return 0;
}

static void*
waiter(void *v)
{
	(void)v;
	while(!go)		/* read every time round */
		usleep(1000);
	seen = 99;
	return 0;
}

struct two { char *a; int b; };

int
main(void)
{
	pthread_t t[T];
	int i, e, *ip, arr[4];
	unsigned char bytes[8], be;
	unsigned short us;
	_Atomic unsigned char uc;
	_Atomic int x;
	_Atomic unsigned int u;
	_Atomic signed char sc;
	_Atomic(int *) p;
	_Atomic _Bool b;
	_Atomic double d;
	char *s1 = "one", *s2 = "two", *cp;
	_Atomic(char *) acp;
	struct { _Atomic int m; int n; } st, *sp = &st;

	setvbuf(stdout, NULL, _IOLBF, 0);
	alarm(120);

	printf("1. the operators, as on an ordinary int\n");
	x = 5;
	ok(x == 5);
	ok((x = 7) == 7);
	ok(x++ == 7 && x == 8);
	ok(++x == 9);
	ok(x-- == 9 && --x == 7);
	ok((x += 3) == 10);
	ok((x -= 20) == -10);
	ok((x *= -3) == 30);
	ok((x /= 4) == 7);
	ok((x %= 4) == 3);
	ok((x <<= 4) == 48);
	ok((x |= 1) == 49);
	ok((x &= 0x30) == 48);
	ok((x ^= 0xff) == 0xcf);
	x = -16;
	ok((x >>= 2) == -4);
	ok((x /= 3) == -1);
	u = 0x80000000u;
	ok((u >>= 31) == 1);
	u = -8;
	ok((u /= 2) == 0x7ffffffc);
	x = -8;
	ok((x /= 2u) == 0x7ffffffc);
	x = -8;
	ok((x /= 2LL) == -4);
	sc = 127;
	ok(++sc == -128);
	uc = 0;
	ok(--uc == 255 && uc == 255);
	uc = 300;
	ok(uc == 44);
	b = 256;
	ok(b == 1);
	d = 2.5;
	ok(d == 2.5);
	st.n = 1;
	sp->m = 4;
	sp->m++;
	ok(st.m == 5 && st.n == 1);
	p = arr;
	ok(++p == arr+1 && p++ == arr+1 && (p += 2) == arr+4 && --p == arr+3);
	arr[3] = 33;
	ok(*p == 33);
	x = 3;
	ok(x ? x+x == 6 : 0);
	i = 2;
	ok((x += i++) == 5 && i == 3);

	printf("2. <stdatomic.h>\n");
	memset(bytes, 0xaa, sizeof bytes);
	ok(atomic_exchange((_Atomic(unsigned char)*)(bytes+1), 1) == 0xaa);
	ok(bytes[0] == 0xaa && bytes[1] == 1 && bytes[2] == 0xaa && bytes[3] == 0xaa && bytes[4] == 0xaa);
	ok(atomic_fetch_add((_Atomic(unsigned char)*)(bytes+1), 255) == 1 && bytes[1] == 0 && bytes[2] == 0xaa);
	be = 5;
	ok(!atomic_compare_exchange_strong((_Atomic(unsigned char)*)(bytes+1), &be, 9) && be == 0 && bytes[1] == 0);
	ok(atomic_compare_exchange_strong((_Atomic(unsigned char)*)(bytes+1), &be, 9) && bytes[1] == 9 && bytes[2] == 0xaa);
	atomic_init(&acp, s1);
	ok(atomic_exchange(&acp, s2) == s1 && acp == s2);
	cp = s2;
	ok(atomic_compare_exchange_strong(&acp, &cp, s1) && atomic_load(&acp) == s1);
#if !defined(__GNUC__) || defined(__clang__)	/* gcc counts bytes here */
	atomic_store(&p, arr);
	ok(atomic_fetch_add(&p, 2) == arr && atomic_fetch_sub(&p, 1) == arr+2 && p == arr+1);
#endif
	atomic_store(&aq, 0x123456789abLL);
	ok(atomic_load(&aq) == 0x123456789abLL);
	ok(atomic_fetch_or(&aq, 0xf0000000000LL) == 0x123456789abLL && aq == 0xf23456789abLL);
	ok(atomic_fetch_and_explicit(&aq, 0xff, memory_order_relaxed) == 0xf23456789abLL && aq == 0xab);
	ok(atomic_fetch_xor(&aq, 1) == 0xab && aq == 0xaa);
	ok(!atomic_flag_test_and_set(&fl) && atomic_flag_test_and_set(&fl));
	atomic_flag_clear(&fl);
	atomic_thread_fence(memory_order_seq_cst);
	ok(sizeof(atomic_bool) == 1 && sizeof(atomic_char) == 1 && sizeof(_Atomic(long long)) == 8);

	printf("3. __atomic_* and __sync_*\n");
	i = 10;
	ok(__atomic_load_n(&i, __ATOMIC_ACQUIRE) == 10);
	__atomic_store_n(&i, 11, __ATOMIC_RELEASE);
	ok(__atomic_exchange_n(&i, 12, __ATOMIC_ACQ_REL) == 11 && i == 12);
	e = 1;
	ok(!__atomic_compare_exchange_n(&i, &e, 5, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) && e == 12);
	ok(__atomic_compare_exchange_n(&i, &e, 5, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) && i == 5);
	ok(__atomic_fetch_sub(&i, 1, 0) == 5 && __atomic_sub_fetch(&i, 1, 0) == 3);
	ok(__atomic_nand_fetch(&i, 1, 0) == ~1);
	us = 0xffff;
	ok(__atomic_add_fetch(&us, 1, 0) == 0);
	{
		double g = 1.5, h = 2.5, r;
		void *q = s1, *q2 = s2, *old = s1;

		__atomic_exchange(&g, &h, &r, __ATOMIC_SEQ_CST);
		ok(g == 2.5 && r == 1.5);
		__atomic_load(&g, &r, __ATOMIC_SEQ_CST);
		ok(r == 2.5);
		ok(__atomic_compare_exchange(&q, &old, &q2, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) && q == s2);
	}
	i = 3;
	ok(__sync_val_compare_and_swap(&i, 3, 4) == 3 && i == 4);
	ok(!__sync_bool_compare_and_swap(&i, 3, 5) && __sync_bool_compare_and_swap(&i, 4, 5) && i == 5);
	ok(__sync_lock_test_and_set(&i, 1) == 5 && i == 1);
	__sync_lock_release(&i);
	ok(i == 0);
	ok(__sync_or_and_fetch(&i, 6) == 6 && __sync_fetch_and_and(&i, 2) == 6 && i == 2);
	__sync_synchronize();
	ip = arr;
	arr[0] = 1;
	ok(__sync_add_and_fetch(ip, 41) == 42);

	printf("4. %d threads\n", T);
	aq = 0;
	gq = 0;
	ab[0] = 7;
	ab[1] = 0;
	ab[2] = 7;
	for(i = 0; i < T; i++)
		if(pthread_create(&t[i], NULL, work, NULL) != 0)
			printf("FAIL: pthread_create\n"), bad++;
	for(i = 0; i < T; i++)
		pthread_join(t[i], NULL);
	ok(ai == T*N);
	ok(aq == T*N*0x100000001LL);
	ok(ab[0] == 7 && ab[1] == (unsigned char)-(T*N) && ab[2] == 7);
	ok(as == 0);
	ok(gi == T*N);
	ok(gq == 3ULL*T*N);
	ok(locked == T*N/16);
	ok(seen == T*N);

	printf("5. a variable that another thread sets\n");
	pthread_create(&t[0], NULL, waiter, NULL);
	usleep(20000);
	go = 1;
	pthread_join(t[0], NULL);
	ok(seen == 99);

	printf("atomic-test: %d failures\n", bad);
	return bad;
}
