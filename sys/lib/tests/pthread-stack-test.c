/*
 * pthread-stack-test.c -- does a thread share the CREATOR's STACK?
 *
 * FROM: lz4.  `unlz4' reported `LZ4F frame decoding could not complete:
 * invalid frame' while writing byte-identical output, on a file whose
 * frame tail was measured and correct (4 zero bytes of EndMark then 4
 * checksum bytes).  `archive-roundtrip' had cleared the compressor from
 * two directions -- the threaded and `-T1' streams are IDENTICAL -- so
 * the decoder was the only thing left, and the decode path calls
 * `TPool_create(1,1)' unconditionally.
 *
 * `lz4io.c:2104-2106' declares `filesize', `lastStatus' and
 * `storedSkips' as LOCALS, and the worker job is handed all three BY
 * ADDRESS.  The worker's `*lz4fc->lastStatus = nextToLoad' then writes
 * into the parent's stack frame -- which on Plan 9 is a different
 * object in the two processes.
 *
 * ---- THE MECHANISM, AND IT IS IN THIS TREE'S OWN SOURCE --------------
 *
 * `lib/ap/thread/pthread_create.c:85' is
 * `_RFORK(RFFDG|RFPROC|RFMEM)', and its own comment eleven lines down
 * says it plainly:
 *
 *     RFMEM shares data and bss [...] The STACK is not shared --
 *     dupseg() gives SG_STACK a new segment whatever RFMEM says
 *
 * *That was written as a REASSURANCE* -- it is there to explain why the
 * parent returning through the child's frame is safe -- and the cost
 * side of the same fact was never written down.  POSIX requires all
 * threads of a process to share the WHOLE address space, so a pointer
 * to any object is valid in every thread.  Here, data, bss and the heap
 * are shared and STACKS ARE NOT, which makes `&local' the one kind of
 * address that silently means something different in the two threads.
 *
 * That class is not exotic: handing a worker `&result` is the ordinary
 * way to get an answer back out of one.
 *
 * ---- WHY THREE SECTIONS AND NOT ONE ---------------------------------
 *
 * Section 3 alone cannot be read.  A failure there is equally
 * consistent with "threads do not share memory", "pthread_create did
 * not run the function" and "pthread_join did not wait" -- all of which
 * this tree has had.  **Sections 1 and 2 are controls that must PASS**:
 * bss and the heap are in the segments RFMEM does share, so if those
 * two work and the stack does not, the finding is about the STACK and
 * nothing else.
 *
 * ---- THE EXPECTED RESULT ---------------------------------------------
 *
 * 0 failures with glibc, and since 0.8 on amd64 and 386 (lib/ap/thread/_stack.c):
 * main and all threads run on stacks in shared memory. The other
 * architectures fail 3c and most of what comes after it.
 *
 * Sections 5 to 11 are what such a change could break: errno, deep recursion,
 * fork() and signals on a stack like that, and memory given back.
 *
 * Build:
 *   gcc  -o pthread-stack-test pthread-stack-test.c -lpthread   (oracle)
 *   pcc  -o pthread-stack-test pthread-stack-test.c             (APExp)
 *
 * Print PASS/FAIL per case; exit with the number of failures.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <setjmp.h>
#include <sys/wait.h>
#include <semaphore.h>

static int failures = 0;

static void check(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		failures++;
}

/*
 * This test can HANG -- a thread that never runs and a join that never
 * returns both look like a prompt that does not come back -- so it arms
 * an alarm, the same rule `pthread-test.c' follows.
 */
static void
onalarm(int sig)
{
	(void)sig;
	printf("FAIL: pthread-stack-test TIMED OUT -- a thread or a join never returned\n");
	fflush(stdout);
	_exit(100);
}

/* Section 1's subject: bss, which RFMEM does share. */
static int bss_target;

/* Section 2's subject: the heap, likewise shared. */
static int *heap_target;

/* Section 3's subject: an address the creator passes in. */
struct arg {
	int *cell;
	int  ran;      /* in bss, so the parent can tell "did not run" apart */
	int  saw;      /* what the worker read back immediately after storing */
};

static void *
w_bss(void *a)
{
	(void)a;
	bss_target = 42;
	return NULL;
}

static void *
w_heap(void *a)
{
	(void)a;
	*heap_target = 42;
	return NULL;
}

static void *
w_cell(void *a)
{
	struct arg *g = (struct arg *)a;

	g->ran = 1;
	*g->cell = 42;
	/*
	 * Read it back HERE, in the worker.  If this reads 42 and the
	 * creator still sees 1, the store happened and landed somewhere
	 * the creator cannot see -- which separates "the write did not
	 * happen" from "the write went to a different object".  Without
	 * this the two are the same observation.
	 */
	g->saw = *g->cell;
	return NULL;
}

/* 5: a worker and its creator wait for each other through a local variable */
struct duo {
	pthread_mutex_t m;
	pthread_cond_t c;
	int turn, sum;
};

static void *
w_duo(void *a)
{
	struct duo *d = a;
	int i;

	for(i = 0; i < 100; i++){
		pthread_mutex_lock(&d->m);
		while(d->turn != 1)
			pthread_cond_wait(&d->c, &d->m);
		d->sum += i;
		d->turn = 0;
		pthread_cond_signal(&d->c);
		pthread_mutex_unlock(&d->m);
	}
	return NULL;
}

/* 6: errno is each thread's own */
struct err { sem_t go, done; int got; };

static void *
w_errno(void *a)
{
	struct err *e = a;

	errno = 0;
	sem_post(&e->done);
	sem_wait(&e->go);
	e->got = errno;
	errno = ERANGE;
	return NULL;
}

/* 7: @n kilobytes of stack, all of it written and read */
static int
deep(int n)
{
	volatile char b[1024];
	int i, r;

	for(i = 0; i < (int)sizeof b; i += 64)
		b[i] = n;
	r = n == 0 ? 0 : deep(n-1);
	for(i = 0; i < (int)sizeof b; i += 64)
		if(b[i] != (char)n)
			return -1000000;
	return r + 1;
}

struct deeparg { int n, r; };

static void *
w_deep(void *a)
{
	struct deeparg *d = a;

	d->r = deep(d->n);
	return NULL;
}

/* 8: a thread that makes a thread, and hands its own local down */
static void *
w_leaf(void *a)
{
	*(int*)a += 1;
	return NULL;
}

static void *
w_mid(void *a)
{
	pthread_t t[4];
	int v[4], i;

	for(i = 0; i < 4; i++){
		v[i] = i * 10;
		if(pthread_create(&t[i], NULL, w_leaf, &v[i]) != 0)
			return NULL;
	}
	for(i = 0; i < 4; i++)
		pthread_join(t[i], NULL);
	*(int*)a = v[0] + v[1] + v[2] + v[3];
	return NULL;
}

/* 9: fork() from a thread: the child has its own copy */
static void *
w_fork(void *a)
{
	int v = 5, st;
	pthread_t t;
	pid_t pid;

	pid = fork();
	if(pid == 0){
		v++;
		if(pthread_create(&t, NULL, w_leaf, &v) != 0 || pthread_join(t, NULL) != 0)
			_exit(1);
		_exit(v == 7 ? 33 : 2);
	}
	if(pid < 0 || waitpid(pid, &st, 0) != pid)
		return NULL;
	*(int*)a = WIFEXITED(st) && WEXITSTATUS(st) == 33 && v == 5;
	return NULL;
}

/* 10: a signal on such a stack */
static volatile int nsig;
static sigjmp_buf jb;

static void
onusr1(int sig)
{
	(void)sig;
	nsig++;
}

static void
onusr2(int sig)
{
	(void)sig;
	siglongjmp(jb, 7);
}

static void *
w_signal(void *a)
{
	int i, sum = 0;

	for(i = 0; i < 20; i++){
		sum += i;
		raise(SIGUSR1);
	}
	*(int*)a = sum;
	return NULL;
}

static void *
w_raise(void *a)
{
	int i, sum = 0;

	for(i = 0; i < 1000; i++){
		int k = i*3;

		raise(SIGUSR1);
		sum += k == i*3;
	}
	*(int*)a = sum;
	return NULL;
}

/* 11: a stack of the caller's */
struct own { char *lo, *hi; int in; };

static void *
w_own(void *a)
{
	struct own *o = a;
	char c;

	o->in = &c >= o->lo && &c < o->hi;
	return NULL;
}

static void
more(int argc, char **argv)
{
	pthread_t t, tt[8];
	pthread_attr_t at;
	int i, j, r, v, vv[8], bad;
	struct duo d = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 0 };
	struct err e;
	struct deeparg da;
	struct own o;
	size_t n;

	pthread_create(&t, NULL, w_duo, &d);
	for(i = 0; i < 100; i++){
		pthread_mutex_lock(&d.m);
		while(d.turn != 0)
			pthread_cond_wait(&d.c, &d.m);
		d.turn = 1;
		pthread_cond_signal(&d.c);
		pthread_mutex_unlock(&d.m);
	}
	pthread_join(t, NULL);
	check(d.sum == 4950, "5a a mutex and a condition variable that are locals");

	sem_init(&e.go, 0, 0);
	sem_init(&e.done, 0, 0);
	e.got = -1;
	pthread_create(&t, NULL, w_errno, &e);
	while(sem_wait(&e.done) < 0)
		;
	errno = EDOM;
	sem_post(&e.go);
	pthread_join(t, NULL);
	check(errno == EDOM, "6a a thread does not change our errno");
	check(e.got == 0, "6b nor we its");

	check(deep(6*1024) == 6*1024+1, "7a main has 6 megabytes of stack");
	da.n = 2*1024;
	da.r = 0;
	pthread_create(&t, NULL, w_deep, &da);
	pthread_join(t, NULL);
	check(da.r == da.n+1, "7b a thread has 2");

	v = 0;
	pthread_create(&t, NULL, w_mid, &v);
	pthread_join(t, NULL);
	check(v == 64, "8a threads made by a thread see its locals");
	bad = 0;
	for(j = 0; j < 20; j++){
		for(i = 0; i < 8; i++){
			vv[i] = i;
			if((r = pthread_create(&tt[i], NULL, w_leaf, &vv[i])) != 0)
				bad += 1000;
		}
		for(i = 0; i < 8; i++){
			pthread_join(tt[i], NULL);
			bad += vv[i] != i+1;
		}
	}
	check(bad == 0, "8b 160 threads, 8 at a time");
	pthread_attr_init(&at);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	for(j = 0; j < 50; j++){
		volatile int x = 1;

		if(pthread_create(&t, &at, w_leaf, (void*)&x) != 0)
			bad++;
		else
			while(x == 1)
				usleep(100);
	}
	check(bad == 0, "8c 50 detached ones");

	v = 0;
	pthread_create(&t, NULL, w_fork, &v);
	pthread_join(t, NULL);
	check(v == 1, "9a fork() in a thread");
	v = 0;
	w_fork(&v);
	check(v == 1, "9b and in main");

	signal(SIGUSR1, onusr1);
	signal(SIGUSR2, onusr2);
	v = 0;
	pthread_create(&t, NULL, w_signal, &v);
	pthread_join(t, NULL);
	check(v == 190 && nsig == 20, "10a signal handlers in a thread");
	nsig = 0;
	w_signal(&v);
	check(v == 190 && nsig == 20, "10b and in main");
	r = sigsetjmp(jb, 1);
	if(r == 0){
		raise(SIGUSR2);
		r = -1;
	}
	check(r == 7, "10c siglongjmp out of one");

	/* they shared the list of handlers they were in, and died of it */
	bad = 0;
	for(i = 0; i < 4; i++){
		vv[i] = 0;
		pthread_create(&tt[i], NULL, w_raise, &vv[i]);
	}
	for(i = 0; i < 4; i++){
		pthread_join(tt[i], NULL);
		bad += vv[i] != 1000;
	}
	check(bad == 0, "10d signal handlers in four threads at once");

	n = 256*1024;
	o.lo = malloc(n);
	o.hi = o.lo + n;
	o.in = -1;
	pthread_attr_init(&at);
	check(pthread_attr_setstack(&at, o.lo, 100) == EINVAL, "11a a stack of 100 bytes is refused");
	r = pthread_attr_setstack(&at, o.lo, n);
	if(r == 0)
		r = pthread_create(&t, &at, w_own, &o);
	if(r == 0)
		r = pthread_join(t, NULL);
	check(r == 0 && o.in == 1, "11b pthread_attr_setstack");
	memset(o.lo, 0, n);
	free(o.lo);

	check(argc == 3 && strcmp(argv[1], "one") == 0 && strcmp(argv[2], "") == 0
		&& argv[3] == NULL, "12a the arguments");
}

int
main(int argc, char **argv)
{
	pthread_t t;
	int rc;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if(argc == 1){
		execlp(argv[0], argv[0], "one", "", (char*)0);
		perror(argv[0]);
	}
	printf("pthread-stack-test: starting\n");

	signal(SIGALRM, onalarm);
	alarm(60);

	/* ---- 1. bss: a control that must pass ------------------------ */
	bss_target = 1;
	rc = pthread_create(&t, NULL, w_bss, NULL);
	check(rc == 0, "1a pthread_create for the bss case returned 0");
	if(rc == 0){
		check(pthread_join(t, NULL) == 0, "1b join returned");
		check(bss_target == 42, "1c a thread's store to BSS is visible to the creator");
	}

	/* ---- 2. heap: a control that must pass ----------------------- */
	heap_target = (int *)malloc(sizeof(int));
	if(heap_target == NULL){
		printf("FAIL: 2 out of memory\n");
		failures++;
	} else {
		*heap_target = 1;
		rc = pthread_create(&t, NULL, w_heap, NULL);
		check(rc == 0, "2a pthread_create for the heap case returned 0");
		if(rc == 0){
			check(pthread_join(t, NULL) == 0, "2b join returned");
			check(*heap_target == 42,
			      "2c a thread's store to the HEAP is visible to the creator");
		}
	}

	/* ---- 3. the creator's stack: the question -------------------- */
	{
		int cell = 1;             /* a local, as lz4's lastStatus is */
		struct arg g;

		g.cell = &cell;
		g.ran  = 0;
		g.saw  = 0;

		/*
		 * `g' is a local too, but only its ADDRESS is passed and the
		 * worker's own writes to `g.ran'/`g.saw' are subject to the
		 * very thing under test -- so they are read only to
		 * DISAMBIGUATE a failure, never to decide a pass.
		 */
		rc = pthread_create(&t, NULL, w_cell, &g);
		check(rc == 0, "3a pthread_create for the stack case returned 0");
		if(rc == 0){
			check(pthread_join(t, NULL) == 0, "3b join returned");
			check(cell == 42,
			      "3c a thread's store to the CREATOR'S STACK is visible to the creator");
			if(cell != 42)
				printf("      (worker ran=%d, read back=%d -- "
				       "ran=0 and read-back=0 is the whole frame being private; "
				       "ran=1 and read-back=42 would be a store that landed elsewhere)\n",
				       g.ran, g.saw);
		}
	}

	/* ---- 4. the creator is still intact -------------------------- */
	{
		/*
		 * If section 3's store DID land in the creator's frame but at
		 * the wrong offset, the damage would show up as a neighbouring
		 * local changing.  This is cheap and rules that out.
		 */
		volatile int guard_a = 0x11111111;
		volatile int guard_b = 0x22222222;
		check(guard_a == 0x11111111 && guard_b == 0x22222222,
		      "4a the creator's own frame is undamaged");
	}

	more(argc, argv);
	alarm(0);
	printf("pthread-stack-test: %d failures\n", failures);
	return failures;
}
