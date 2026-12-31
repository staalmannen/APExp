/*
 * faultsig-test.c -- a fault is a signal: handlers get it, and wait() says
 * which it was.
 *
 * WHERE IT CAME FROM.  A thread that wrote to address 0 made its process
 * end with status 1.  libap knew "bus error" and "address error", but 9front
 * says "sys: trap: fault write addr=0x0 pc=..."; so no handler for SIGSEGV
 * ever ran, and a child that had crashed looked like one that had failed.
 * The same went for a division by zero and for an illegal instruction.
 *
 *	pcc -o faultsig-test faultsig-test.c && ./faultsig-test
 *	gcc -o t faultsig-test.c && ./t
 */
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <sys/wait.h>

static int fail;
static sigjmp_buf env;
static volatile int zero;
static volatile int sink;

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

static void rd(void) { sink = *(volatile int*)(size_t)zero; }
static void wr(void) { *(volatile int*)(size_t)zero = 1; }
static void noncanon(void) { sink = *(volatile int*)(((unsigned long long)0x1234 << 48) + zero); }
int main(void);
static void text(void) { *(volatile char*)(size_t)main = 1; }
static void divi(void) { sink = 7/zero; }
static void ab(void) { abort(); }

static void ill(void) { raise(SIGILL); }
static void bus(void) { raise(SIGBUS); }

static void
handler(int sig)
{
	siglongjmp(env, sig);
}

static void
try(const char *name, void (*f)(void), int want)
{
	int i, st, n;
	pid_t pid;
	char b[80];

	/* twice: the second one needs the first to have been left properly */
	for(i = 0; i < 2; i++) {
		signal(want, handler);
		if((n = sigsetjmp(env, 1)) == 0)
			f();
		sprintf(b, "%s, caught", name);
		check(b, n, want);
	}
	signal(want, SIG_DFL);
	fflush(stdout);
	if((pid = fork()) == 0) {
		close(2);
		f();
		_exit(0);
	}
	st = 0;
	waitpid(pid, &st, 0);
	sprintf(b, "%s, not caught", name);
	check(b, WIFSIGNALED(st) ? WTERMSIG(st) : -1, want);
}

int
main(void)
{
	int st;
	pid_t pid;

	setvbuf(stdout, NULL, _IOLBF, 0);
	try("read from 0", rd, SIGSEGV);
	try("write to 0", wr, SIGSEGV);
	try("not an address", noncanon, SIGSEGV);
	try("write to the program", text, SIGSEGV);
#if !defined(__arm64__) && !defined(__aarch64__) && !defined(__riscv)	/* there it is 0, or -1 */
	try("division by 0", divi, SIGFPE);
#endif
	try("abort()", ab, SIGABRT);
	try("raise(SIGILL)", ill, SIGILL);
	try("raise(SIGBUS)", bus, SIGBUS);

	/* an ignored fault still ends the process */
	if((pid = fork()) == 0) {
		close(2);
		alarm(10);
		signal(SIGSEGV, SIG_IGN);
		wr();
		_exit(0);
	}
	st = 0;
	waitpid(pid, &st, 0);
	check("a fault that is ignored", WIFSIGNALED(st) ? WTERMSIG(st) : -1, SIGSEGV);

	/* these do nothing unless there is a handler */
	if(kill(getpid(), SIGCHLD) == 0 && kill(getpid(), SIGWINCH) == 0 &&
	   kill(getpid(), SIGCONT) == 0)
		check("SIGCHLD, SIGWINCH and SIGCONT are ignored", 1, 1);
	signal(SIGWINCH, handler);
	if((st = sigsetjmp(env, 1)) == 0){
		raise(SIGWINCH);
		sleep(1);
	}
	check("SIGWINCH, caught", st, SIGWINCH);

	printf("%d failure(s)\n", fail);
	return fail;
}
