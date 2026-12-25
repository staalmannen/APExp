/*
 * posix-names-test: the POSIX functions 0.8 added to libap, each asked for
 * one thing it must do.  They were missing, so a program that uses one did
 * not link; three were even declared (atanl, ftw, ttyname_r).
 *
 *	pcc -o posix-names-test posix-names-test.c && ./posix-names-test
 *	gcc -o t posix-names-test.c -lm -lpthread	(0 failures there too)
 *
 * strxfrm is here for another reason: libap had two of them in files of one
 * name, and the one the archive kept did not terminate its result.
 */
#ifndef __Plan9__
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <wchar.h>
#include <wctype.h>
#include <ctype.h>
#include <locale.h>
#include <inttypes.h>
#include <math.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <ftw.h>
#include <signal.h>
#include <sched.h>
#include <pthread.h>
#include <syslog.h>
#include <time.h>
#include <wordexp.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/resource.h>

static int nfail;

static void
ok(int c, const char *s)
{
	printf("%s: %s\n", c? "PASS": "FAIL", s);
	fflush(stdout);
	if(!c)
		nfail++;
}

static int
vs(const char *s, const char *fmt, ...)
{
	va_list a;
	int n;

	va_start(a, fmt);
	n = vsscanf(s, fmt, a);
	va_end(a);
	return n;
}

static int
v(const char *fmt, ...)
{
	va_list a;
	int n;

	va_start(a, fmt);
	n = vscanf(fmt, a);
	va_end(a);
	return n;
}

static void
tstdio(void)
{
	char w[20], buf[8], *p;
	wchar_t *wp;
	size_t n;
	FILE *f;
	int i, j, fd[2], old;

	i = 0;
	ok(vs("12 abc", "%d %s", &i, w) == 2 && i == 12 && strcmp(w, "abc") == 0, "vsscanf");

	fflush(stdout);
	old = dup(0);
	i = pipe(fd);
	i = write(fd[1], "34 56\n", 6);
	close(fd[1]);
	dup2(fd[0], 0);
	close(fd[0]);
	i = j = 0;
	ok(v("%d %d", &i, &j) == 2 && i == 34 && j == 56, "vscanf");
	dup2(old, 0);
	close(old);

	unsetenv("TMPDIR");
	p = tempnam("/tmp", "abcdefgh");
	ok(p != NULL && strncmp(p, "/tmp/abcde", 10) == 0 && access(p, F_OK) != 0, "tempnam: 5 of the prefix, not there");
	free(p);
	p = tempnam("/no/such/place", "x");
	ok(p != NULL && strncmp(p, "/tmp/x", 6) == 0, "tempnam: a directory that is not there");
	free(p);
	setenv("TMPDIR", "/", 1);
	p = tempnam("/tmp", "x");
	ok(p != NULL && (access("/", W_OK) != 0 || strncmp(p, "//x", 3) == 0 || strncmp(p, "/x", 2) == 0), "tempnam: TMPDIR is first");
	free(p);
	unsetenv("TMPDIR");

	setlocale(LC_ALL, "C.UTF-8");
	wp = NULL;
	n = 99;
	f = open_wmemstream(&wp, &n);
	ok(f != NULL, "open_wmemstream");
	if(f != NULL){
		fputws(L"a\u00e9\u20ac", f);
		fflush(f);
		ok(n == 3 && wcscmp(wp, L"a\u00e9\u20ac") == 0, "open_wmemstream: fputws, fflush");
		for(i = 0; i < 9000; i++)
			fputwc(L'\u20ac', f);
		fwprintf(f, L"%d", 42);
		fclose(f);
		for(i = 3; i < 9003 && wp[i] == L'\u20ac'; i++)
			;
		ok(n == 9005 && i == 9003 && wcscmp(wp+9003, L"42") == 0, "open_wmemstream: past its buffer");
		free(wp);
	}

	memset(buf, 'x', sizeof buf);
	ok(strxfrm(buf, "abc", sizeof buf) == 3 && strcmp(buf, "abc") == 0, "strxfrm terminates");
}

static void
tnum(void)
{
	wchar_t *e;
	unsigned short x[3] = { 1, 2, 3 }, c[7] = { 1, 2, 3, 5, 0, 0, 7 }, *o;
	unsigned int s, a, b;
	double d;
	int i;
	char o1[] = "ro,size=10,bad", *opt, *val;
	char *const keys[] = { "ro", "size", NULL };

	ok(wcstoimax(L" -9000000000z", &e, 10) == -9000000000LL && *e == L'z', "wcstoimax");
	ok(wcstoumax(L"0xffffffffffffffff", &e, 0) == 0xffffffffffffffffULL && *e == 0, "wcstoumax");
	d = atanl(1.0L);
	ok(fabs(d - 0.78539816339744830962) < 1e-15, "atanl");

	/* glibc's numbers; POSIX gives the formula, so they are everybody's */
	srand48(42);
	ok(lrand48() == 1598855263L && mrand48() == 1471891643L, "srand48, lrand48, mrand48");
	srand48(1);
	ok(fabs(drand48() - 0.0416303447718782) < 1e-15, "drand48");
	ok(nrand48(x) == 949179875L, "nrand48");
	ok(jrand48(x) == 1130126687L, "jrand48");
	d = erand48(x);
	ok(fabs(d - 0.65413825286481853) < 1e-15, "erand48");
	x[0] = 1; x[1] = 2; x[2] = 3;
	o = seed48(x);
	ok(o != NULL && lrand48() == 949179875L, "seed48");
	lcong48(c);
	ok(lrand48() == 491525L, "lcong48");
	srand48(42);
	ok(lrand48() == 1598855263L, "srand48 undoes lcong48");

	s = 5; a = rand_r(&s); b = rand_r(&s);
	s = 5;
	ok(rand_r(&s) == a && rand_r(&s) == b && a != b, "rand_r");
	for(i = 0; i < 10000; i++)
		if((a = rand_r(&s)) > RAND_MAX)
			break;
	ok(i == 10000, "rand_r: up to RAND_MAX");

	opt = o1;
	ok(getsubopt(&opt, keys, &val) == 0 && val == NULL, "getsubopt: a word");
	ok(getsubopt(&opt, keys, &val) == 1 && val != NULL && strcmp(val, "10") == 0, "getsubopt: word=value");
	ok(getsubopt(&opt, keys, &val) == -1 && *opt == 0, "getsubopt: unknown, and the end");
}

static int nfile, ndir;

static int
walk(const char *p, const struct stat *st, int type)
{
	(void)p; (void)st;
	if(type == FTW_F) nfile++;
	if(type == FTW_D) ndir++;
	return 0;
}

static void
tfile(void)
{
	char d[64], f[80], buf[64];
	struct stat st;
	int fd, i;

	snprintf(d, sizeof d, "/tmp/pn%d", (int)getpid());
	snprintf(f, sizeof f, "%s/f", d);
	mkdir(d, 0777);
	fd = open(f, O_RDWR|O_CREAT, 0666);
	i = write(fd, "abc", 3);
	(void)i;

	ok(ftw(d, walk, 4) == 0 && nfile == 1 && ndir == 1, "ftw");

	ok(posix_fallocate(fd, 0, 20000) == 0 && fstat(fd, &st) == 0 && st.st_size == 20000, "posix_fallocate makes it longer");
	ok(pread(fd, buf, 4, 0) == 4 && memcmp(buf, "abc", 4) == 0, "posix_fallocate keeps what is there");
	ok(posix_fallocate(fd, 0, 10) == 0 && fstat(fd, &st) == 0 && st.st_size == 20000, "posix_fallocate never shorter");
	ok(posix_fallocate(fd, -1, 10) == EINVAL && posix_fallocate(fd, 0, 0) == EINVAL, "posix_fallocate: EINVAL");
	ok(posix_fallocate(99, 0, 10) == EBADF, "posix_fallocate: EBADF");
	ok(posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL) == 0, "posix_fadvise");
	ok(posix_fadvise(fd, 0, 0, 77) == EINVAL && posix_fadvise(99, 0, 0, 0) == EBADF, "posix_fadvise: errors");

	lseek(fd, 0, SEEK_SET);
	ok(lockf(fd, F_TEST, 0) == 0 && lockf(fd, F_TLOCK, 0) == 0
		&& lockf(fd, F_LOCK, 0) == 0 && lockf(fd, F_ULOCK, 0) == 0, "lockf");
	errno = 0;
	ok(lockf(fd, 77, 0) == -1 && errno == EINVAL, "lockf: EINVAL");
	errno = 0;
	ok(lockf(99, F_LOCK, 0) == -1 && errno == EBADF, "lockf: EBADF");
	sync();

	errno = 0;
	ok(ttyname_r(fd, buf, sizeof buf) == ENOTTY, "ttyname_r: a file is no terminal");
	errno = 0;
	ok(sockatmark(fd) == -1 && errno == ENOTTY, "sockatmark: a file");
	i = socket(AF_INET, SOCK_STREAM, 0);
	if(i >= 0){
		ok(sockatmark(i) == 0, "sockatmark: a socket");
		close(i);
	}
	close(fd);
	unlink(f);
	rmdir(d);
}

static volatile int caught;

static void
hand(int s)
{
	caught = s;
}

static double
now(void)
{
	struct timeval t;

	gettimeofday(&t, 0);
	return t.tv_sec + t.tv_usec/1e6;
}

static void
tproc(char *argv0)
{
	siginfo_t si;
	pid_t pid, pid2;
	int st, fd, p[2], n, old;
	char *av[] = { "x", "exec", NULL }, *ev[] = { "PN=yes", NULL };
	char buf[10];
	sigset_t set, empty;
	struct timespec ts;
	struct sigaction sa;
	fd_set r;
	double t;

	fflush(stdout);
	if((pid = fork()) == 0)
		_exit(7);
	memset(&si, 0xff, sizeof si);
	ok(waitid(P_PID, pid, &si, WEXITED|WNOWAIT) == 0 && si.si_pid == pid
		&& si.si_code == CLD_EXITED && si.si_status == 7 && si.si_signo == SIGCHLD, "waitid: WNOWAIT");
	memset(&si, 0xff, sizeof si);
	ok(waitid(P_ALL, 0, &si, WEXITED) == 0 && si.si_pid == pid && si.si_status == 7, "waitid: and it is still there");
	errno = 0;
	ok(waitid(P_ALL, 0, &si, WEXITED) == -1 && errno == ECHILD, "waitid: ECHILD");
	errno = 0;
	ok(waitid(P_ALL, 0, &si, 0) == -1 && errno == EINVAL, "waitid: EINVAL");
	if((pid = fork()) == 0){
		sleep(30);
		_exit(0);
	}
	si.si_pid = 99;
	ok(waitid(P_PID, pid, &si, WEXITED|WNOHANG) == 0 && si.si_pid == 0, "waitid: WNOHANG");
	kill(pid, SIGKILL);
	ok(waitid(P_PID, pid, &si, WEXITED) == 0 && si.si_code == CLD_KILLED && si.si_status == SIGKILL, "waitid: killed");

	/* two in a group of their own, and one of them leads it */
	if((pid = fork()) == 0){
		setpgid(0, getpid());
		sleep(30);
		_exit(0);
	}
	setpgid(pid, pid);
	if((pid2 = fork()) == 0){
		setpgid(0, pid);
		sleep(30);
		_exit(0);
	}
	setpgid(pid2, pid);
	ok(killpg(pid, SIGKILL) == 0, "killpg");
	t = now();
	waitpid(pid, &st, 0);
	waitpid(pid2, &st, 0);
	ok(now() - t < 10 && WIFSIGNALED(st), "killpg: both are gone, and we are not");

	fd = open(argv0, O_RDONLY);
	st = pipe(p);
	if((pid = fork()) == 0){
		dup2(p[1], 1);
		fexecve(fd, av, ev);
		_exit(1);
	}
	close(p[1]);
	close(fd);
	n = read(p[0], buf, sizeof buf);
	close(p[0]);
	waitpid(pid, &st, 0);
	ok(n == 3 && memcmp(buf, "yes", 3) == 0 && WEXITSTATUS(st) == 3, "fexecve");
	errno = 0;
	ok(fexecve(99, av, ev) == -1 && (errno == EBADF || errno == EINVAL), "fexecve: EBADF");

	fflush(stdout);
	if((pid = fork()) == 0){
		if(setsid() < 0 || getsid(0) != getpid())
			_exit(1);
		_exit(0);
	}
	waitpid(pid, &st, 0);
	ok(st == 0, "getsid after setsid");
	if((pid = fork()) == 0)
		_exit(setpgrp() < 0 || getpgrp() != getpid());
	waitpid(pid, &st, 0);
	ok(st == 0, "setpgrp");

	if((pid = fork()) == 0){
		errno = 0;
		n = getpriority(PRIO_PROCESS, 0);
		if(errno != 0 || setpriority(PRIO_PROCESS, 0, n+3) < 0)
			_exit(1);
		_exit(getpriority(PRIO_PROCESS, getpid()) != n+3);
	}
	waitpid(pid, &st, 0);
	ok(st == 0, "getpriority, setpriority");
	errno = 0;
	ok(getpriority(77, 0) == -1 && errno == EINVAL, "getpriority: EINVAL");

	old = setlogmask(LOG_UPTO(LOG_ERR));
	ok(setlogmask(0) == LOG_UPTO(LOG_ERR) && setlogmask(old) == LOG_UPTO(LOG_ERR), "setlogmask");

	/* pselect */
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = hand;
	sigaction(SIGUSR1, &sa, NULL);
	sigemptyset(&empty);
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	sigprocmask(SIG_BLOCK, &set, NULL);
	st = pipe(p);
	FD_ZERO(&r);
	FD_SET(p[0], &r);
	ts.tv_sec = 0;
	ts.tv_nsec = 150000000;
	t = now();
	ok(pselect(p[0]+1, &r, NULL, NULL, &ts, &empty) == 0 && now()-t > 0.14 && now()-t < 3, "pselect: the time is up");
	kill(getpid(), SIGUSR1);
	FD_SET(p[0], &r);
	errno = 0;
	ok(caught == 0 && pselect(p[0]+1, &r, NULL, NULL, NULL, &empty) == -1 && errno == EINTR
		&& caught == SIGUSR1, "pselect: a signal that was held back");
	sigprocmask(SIG_BLOCK, NULL, &empty);
	ok(sigismember(&empty, SIGUSR1) == 1, "pselect: the mask is as it was");
	sigemptyset(&empty);
	caught = 0;
	if((pid = fork()) == 0){
		usleep(300000);
		kill(getppid(), SIGUSR1);
		_exit(0);
	}
	FD_ZERO(&r);
	FD_SET(p[0], &r);
	errno = 0;
	ok(pselect(p[0]+1, &r, NULL, NULL, NULL, &empty) == -1 && errno == EINTR, "pselect: a signal that comes later");
	waitpid(pid, &st, 0);
	st = write(p[1], "x", 1);
	FD_ZERO(&r);
	FD_SET(p[0], &r);
	ok(pselect(p[0]+1, &r, NULL, NULL, NULL, &empty) == 1 && FD_ISSET(p[0], &r), "pselect: something to read");
	ts.tv_nsec = -1;
	errno = 0;
	ok(pselect(0, NULL, NULL, NULL, &ts, NULL) == -1 && errno == EINVAL, "pselect: EINVAL");
	close(p[0]);
	close(p[1]);
	sigprocmask(SIG_UNBLOCK, &set, NULL);

	{
		clockid_t c;

		ok(clock_getcpuclockid(0, &c) == 0 && clock_gettime(c, &ts) == 0, "clock_getcpuclockid");
		for(t = now(); now()-t < 0.1; )
			;
		n = ts.tv_sec*1000 + ts.tv_nsec/1000000;
		clock_gettime(c, &ts);
		ok(ts.tv_sec*1000 + ts.tv_nsec/1000000 - n >= 40, "CLOCK_PROCESS_CPUTIME_ID goes on");
	}
}

static void
tloc(void)
{
	locale_t l, o;

	l = newlocale(LC_ALL_MASK, "C", (locale_t)0);
	ok(l != (locale_t)0, "newlocale");
	ok(uselocale((locale_t)0) == LC_GLOBAL_LOCALE, "uselocale: the global one first");
	o = uselocale(l);
	ok(o == LC_GLOBAL_LOCALE && uselocale((locale_t)0) == l, "uselocale: reads back");
	uselocale(LC_GLOBAL_LOCALE);
	ok(isalpha_l('a', l) && !isalpha_l('1', l) && isdigit_l('1', l) && isspace_l(' ', l)
		&& isupper_l('A', l) && islower_l('a', l) && isxdigit_l('f', l) && isalnum_l('1', l)
		&& isblank_l('\t', l) && iscntrl_l(1, l) && isgraph_l('!', l) && isprint_l(' ', l)
		&& ispunct_l('!', l), "is*_l");
	ok(tolower_l('A', l) == 'a' && toupper_l('a', l) == 'A', "tolower_l, toupper_l");
	ok(iswalpha_l(L'a', l) && towlower_l(L'A', l) == L'a' && towupper_l(L'a', l) == L'A', "wide *_l");
	ok(strcasecmp_l("aBc", "AbC", l) == 0 && strncasecmp_l("aBx", "AbC", 2, l) == 0
		&& strcoll_l("a", "b", l) < 0 && strxfrm_l(NULL, "abc", 0, l) == 3
		&& strcmp(strerror_l(ENOENT, l), strerror(ENOENT)) == 0, "str*_l");
	freelocale(l);
}

static pthread_mutex_t mu;
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static int res[4];

static void
deadline(struct timespec *t, int clock, int ms)
{
	clock_gettime(clock, t);
	t->tv_sec += ms/1000;		/* a long of 32 bits holds 2 s of ns */
	t->tv_nsec += ms%1000*1000000L;
	t->tv_sec += t->tv_nsec/1000000000;
	t->tv_nsec %= 1000000000;
}

static void*
other(void *a)
{
	struct timespec t;

	(void)a;
	deadline(&t, CLOCK_REALTIME, 100);
	res[0] = pthread_mutex_timedlock(&mu, &t);
	deadline(&t, CLOCK_REALTIME, 100);
	res[1] = pthread_rwlock_timedrdlock(&rw, &t);
	res[2] = pthread_rwlock_timedwrlock(&rw, &t);
	deadline(&t, CLOCK_REALTIME, 20000);
	res[3] = pthread_mutex_timedlock(&mu, &t);
	if(res[3] == 0)
		pthread_mutex_unlock(&mu);
	return NULL;
}

static void
tthread(void)
{
	pthread_attr_t a;
	pthread_mutexattr_t ma;
	pthread_condattr_t ca;
	pthread_cond_t cv;
	pthread_t th;
	struct sched_param sp;
	struct timespec t;
	clockid_t c;
	void *p;
	size_t n;
	int i;
	double t0;

	pthread_attr_init(&a);
	ok(pthread_attr_setguardsize(&a, 8192) == 0 && pthread_attr_getguardsize(&a, &n) == 0 && n == 8192, "guardsize");
	p = malloc(1<<20);
	ok(pthread_attr_setstack(&a, p, 1<<20) == 0 && pthread_attr_getstack(&a, &p, &n) == 0 && n == 1<<20, "stack");
	ok(pthread_attr_setinheritsched(&a, PTHREAD_EXPLICIT_SCHED) == 0
		&& pthread_attr_getinheritsched(&a, &i) == 0 && i == PTHREAD_EXPLICIT_SCHED, "inheritsched");
	ok(pthread_attr_getschedpolicy(&a, &i) == 0 && i == SCHED_OTHER
		&& pthread_attr_getschedparam(&a, &sp) == 0 && sp.sched_priority == 0
		&& pthread_attr_getscope(&a, &i) == 0 && i == PTHREAD_SCOPE_SYSTEM, "policy, priority, scope");
	pthread_attr_destroy(&a);

	pthread_mutexattr_init(&ma);
	ok(pthread_mutexattr_gettype(&ma, &i) == 0 && i == PTHREAD_MUTEX_DEFAULT
		&& pthread_mutexattr_settype(&ma, 77) == EINVAL, "mutexattr: gettype");
	pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_ERRORCHECK);
	ok(pthread_mutexattr_gettype(&ma, &i) == 0 && i == PTHREAD_MUTEX_ERRORCHECK, "mutexattr: ERRORCHECK");
	pthread_mutex_init(&mu, &ma);
	pthread_mutex_lock(&mu);
	ok(pthread_mutex_lock(&mu) == EDEADLK, "an ERRORCHECK mutex says EDEADLK");
	pthread_mutex_unlock(&mu);
	ok(pthread_mutex_unlock(&mu) == EPERM, "and EPERM when it is not locked");

	pthread_mutex_lock(&mu);
	pthread_rwlock_wrlock(&rw);
	pthread_create(&th, NULL, other, NULL);
	usleep(500000);
	pthread_rwlock_unlock(&rw);
	pthread_mutex_unlock(&mu);
	pthread_join(th, NULL);
	ok(res[0] == ETIMEDOUT, "pthread_mutex_timedlock: the time is up");
	ok(res[1] == ETIMEDOUT && res[2] == ETIMEDOUT, "pthread_rwlock_timed*lock");
	ok(res[3] == 0, "pthread_mutex_timedlock: got it");

	pthread_condattr_init(&ca);
	ok(pthread_condattr_getclock(&ca, &c) == 0 && c == CLOCK_REALTIME, "condattr: getclock");
	ok(pthread_condattr_setclock(&ca, CLOCK_MONOTONIC) == 0
		&& pthread_condattr_getclock(&ca, &c) == 0 && c == CLOCK_MONOTONIC, "condattr: setclock");
	pthread_cond_init(&cv, &ca);
	pthread_condattr_destroy(&ca);
	pthread_mutex_lock(&mu);
	deadline(&t, CLOCK_MONOTONIC, 200);
	t0 = now();
	i = pthread_cond_timedwait(&cv, &mu, &t);
	ok(i == ETIMEDOUT && now()-t0 > 0.15 && now()-t0 < 5, "a condition variable on CLOCK_MONOTONIC");
	pthread_mutex_unlock(&mu);
	ok(pthread_getschedparam(pthread_self(), &i, &sp) == 0 && i == SCHED_OTHER
		&& pthread_setschedparam(pthread_self(), i, &sp) == 0, "schedparam");
	pthread_setconcurrency(3);
	ok(pthread_getconcurrency() == 3, "concurrency");
	ok(pthread_getcpuclockid(pthread_self(), &c) == 0 && clock_gettime(c, &t) == 0, "pthread_getcpuclockid");
}

static void
tword(void)
{
	wordexp_t w;
	int r;

	setenv("PNV", "b c", 1);
	memset(&w, 0, sizeof w);
	r = wordexp("a $PNV \"$PNV\" 'x  y'", &w, 0);
	ok(r == 0 && w.we_wordc == 5 && strcmp(w.we_wordv[1], "b") == 0
		&& strcmp(w.we_wordv[3], "b c") == 0 && strcmp(w.we_wordv[4], "x  y") == 0
		&& w.we_wordv[5] == NULL, "wordexp");
	r = wordexp("$((1+2)) $(echo z)", &w, WRDE_APPEND);
	ok(r == 0 && w.we_wordc == 7 && strcmp(w.we_wordv[5], "3") == 0 && strcmp(w.we_wordv[6], "z") == 0, "wordexp: WRDE_APPEND");
	w.we_offs = 2;
	r = wordexp("q", &w, WRDE_REUSE|WRDE_DOOFFS);
	ok(r == 0 && w.we_wordc == 1 && w.we_wordv[0] == NULL && strcmp(w.we_wordv[2], "q") == 0, "wordexp: WRDE_DOOFFS");
	wordfree(&w);
	ok(wordexp("$(echo z)", &w, WRDE_NOCMD) == WRDE_CMDSUB, "wordexp: WRDE_NOCMD");
	ok(wordexp("a;b", &w, 0) == WRDE_BADCHAR, "wordexp: WRDE_BADCHAR");
	ok(wordexp("'a", &w, 0) == WRDE_SYNTAX, "wordexp: WRDE_SYNTAX");
	unsetenv("PNV");
	ok(wordexp("$PNV", &w, WRDE_UNDEF) == WRDE_BADVAL, "wordexp: WRDE_UNDEF");
	ok(wordexp("", &w, 0) == 0 && w.we_wordc == 0, "wordexp: nothing");
	wordfree(&w);
}

int
main(int argc, char **argv)
{
	if(argc == 2 && strcmp(argv[1], "exec") == 0){
		char *s = getenv("PN");
		int n = write(1, s? s: "no", s? 3: 2);
		(void)n;
		return 3;
	}
	printf("posix-names-test: starting\n");
	fflush(stdout);
	tstdio();
	tnum();
	tfile();
	tloc();
	tword();
	tproc(argv[0]);
	tthread();
	printf("%d failure(s)\n", nfail);
	return nfail;
}
