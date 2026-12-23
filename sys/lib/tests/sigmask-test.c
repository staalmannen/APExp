/*
 * sigmask-test.c -- a blocked signal waits, sigpending() names it,
 * sigsuspend() and sigwait() wait for one, sigaction() says what is set.
 *
 * WHERE IT CAME FROM.  A program killed in the middle of its first select()
 * left a process behind for ever.  The cure was to block signals there, and
 * sigprocmask() turned out to store a number that nobody read.  sigwait()
 * waited for other signals than those in the set, and sigaction(s, NULL, &o)
 * said SIG_DFL whatever was installed.
 *
 *	pcc -o sigmask-test sigmask-test.c && ./sigmask-test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/wait.h>

static int fail;
static volatile int hits, order[10], norder, inside, deepest, info;
static sigjmp_buf env;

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

static void hit(int s) { hits++; if(norder < 10) order[norder++] = s; }
static void jump(int s) { siglongjmp(env, s); }

static void
nested(int s)
{
	if(++inside > deepest)
		deepest = inside;
	if(hits++ < 3)
		raise(s);
	inside--;
}

static void
withinfo(int s, siginfo_t *si, void *v)
{
	(void)v;
	info = si->si_signo == s;
}

static sigset_t
set(int a, int b)
{
	sigset_t s;

	sigemptyset(&s);
	if(a) sigaddset(&s, a);
	if(b) sigaddset(&s, b);
	return s;
}

static void
later(int sig, int ms)
{
	struct timespec t;
	pid_t p = getppid();

	t.tv_sec = 0;
	t.tv_nsec = ms*1000000L;
	fflush(stdout);
	if(fork() == 0) {
		p = getppid();
		nanosleep(&t, 0);
		kill(p, sig);
		_exit(0);
	}
}

static void*
thr(void *v)
{
	sigset_t s = set(SIGUSR1, 0), o;

	pthread_sigmask(SIG_BLOCK, NULL, &o);
	check("a thread has its creator's mask", sigismember(&o, SIGUSR2), 1);
	pthread_sigmask(SIG_SETMASK, &s, NULL);
	return v;
}

int
main(void)
{
	struct sigaction a, o;
	struct timespec t;
	sigset_t s, old, none;
	pthread_t th;
	pid_t pid;
	int st, n;

	setvbuf(stdout, NULL, _IOLBF, 0);
	sigemptyset(&none);
	signal(SIGUSR1, hit);
	signal(SIGUSR2, hit);

	s = set(SIGUSR1, SIGUSR2);
	sigprocmask(SIG_BLOCK, &s, &old);
	check("the mask was empty", sigismember(&old, SIGUSR1), 0);
	raise(SIGUSR1); raise(SIGUSR2); raise(SIGUSR1);
	check("blocked", hits, 0);
	sigpending(&s);
	check("pending", sigismember(&s, SIGUSR1) + sigismember(&s, SIGUSR2), 2);
	check("not pending", sigismember(&s, SIGTERM), 0);
	s = set(SIGUSR2, 0);
	sigprocmask(SIG_UNBLOCK, &s, NULL);
	check("one unblocked", hits, 1);
	check("... which", order[0], SIGUSR2);
	sigprocmask(SIG_SETMASK, &none, NULL);
	check("the other, once", hits, 2);
	sigpending(&s);
	check("none pending", sigismember(&s, SIGUSR1), 0);
	errno = 0;
	s = set(SIGUSR1, 0);
	check("bad how", sigprocmask(77, &s, NULL) == -1 && errno == EINVAL, 1);

	/* sigsuspend */
	sigprocmask(SIG_BLOCK, &s, NULL);
	hits = 0;
	raise(SIGUSR1);
	errno = 0;
	check("sigsuspend, already there", sigsuspend(&none), -1);
	check("... EINTR", errno, EINTR);
	check("... handled", hits, 1);
	later(SIGUSR1, 200);
	check("sigsuspend, later", sigsuspend(&none), -1);
	check("... handled", hits, 2);
	sigprocmask(SIG_BLOCK, NULL, &old);
	check("... the mask is back", sigismember(&old, SIGUSR1), 1);
	wait(&st);

	/* sigwait: no handler runs */
	later(SIGUSR1, 200);
	n = 0;
	check("sigwait", sigwait(&s, &n), 0);
	check("... which", n, SIGUSR1);
	check("... no handler", hits, 2);
	wait(&st);
	t.tv_sec = 0;
	t.tv_nsec = 100000000;
	errno = 0;
	check("sigtimedwait", sigtimedwait(&s, NULL, &t), -1);
	check("... EAGAIN", errno, EAGAIN);
	sigprocmask(SIG_SETMASK, &none, NULL);

	/* sigaction */
	sigaction(SIGUSR1, NULL, &o);
	check("sigaction asks", o.sa_handler == hit, 1);
	memset(&a, 0, sizeof a);
	a.sa_handler = nested;
	a.sa_mask = set(SIGUSR2, 0);
	sigaction(SIGUSR1, &a, &o);
	check("the old one", o.sa_handler == hit, 1);
	sigaction(SIGUSR1, NULL, &o);
	check("the new one", o.sa_handler == nested && sigismember(&o.sa_mask, SIGUSR2), 1);
	hits = 0;
	raise(SIGUSR1);
	check("a handler does not interrupt itself", deepest, 1);
	check("... and comes again", hits, 4);
	a.sa_handler = hit;
	a.sa_flags = SA_RESETHAND;
	sigaction(SIGUSR1, &a, NULL);
	raise(SIGUSR1);
	sigaction(SIGUSR1, NULL, &o);
	check("SA_RESETHAND", o.sa_handler == SIG_DFL, 1);
	a.sa_sigaction = withinfo;
	a.sa_flags = SA_SIGINFO;
	sigaction(SIGUSR1, &a, NULL);
	raise(SIGUSR1);
	check("SA_SIGINFO", info, 1);
	errno = 0;
	check("not for SIGKILL", sigaction(SIGKILL, &a, NULL) == -1 && errno == EINVAL, 1);

	/* out of a handler, more often than handlers can nest */
	a.sa_handler = jump;
	a.sa_flags = 0;
	sigaction(SIGUSR1, &a, NULL);
	for(st = n = 0; n < 50; n++)
		if(sigsetjmp(env, 1) == 0)
			raise(SIGUSR1);
		else
			st++;
	check("siglongjmp unblocks it", st, 50);

	/* a fork() */
	s = set(SIGTERM, 0);
	sigprocmask(SIG_BLOCK, &s, NULL);
	raise(SIGTERM);
	if((pid = fork()) == 0) {
		sigpending(&s);
		if(sigismember(&s, SIGTERM))
			_exit(1);
		sigprocmask(SIG_BLOCK, NULL, &s);
		if(!sigismember(&s, SIGTERM))
			_exit(2);
		raise(SIGTERM);
		sigprocmask(SIG_SETMASK, &none, NULL);
		_exit(3);
	}
	waitpid(pid, &st, 0);
	check("a child: the mask and nothing pending", WIFSIGNALED(st) ? WTERMSIG(st) : -WEXITSTATUS(st), SIGTERM);
	signal(SIGTERM, SIG_IGN);
	sigprocmask(SIG_SETMASK, &none, NULL);
	check("ignored when it is unblocked", 1, 1);
	if((pid = fork()) == 0) {
		s = set(SIGABRT, 0);
		sigprocmask(SIG_BLOCK, &s, NULL);
		signal(SIGABRT, SIG_IGN);
		abort();
	}
	waitpid(pid, &st, 0);
	check("abort() all the same", WIFSIGNALED(st) ? WTERMSIG(st) : -1, SIGABRT);

	/* threads */
	s = set(SIGUSR2, 0);
	sigprocmask(SIG_BLOCK, &s, NULL);
	pthread_create(&th, NULL, thr, NULL);
	pthread_join(th, NULL);
	sigprocmask(SIG_BLOCK, NULL, &old);
	check("the thread's own is its own", sigismember(&old, SIGUSR1)*2 + sigismember(&old, SIGUSR2), 1);

	printf("%d failure(s)\n", fail);
	return fail;
}
