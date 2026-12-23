/*
 * pthread-exit-test.c -- when a process ends, all of its threads do.
 *
 * WHERE IT CAME FROM.  `xz -T0' made a good file, and its workers stayed for
 * ever: on Plan 9 a thread is a process of its own, and nothing ended the
 * others when one called exit() or died of a signal.  exit() in a thread
 * ended only that thread.
 *
 * Each case is a child with threads.  They hold the write end of a pipe, so
 * its end of file says that the last of them has gone.
 *
 *	pcc -o pthread-exit-test pthread-exit-test.c && ./pthread-exit-test
 *	gcc -o t pthread-exit-test.c -lpthread && ./t
 */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/wait.h>

static int fail;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t never = PTHREAD_COND_INITIALIZER;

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
sleeper(void *v)
{
	(void)v;
	for(;;)
		ms(1000);
}

static void*
waiter(void *v)
{
	(void)v;
	pthread_mutex_lock(&mu);
	for(;;)
		pthread_cond_wait(&never, &mu);
}

static void*
mallocer(void *v)
{
	(void)v;
	for(;;)
		free(malloc(100));
}

static void*
exiter(void *v)
{
	(void)v;
	ms(100);
	exit(7);
}

static void*
killed(void *v)
{
	(void)v;
	ms(100);
	*(volatile int*)0 = 1;
	return NULL;
}

static void*
forker(void *v)
{
	pid_t p;
	int st;

	(void)v;
	if((p = fork()) == 0)
		_exit(3);
	st = 0;
	waitpid(p, &st, 0);
	return (void*)(size_t)(WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}

static void
run(const char *what, void *(*last)(void*), int want)
{
	pthread_t t;
	pid_t pid;
	int i, st, p[2];
	fd_set r;
	struct timeval tv;
	char b;

	printf("-- %s\n", what);
	fflush(stdout);
	pipe(p);
	if((pid = fork()) == 0) {
		close(p[0]);
		alarm(20);
		pthread_create(&t, NULL, sleeper, NULL);
		pthread_create(&t, NULL, waiter, NULL);
		pthread_create(&t, NULL, mallocer, NULL);
		if(last != NULL) {
			pthread_create(&t, NULL, last, NULL);
			for(;;)
				ms(1000);
		}
		ms(100);
		if(want == SIGTERM << 8)
			for(;;)
				ms(1000);
		exit(want);
	}
	close(p[1]);
	if(want == SIGTERM << 8) {
		ms(300);
		kill(pid, SIGTERM);
	}
	st = -1;
	for(i = 0; i < 1000 && waitpid(pid, &st, WNOHANG) == 0; i++)
		ms(10);
	if(i == 1000)
		kill(pid, SIGKILL);
	check("the status", WIFSIGNALED(st) ? WTERMSIG(st) << 8 : WEXITSTATUS(st), want);
	FD_ZERO(&r);
	FD_SET(p[0], &r);
	tv.tv_sec = 3;
	tv.tv_usec = 0;
	check("no thread is left", select(p[0]+1, &r, NULL, NULL, &tv) == 1 && read(p[0], &b, 1) == 0, 1);
	close(p[0]);
}

int
main(void)
{
	pthread_t t, t2;
	void *v;
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	run("the main thread calls exit()", NULL, 0);
	run("... with a status", NULL, 5);
	run("another thread calls exit(7)", exiter, 7);
	run("the process is killed", NULL, SIGTERM << 8);
	run("another thread makes a fault", killed, SIGSEGV << 8);

	printf("-- the child of a fork() leaves the threads alone\n");
	pthread_create(&t, NULL, sleeper, NULL);
	for(i = 0; i < 3; i++) {
		v = NULL;
		pthread_create(&t2, NULL, forker, NULL);
		pthread_join(t2, &v);
		check("exit status of the child", (long)(size_t)v, 3);
	}
	check("the first thread is there", pthread_kill(t, 0), 0);

	printf("%d failure(s)\n", fail);
	return fail;
}
