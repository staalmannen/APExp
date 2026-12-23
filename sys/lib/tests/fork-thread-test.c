/*
 * fork-thread-test.c -- fork() from a program that has threads.
 *
 * WHERE IT CAME FROM: go's build tool, on 9front under linux-abiemu,
 * took ten seconds for each compiler it started.  There the heap of a
 * process that has used rfork(RFMEM) is a shared mapping, which a plain
 * fork has to undo; every fork copied it whole, never-written pages
 * included, and the child's sbrk() may have had no room left.  On a real
 * 9front all of this should simply pass.
 *
 *	pcc -o fork-thread-test fork-thread-test.c && ./fork-thread-test
 *	gcc -pthread -o t fork-thread-test.c && ./t
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/time.h>

static int fail;
static volatile int ran;

static void
check(const char *what, int ok)
{
	printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
	fflush(stdout);
	if(!ok)
		fail++;
}

static void *
worker(void *a)
{
	ran = 1;
	return a;
}

static int
runchild(int (*f)(char*), char *p)
{
	int st;
	pid_t pid = fork();

	if(pid < 0)
		return -1;
	if(pid == 0)
		_exit(f(p));
	if(waitpid(pid, &st, 0) != pid || !WIFEXITED(st))
		return -1;
	return WEXITSTATUS(st);
}

enum { BIG = 200*1024*1024, MORE = 32*1024*1024 };

/* the parent changes p[0] only after the fork: 7 is what we must see */
static int
sees(char *p)
{
	usleep(200000);
	return p[0] == 7 && p[BIG-1] == 9 && p[BIG/2] == 0;
}

static int
grows(char *p)
{
	char *q = malloc(MORE);

	if(q == NULL)
		return 2;
	memset(q, 5, MORE);
	p[0] = 1;		/* ours alone */
	return q[0] == 5 && q[MORE-1] == 5;
}

static int
nothing(char *p)
{
	(void)p;
	return 1;
}

int
main(void)
{
	pthread_t t;
	char *p;
	int i, ok, st;
	pid_t pid;
	struct timeval a, b;
	double s;

	alarm(100);
	p = malloc(BIG);
	check("malloc", p != NULL);
	if(p == NULL)
		return fail;
	pthread_create(&t, NULL, worker, NULL);
	pthread_join(t, NULL);
	check("a thread ran", ran);
	p[0] = 7;
	p[BIG-1] = 9;
	p[BIG/2] = 0;

	pid = fork();
	if(pid == 0)
		_exit(sees(p));
	p[0] = 8;
	ok = waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 1;
	check("the child has the memory as it was at the fork", ok);
	check("and the parent what it wrote since", p[0] == 8);

	check("the child can malloc", runchild(grows, p) == 1);
	check("what the child writes stays its own", p[0] == 8);

	gettimeofday(&a, NULL);
	for(ok = 1, i = 0; i < 5; i++)
		ok &= runchild(nothing, p) == 1;
	gettimeofday(&b, NULL);
	s = (b.tv_sec - a.tv_sec) + (b.tv_usec - a.tv_usec)/1e6;
	printf("note  5 forks with a 200MB hole in the heap: %.2f s\n", s);
	check("five forks", ok);
	printf("%d failure(s)\n", fail);
	return fail;
}
