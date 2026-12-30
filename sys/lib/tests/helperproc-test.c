/*
 * helperproc-test.c -- the processes that select() and listen() start on
 * Plan 9 must not show, nor stay, nor be killed by a relative.
 *
 * WHERE IT CAME FROM.  Processes that never ended, some of them spinning,
 * after select-test and listenleak-test ran several at a time:
 *  - a process killed by a signal ran its atexit() functions, which called
 *    malloc; when it was in malloc already it waited for itself for ever;
 *  - kill() needed a descriptor from open(), and with all of them in use
 *    said there was no such process;
 *  - when a child of a server left by exit(), or its listener was closed,
 *    the other helpers of the server were killed too;
 *  - the listener was a child that wait() reported.
 *
 *	pcc -o helperproc-test helperproc-test.c && ./helperproc-test
 *	gcc -o t helperproc-test.c && ./t
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>

static int fail;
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
onalarm(int s)
{
	(void)s;
	write(1, "FAIL  hangs\n", 12);
	_exit(99);
}

static void
ms(int n)
{
	struct timespec ts;

	ts.tv_sec = n/1000;
	ts.tv_nsec = n%1000*1000000L;
	nanosleep(&ts, NULL);
}

/* wait for fd that long; what select says */
static int
sel(int fd, int msec)
{
	fd_set r;
	struct timeval tv;

	FD_ZERO(&r);
	FD_SET(fd, &r);
	tv.tv_sec = msec/1000;
	tv.tv_usec = msec%1000*1000;
	return select(fd+1, &r, NULL, NULL, &tv);
}

static void
hello(void)
{
	write(pfd[1], "x", 1);
}

static int
server(int *port)
{
	struct sockaddr_in a;
	socklen_t n;
	int s;

	s = socket(AF_INET, SOCK_STREAM, 0);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if(bind(s, (struct sockaddr*)&a, sizeof a) < 0 || listen(s, 5) < 0)
		return -1;
	n = sizeof a;
	getsockname(s, (struct sockaddr*)&a, &n);
	*port = ntohs(a.sin_port);
	return s;
}

/* is somebody there? */
static int
call(int s, int port)
{
	struct sockaddr_in a;
	int c, d;
	char b;

	c = socket(AF_INET, SOCK_STREAM, 0);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	a.sin_port = htons(port);
	if(connect(c, (struct sockaddr*)&a, sizeof a) < 0)
		return -1;
	if(sel(s, 4000) != 1)
		return -2;
	d = accept(s, NULL, NULL);
	write(c, "y", 1);
	b = 0;
	read(d, &b, 1);
	close(c);
	close(d);
	return b == 'y';
}

int
main(void)
{
	int i, s, s2, port, port2, st, n, idle[2];
	pid_t pid;
	char b;

	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, onalarm);
	alarm(45);
	pipe(idle);

	/* a signal runs no atexit() function; exit() does */
	pipe(pfd);
	if((pid = fork()) == 0) {
		signal(SIGALRM, SIG_DFL);
		atexit((void*)hello);
		sel(idle[0], 1);
		for(;;)
			ms(100);
	}
	ms(200);
	kill(pid, SIGTERM);
	waitpid(pid, &st, 0);
	check("killed", WIFSIGNALED(st) ? WTERMSIG(st) : -1, SIGTERM);
	if((pid = fork()) == 0) {
		atexit((void*)hello);
		exit(0);
	}
	waitpid(pid, &st, 0);
	check("exit() runs atexit() functions", read(pfd[0], &b, 1), 1);
	check("the signal did not", sel(pfd[0], 50), 0);

	/* killed in malloc, with helpers to clean up */
	for(i = n = 0; i < 25; i++) {
		if((pid = fork()) == 0) {
			signal(SIGALRM, SIG_DFL);
			sel(idle[0], 1);
			for(;;)
				free(malloc(100));
		}
		ms(20 + i);
		kill(pid, SIGTERM);
		if(waitpid(pid, &st, 0) == pid && WIFSIGNALED(st))
			n++;
	}
	check("25 processes killed in malloc", n, 25);

	/* a server's children come and go */
	s = server(&port);
	check("a call", call(s, port), 1);
	if((pid = fork()) == 0)
		exit(0);
	waitpid(pid, &st, 0);
	check("a call after a child's exit()", call(s, port), 1);
	if((pid = fork()) == 0) {
		signal(SIGALRM, SIG_DFL);
		for(;;)
			ms(100);
	}
	ms(100);
	kill(pid, SIGTERM);
	waitpid(pid, &st, 0);
	check("a call after a child was killed", call(s, port), 1);
	s2 = server(&port2);
	check("a second server", call(s2, port2), 1);
	close(s2);
	check("the first when the second is closed", call(s, port), 1);
	check("select still times out", sel(idle[0], 100), 0);
	errno = 0;
	check("wait() sees none of them", wait(&st), -1);
	check("... ECHILD", errno, ECHILD);
	close(s);

	/* kill() with all descriptors in use */
	if((pid = fork()) == 0) {
		signal(SIGALRM, SIG_DFL);
		for(;;)
			ms(100);
	}
	for(n = 0; n < 2000 && open("/dev/null", O_RDONLY) >= 0; n++)
		;
	check("kill(pid, 0) without a descriptor", kill(pid, 0), 0);
	check("kill", kill(pid, SIGKILL), 0);
	waitpid(pid, &st, 0);
	/* Bell Labs' pexit() wakes the parent before the process leaves /proc */
	for(n = 0; n < 100 && kill(pid, 0) == 0; n++)
		ms(10);
	errno = 0;
	check("kill afterwards", kill(pid, 0), -1);
	check("... ESRCH", errno, ESRCH);

	printf("%d failure(s)\n", fail);
	return fail;
}
