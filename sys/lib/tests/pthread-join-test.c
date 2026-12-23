/*
 * pthread-join-test.c -- the ends of threads: detached ones, joining from
 * another thread than the creator, and that wait() knows nothing of them.
 *
 * WHERE IT CAME FROM.  The attributes did nothing, so a detached thread
 * kept its place in the table of PTHREAD_THREADS_MAX (pthread_create failed
 * after that many) and left a wait message, which wait() then reported as
 * the death of a child.  pthread_join waited with that message, so only
 * the thread that created another could join it.
 *
 *	pcc -o pthread-join-test pthread-join-test.c && ./pthread-join-test
 *	gcc -o t pthread-join-test.c -lpthread && ./t
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <sys/wait.h>

#ifndef __linux__
extern int _pthreadmark(void);
#endif

#define N	600

static int fail;
static volatile int count;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_t victim;
static int pfd[2];

static void
check(const char *what, long got, long want)
{
	printf("%s  %s", got == want ? "ok  " : "FAIL", what);
	if(got != want) {
		printf(": %ld, not %ld", got, want);
		fail++;
	}
	printf("\n");
}

static void
ms(int n)
{
	struct timespec ts;

	ts.tv_sec = n/1000;
	ts.tv_nsec = n%1000*1000000L;
	nanosleep(&ts, NULL);
}

static void*
counter(void *a)
{
	pthread_mutex_lock(&mu);
	count++;
	pthread_mutex_unlock(&mu);
	return a;
}

static void*
slow(void *a)
{
	ms(300);
	return a;
}

static void*
joiner(void *a)
{
	void *r = NULL;

	(void)a;
	if(pthread_join(victim, &r) != 0)
		return NULL;
	return r;
}

static void*
late(void *a)
{
	(void)a;
	ms(200);
	write(pfd[1], "x", 1);
	return NULL;
}

static void
onalarm(int s)
{
	(void)s;
	write(1, "FAIL  hangs\n", 12);
	_exit(99);
}

int
main(void)
{
	pthread_attr_t at;
	pthread_t t, u;
	void *r;
	int i, e, st;
	char c;
	pid_t pid;

	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, onalarm);
	alarm(50);
#ifndef __linux__
	printf("_pthreadmark %d\n", _pthreadmark());
#endif
	pthread_attr_init(&at);
	pthread_attr_getdetachstate(&at, &i);
	check("joinable unless told otherwise", i, PTHREAD_CREATE_JOINABLE);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	pthread_attr_getdetachstate(&at, &i);
	check("the attribute reads back", i, PTHREAD_CREATE_DETACHED);
	check("a bad one is refused", pthread_attr_setdetachstate(&at, 77), EINVAL);

	for(i = 0, e = 0; i < N && e == 0; i++) {
		e = pthread_create(&t, &at, counter, NULL);
		while(e == 0 && count < i-3)
			ms(1);
	}
	check("600 detached threads, errors", e, 0);
	for(i = 0; i < 200 && count < N; i++)
		ms(10);
	check("they all ran", count, N);

	for(i = 0, e = 0; i < N && e == 0; i++) {
		e = pthread_create(&t, NULL, counter, NULL);
		if(e == 0 && i%2)
			ms(2);		/* detach some that have exited */
		if(e == 0)
			e = pthread_detach(t);
	}
	check("600 with pthread_detach, errors", e, 0);
	for(i = 0; i < 200 && count < 2*N; i++)
		ms(10);

	errno = 0;
	check("wait() has no children", wait(&st), -1);
	check("... ECHILD", errno, ECHILD);

	pthread_create(&victim, NULL, slow, &fail);
	pthread_create(&u, NULL, joiner, NULL);
	r = NULL;
	check("join the joiner", pthread_join(u, &r), 0);
	check("it had joined its sibling", r == &fail, 1);

	pthread_create(&t, NULL, counter, &count);
	ms(50);
	check("join one that is gone already", pthread_join(t, &r), 0);
	check("its value", r == &count, 1);
	check("join oneself", pthread_join(pthread_self(), &r), EDEADLK);

	/* a child process, with threads coming and going */
	if((pid = fork()) == 0) {
		ms(200);
		_exit(7);
	}
	pthread_create(&t, NULL, slow, NULL);
	st = 0;
	check("wait() finds the process", wait(&st) == pid, 1);
	check("its status", WIFEXITED(st) ? WEXITSTATUS(st) : -1, 7);
	pthread_join(t, NULL);

	/* the main thread leaves first */
	pipe(pfd);
	if((pid = fork()) == 0) {
		pthread_create(&t, NULL, late, NULL);
		pthread_exit(NULL);
	}
	close(pfd[1]);
	waitpid(pid, &st, 0);
	check("main's pthread_exit: status 0", st, 0);
	check("... and the other thread finished", read(pfd[0], &c, 1), 1);

	printf("%d failure(s)\n", fail);
	return fail;
}
