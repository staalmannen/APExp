/*
 * c11threads-test: <threads.h>, over libap's pthreads.
 *
 *	pcc -o c11threads-test c11threads-test.c && ./c11threads-test
 *	gcc -pthread -o c11threads-test c11threads-test.c && ./c11threads-test
 *
 * What threads share is static: a thread does not see another's stack here.
 * Exits with the number of failures; an alarm ends a hang.
 */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <threads.h>

enum { N = 4, M = 500 };

static int fails;
static mtx_t mtx, rec, held;
static cnd_t cnd;
static tss_t key;
static once_flag once = ONCE_FLAG_INIT;
static int count, onced, ready, dtors, self[N];
static thrd_t ids[N];

static void
want(const char *what, long long got, long long exp)
{
	printf("%s  %s: got %lld, want %lld\n", got == exp? "PASS": "FAIL", what, got, exp);
	fflush(stdout);
	if(got != exp)
		fails++;
}

static void hang(int s) { (void)s; write(1, "FAIL  hung\n", 11); _exit(99); }
static void doonce(void) { onced++; }

static void
dtor(void *v)
{
	mtx_lock(&mtx);
	dtors += *(int*)v;
	mtx_unlock(&mtx);
	free(v);
}

static int
worker(void *v)
{
	int i, n, *p;

	n = *(int*)v;
	call_once(&once, doonce);
	p = malloc(sizeof *p);
	*p = n;
	tss_set(key, p);
	for(i = 0; i < M; i++){
		mtx_lock(&mtx);
		count++;
		mtx_unlock(&mtx);
		if(i % 100 == 0)
			thrd_yield();
	}
	self[n] = *(int*)tss_get(key) == n;
	if(n % 2)
		thrd_exit(-n);
	return n;
}

static int
waiter(void *v)
{
	(void)v;
	mtx_lock(&mtx);
	while(!ready)
		cnd_wait(&cnd, &mtx);
	mtx_unlock(&mtx);
	return 7;
}

static int
holder(void *v)
{
	struct timespec t = {1, 0};

	(void)v;
	mtx_lock(&held);
	mtx_lock(&mtx);
	ready = 2;
	cnd_signal(&cnd);
	mtx_unlock(&mtx);
	thrd_sleep(&t, NULL);
	mtx_unlock(&held);
	return 0;
}

static struct timespec
after(int ms)
{
	struct timespec t;

	timespec_get(&t, TIME_UTC);
	t.tv_nsec += ms % 1000 * 1000000;
	t.tv_sec += ms / 1000 + t.tv_nsec / 1000000000;
	t.tv_nsec %= 1000000000;
	return t;
}

int
main(void)
{
	static int num[N];
	struct timespec t, a, b;
	thrd_t w[3];
	int i, r;

	signal(SIGALRM, hang);
	alarm(60);

	want("mtx_init", mtx_init(&mtx, mtx_plain), thrd_success);
	want("mtx_init recursive", mtx_init(&rec, mtx_plain|mtx_recursive), thrd_success);
	want("mtx_init timed", mtx_init(&held, mtx_timed), thrd_success);
	want("cnd_init", cnd_init(&cnd), thrd_success);
	want("tss_create", tss_create(&key, dtor), thrd_success);

	for(i = 0; i < N; i++){
		num[i] = i;
		want("thrd_create", thrd_create(&ids[i], worker, &num[i]), thrd_success);
	}
	for(i = 0; i < N; i++){
		r = 99;
		want("thrd_join", thrd_join(ids[i], &r), thrd_success);
		want("  the result", r, i % 2? -i: i);
		want("  its own tss", self[i], 1);
	}
	want("locked increments", count, N*M);
	want("call_once", onced, 1);
	want("tss destructors", dtors, 0+1+2+3);
	want("tss_get here", tss_get(key) == NULL, 1);
	want("thrd_equal", thrd_equal(thrd_current(), thrd_current()) != 0, 1);

	want("recursive", mtx_lock(&rec), thrd_success);
	want("recursive, again", mtx_trylock(&rec), thrd_success);
	mtx_unlock(&rec);
	mtx_unlock(&rec);

	for(i = 0; i < 3; i++)
		thrd_create(&w[i], waiter, NULL);
	t = after(200);
	mtx_lock(&mtx);
	want("cnd_timedwait, no signal", cnd_timedwait(&cnd, &mtx, &t), thrd_timedout);
	ready = 1;
	mtx_unlock(&mtx);
	want("cnd_broadcast", cnd_broadcast(&cnd), thrd_success);
	for(i = 0; i < 3; i++){
		r = 0;
		thrd_join(w[i], &r);
		want("a waiter", r, 7);
	}

	thrd_create(&w[0], holder, NULL);
	mtx_lock(&mtx);
	while(ready != 2)
		cnd_wait(&cnd, &mtx);
	mtx_unlock(&mtx);
	want("mtx_trylock, held", mtx_trylock(&held), thrd_busy);
	t = after(200);
	want("mtx_timedlock, held", mtx_timedlock(&held, &t), thrd_timedout);
	t = after(20000);
	want("mtx_timedlock, let go", mtx_timedlock(&held, &t), thrd_success);
	mtx_unlock(&held);
	thrd_join(w[0], NULL);

	t.tv_sec = 0;
	t.tv_nsec = 50000000;
	timespec_get(&a, TIME_UTC);
	want("thrd_sleep", thrd_sleep(&t, NULL), 0);
	timespec_get(&b, TIME_UTC);
	want("  and it slept", (b.tv_sec-a.tv_sec)*1000LL + (b.tv_nsec-a.tv_nsec)/1000000 >= 40, 1);

	tss_delete(key);
	cnd_destroy(&cnd);
	mtx_destroy(&mtx);
	printf("%d failure(s)\n", fails);
	return fails;
}
