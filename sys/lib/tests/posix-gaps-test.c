/*
 * posix-gaps-test.c -- the libap entries of docs/releases/0.6.md's open
 * list that said "not measured", one section each.
 *
 * They were recorded while reading source on a host with no Plan 9 to
 * ask.  With 9front running beside the tree (docs/notes/local-9front.md)
 * asking is cheap, so here are the questions: posix_spawnp and its
 * envp, waitpid(WNOHANG), strtol at LONG_MIN, what mktime writes back,
 * strftime %s, unlink of a directory, FIONREAD and the link count fts
 * computes with.
 *
 *   gcc -Wall -o posix-gaps-test posix-gaps-test.c
 *   pcc -o posix-gaps-test posix-gaps-test.c && ./posix-gaps-test
 *
 * Exit status is the number of failures; 99 is the alarm.  WNOHANG is
 * the section that can block, so it is the last.
 */
#define _GNU_SOURCE
#define _BSD_EXTENSION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <sys/mman.h>
#include <syslog.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <fts.h>

extern char **environ;
static int fails;
static const char *doing = "start";

static void
ok(const char *what, long long got, long long want)
{
	printf("%s  %s: got %lld, want %lld\n",
		got == want ? "PASS" : "FAIL", what, got, want);
	if(got != want)
		fails++;
}

static void
onalarm(int sig)
{
	(void)sig;
	printf("FAIL  BLOCKED in: %s\n", doing);
	fflush(stdout);
	_exit(99);
}

static void
tstrtol(void)
{
	char b[64], *e;
	long v;
	unsigned long u;

	printf("--- 1. strtol and strtoul at their limits ---\n");
	sprintf(b, "%ld", LONG_MIN);
	errno = 0;
	v = strtol(b, &e, 10);
	ok("strtol(LONG_MIN)", v, LONG_MIN);
	ok("  is no ERANGE", errno, 0);
	sprintf(b, "%ld", LONG_MAX);
	errno = 0;
	ok("strtol(LONG_MAX)", strtol(b, &e, 10), LONG_MAX);
	ok("  is no ERANGE", errno, 0);
	/* one past each, and values that wrap to something plausible */
	sprintf(b, "%lu", (unsigned long)LONG_MAX + 1);
	errno = 0;
	ok("strtol(LONG_MAX+1)", strtol(b, &e, 10), LONG_MAX);
	ok("  is ERANGE", errno, ERANGE);
	sprintf(b, "-%lu", (unsigned long)LONG_MAX + 2);
	errno = 0;
	ok("strtol(LONG_MIN-1)", strtol(b, &e, 10), LONG_MIN);
	ok("  is ERANGE", errno, ERANGE);
	/* ULONG_MAX+1 times 3, whose low word is small */
	sprintf(b, "3%0*d", (int)(sizeof(long)*2), 5);
	errno = 0;
	ok("strtol(0x3<0..>5, 16)", strtol(b, &e, 16), LONG_MAX);
	ok("  is ERANGE", errno, ERANGE);
	ok("  and ends after the digits", *e, 0);
	errno = 0;
	u = strtoul(b, &e, 16);
	ok("strtoul of the same is ULONG_MAX", u == ULONG_MAX, 1);
	ok("  is ERANGE", errno, ERANGE);
	sprintf(b, "%lu", ULONG_MAX);
	errno = 0;
	u = strtoul(b, &e, 10);
	ok("strtoul(ULONG_MAX)", u == ULONG_MAX, 1);
	ok("  is no ERANGE", errno, 0);
	/* a wrap that lands ABOVE the old value is still a wrap */
	sprintf(b, "%lu0", ULONG_MAX / 4 + 1);
	errno = 0;
	u = strtoul(b, &e, 10);
	ok("strtoul((ULONG_MAX/4+1) * 10) is ULONG_MAX", u == ULONG_MAX, 1);
	ok("  is ERANGE", errno, ERANGE);
}

static void
tmktime(void)
{
	struct tm tm, l;
	time_t t, back;
	char b[64];
	int i;
	static const long long when[] = {
		1700000000, 1720000000,		/* winter, summer */
		4102444800LL, -86400, -1000000000, 0 };

	printf("--- 2. mktime writes the whole struct back ---\n");
	for(i = 0; i < (int)(sizeof when/sizeof when[0]); i++){
		t = when[i];
		l = *localtime(&t);
		tm = l;
		tm.tm_isdst = -1;
		tm.tm_gmtoff = 12345;
		tm.tm_zone = "junk";
		tm.tm_wday = tm.tm_yday = 0;
		errno = 0;
		back = mktime(&tm);
		printf("  %lld:\n", (long long)t);
		ok("  the time", back, t);
		ok("  tm_isdst", tm.tm_isdst, l.tm_isdst);
		ok("  tm_gmtoff", tm.tm_gmtoff, l.tm_gmtoff);
		ok("  tm_zone", strcmp(tm.tm_zone, l.tm_zone), 0);
		ok("  tm_wday", tm.tm_wday, l.tm_wday);
		ok("  tm_yday", tm.tm_yday, l.tm_yday);
	}
	/* a tm_zone nobody set, as gnulib passes; %s must not follow it */
	t = 1700000000;
	tm = *localtime(&t);
	tm.tm_zone = (char*)0x834383635LL;
	strftime(b, sizeof b, "%s", &tm);
	ok("strftime %s", atoll(b), 1700000000);
}

static void
tunlink(void)
{
	struct stat st;
	FTS *f;
	FTSENT *p;
	char *av[2];
	int e, r, n;

	printf("--- 3. unlink of a directory, and fts ---\n");
	mkdir("pgt.d", 0777);
	errno = 0;
	r = unlink("pgt.d");
	e = errno;
	ok("unlink(dir) fails", r, -1);
	ok("  with EPERM or EISDIR", e == EPERM || e == EISDIR, 1);
	ok("  and the directory is still there", stat("pgt.d", &st), 0);
	mkdir("pgt.d", 0777);
	mkdir("pgt.d/a", 0777);
	mkdir("pgt.d/a/b", 0777);
	mkdir("pgt.d/c", 0777);
	close(open("pgt.d/a/f", O_CREAT|O_WRONLY, 0666));
	av[0] = "pgt.d";
	av[1] = NULL;
	n = 0;
	f = fts_open(av, FTS_PHYSICAL, NULL);
	while((p = fts_read(f)) != NULL)
		n += p->fts_info == FTS_D ? 100 : p->fts_info == FTS_F ? 1 : 0;
	fts_close(f);
	ok("fts_read sees 4 directories and 1 file", n, 401);
	n = 0;
	f = fts_open(av, FTS_PHYSICAL|FTS_NOSTAT, NULL);
	while((p = fts_read(f)) != NULL)
		n += p->fts_info == FTS_D;
	fts_close(f);
	ok("and with FTS_NOSTAT all 4 directories", n, 4);
	unlink("pgt.d/a/f");
	rmdir("pgt.d/a/b");
	rmdir("pgt.d/a");
	rmdir("pgt.d/c");
	ok("remove(dir) works on a directory", remove("pgt.d"), 0);
}

static void
tfionread(void)
{
	struct { int before, n, after; } s;
	int p[2];

	printf("--- 4. FIONREAD stores an int ---\n");
	s.before = s.after = 0x5a5a5a5a;
	s.n = -1;
	pipe(p);
	write(p[1], "hello", 5);
	usleep(20000);
	ok("ioctl", ioctl(p[0], FIONREAD, &s.n), 0);
	ok("  bytes in the pipe", s.n, 5);
	ok("  the neighbours are untouched",
		s.before == 0x5a5a5a5a && s.after == 0x5a5a5a5a, 1);
	close(p[0]);
	close(p[1]);
}

/* what the child finds in $PGT, as its exit status */
static int
spawned(int usepath, const char *self, char **env)
{
	char *av[] = { (char*)self, "child", NULL };
	pid_t pid;
	int r, st;

	r = usepath ? posix_spawnp(&pid, self, NULL, NULL, av, env)
		: posix_spawn(&pid, self, NULL, NULL, av, env);
	if(r != 0)
		return -r;
	waitpid(pid, &st, 0);
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1000;
}

static void
tspawn(const char *self)
{
	char *env[] = { "PGT=7", NULL };
	char dir[1024], path[2048];

	printf("--- 5. posix_spawnp gives the child envp ---\n");
	setenv("PGT", "3", 1);
	ok("posix_spawn, envp", spawned(0, self, env), 7);
	ok("posix_spawn, environ", spawned(0, self, environ), 3);
	getcwd(dir, sizeof dir);
	snprintf(path, sizeof path, "%s:%s", dir, getenv("PATH"));
	setenv("PATH", path, 1);
	self = strrchr(self, '/') ? strrchr(self, '/') + 1 : self;
	ok("posix_spawnp, envp", spawned(1, self, env), 7);
	ok("posix_spawnp, environ", spawned(1, self, environ), 3);
}

static void
twnohang(void)
{
	pid_t slow, quick, r;
	int st, i;

	printf("--- 6. WNOHANG never blocks ---\n");
	alarm(20);
	if((slow = fork()) == 0){
		sleep(60);
		_exit(0);
	}
	doing = "waitpid(slow, WNOHANG), nothing has exited";
	ok("nothing yet", waitpid(slow, &st, WNOHANG), 0);
	if((quick = fork()) == 0)
		_exit(5);
	usleep(500000);
	doing = "waitpid(slow, WNOHANG) with ANOTHER child's status waiting";
	ok("another child has exited: still 0",
		waitpid(slow, &st, WNOHANG), 0);
	doing = "waitpid(-1, WNOHANG)";
	r = waitpid(-1, &st, WNOHANG);
	ok("and that one can still be collected", r == quick, 1);
	ok("  with its status", WIFEXITED(st) ? WEXITSTATUS(st) : -1, 5);
	kill(slow, SIGKILL);
	doing = "waitpid(slow)";
	for(i = 0; (r = waitpid(slow, &st, WNOHANG)) == 0 && i < 100; i++)
		usleep(20000);
	ok("the slow one, killed", r == slow, 1);
	doing = "waitpid(slow, WNOHANG), collected already";
	errno = 0;
	ok("a child already collected is an error",
		waitpid(slow, &st, WNOHANG), -1);
	ok("  ECHILD", errno, ECHILD);
	doing = "waitpid(-1, WNOHANG), no children";
	errno = 0;
	ok("no children at all is an error", waitpid(-1, &st, WNOHANG), -1);
	ok("  ECHILD", errno, ECHILD);
	doing = "wait(), no children";
	errno = 0;
	ok("wait() without children", wait(&st), -1);
	ok("  ECHILD", errno, ECHILD);
	/* bash does this after every command; each look went through /proc */
	doing = "waitpid(-1, WNOHANG), 5000 times";
	alarm(20);
	for(i = 0, r = -1; i < 5000 && r == -1; i++)
		r = waitpid(-1, &st, WNOHANG);
	ok("no children, 5000 times", r, -1);
	doing = "a child after that";
	if((quick = fork()) == 0){
		usleep(200000);
		_exit(6);
	}
	ok("a child after that is seen", waitpid(-1, &st, WNOHANG), 0);
	ok("  and collected", waitpid(-1, &st, 0) == quick, 1);
	ok("  with its status", WIFEXITED(st) ? WEXITSTATUS(st) : -1, 6);
	ok("  once", waitpid(-1, &st, WNOHANG), -1);
}

static void
tself(void)
{
	int p[2];
	char *t;

	printf("--- 7. what is ours already, and what is no terminal ---\n");
	ok("setuid to our own", setuid(getuid()), 0);
	ok("setgid", setgid(getgid()), 0);
	ok("seteuid", seteuid(geteuid()), 0);
	ok("setegid", setegid(getegid()), 0);
	ok("setreuid(-1, ours)", setreuid(-1, geteuid()), 0);
	errno = 0;
	ok("isatty(10024)", isatty(10024), 0);
	ok("... is EBADF", errno == EBADF, 1);
	pipe(p);
	errno = 0;
	t = ttyname(p[0]);
	ok("ttyname of a pipe", t == NULL, 1);
	ok("... is ENOTTY", errno == ENOTTY, 1);
	errno = 0;
	ok("pathconf where nothing is", pathconf("/tmp/no such file", _PC_NAME_MAX), -1);
	ok("... is ENOENT", errno == ENOENT, 1);
	ok("pathconf of /tmp", pathconf("/tmp", _PC_NAME_MAX) > 13, 1);
	close(p[0]);
	close(p[1]);
}

static void
tchown(void)
{
	char *f = "/tmp/pgap.chown";
	struct stat a, b;
	struct rusage r;
	volatile double x = 1;
	int fd, i;

	printf("--- 8. chown and getrusage ---\n");
	fd = open(f, O_CREAT|O_RDWR|O_TRUNC, 0644);
	stat(f, &a);
	ok("chown(-1, -1)", chown(f, -1, -1), 0);
	ok("chgrp to its own", chown(f, -1, a.st_gid), 0);
	ok("fchown to its own", fchown(fd, a.st_uid, a.st_gid), 0);
	stat(f, &b);
	ok("... changes nothing", a.st_uid == b.st_uid && a.st_gid == b.st_gid, 1);
	close(fd);
	unlink(f);
	errno = 0;
	ok("chown of no file", chown(f, -1, 30000), -1);
	ok("... is ENOENT", errno == ENOENT, 1);
	for(i = 0; i < 60000000; i++)
		x = x*1.0000001;
	ok("getrusage", getrusage(RUSAGE_SELF, &r), 0);
	ok("... has our time", r.ru_utime.tv_sec*1000000. + r.ru_utime.tv_usec > 10000, 1);
}

static void
tick(int sig)
{
	(void)sig;
}

static void
tmore(void)
{
	char *f = "/tmp/pgap.file", b[200];
	struct timespec ts, rem;
	struct stat st;
	char *big;
	int fd, p[2], n, e;

	printf("--- 9. from php's tests ---\n");
	fd = open(f, O_CREAT|O_RDWR|O_TRUNC, 0644);
	write(fd, "0123456789", 10);
	ok("ftruncate", ftruncate(fd, 7), 0);
	close(fd);
	fd = open(f, O_RDONLY);
	errno = 0;
	ok("ftruncate of a file open for reading", ftruncate(fd, 3), -1);
	ok("... is EINVAL", errno == EINVAL, 1);
	stat(f, &st);
	ok("... and nothing is cut", st.st_size, 7);
	errno = 0;
	ok("mmap of nothing", mmap(0, 0, PROT_READ, MAP_PRIVATE, fd, 0) == MAP_FAILED, 1);
	ok("... is EINVAL", errno == EINVAL, 1);
	close(fd);

	ts.tv_sec = 0;
	ts.tv_nsec = 1000000000;
	errno = 0;
	ok("nanosleep of 10^9 ns", nanosleep(&ts, 0), -1);
	ok("... is EINVAL", errno == EINVAL, 1);
	ts.tv_sec = 3;
	ts.tv_nsec = 0;
	rem.tv_sec = 99;
	signal(SIGALRM, tick);
	alarm(1);
	ok("nanosleep and an alarm", nanosleep(&ts, &rem), -1);
	ok("... is EINTR", errno == EINTR, 1);
	ok("... with some 2 s left", rem.tv_sec == 1 || rem.tv_sec == 2, 1);

	mkdir("/tmp/pgap.d1", 0755);
	rmdir("/tmp/pgap.d2");
	ok("rename d1/ to d2", rename("/tmp/pgap.d1/", "/tmp/pgap.d2"), 0);
	ok("... is there", stat("/tmp/pgap.d2", &st), 0);
	ok("rename d2 to d1//", rename("/tmp/pgap.d2", "/tmp/pgap.d1//"), 0);
	ok("rmdir", rmdir("/tmp/pgap.d1"), 0);
	errno = 0;
	ok("rename file/", rename("/tmp/pgap.file/", "/tmp/pgap.d2"), -1);
	ok("... is ENOTDIR", errno == ENOTDIR, 1);
	unlink(f);

	/* a message longer than any buffer, and to stderr */
	big = malloc(5000);
	memset(big, 'x', 4999);
	big[4999] = 0;
	pipe(p);
	e = dup(2);
	dup2(p[1], 2);
	openlog("pgap", LOG_PERROR|LOG_PID, LOG_USER);
	syslog(LOG_INFO, "hello %d", 42);
	n = read(p[0], b, sizeof b - 1);
	syslog(LOG_INFO, "%s", big);
	closelog();
	dup2(e, 2);
	b[n > 0? n: 0] = 0;
	ok("syslog to stderr", strncmp(b, "pgap[", 5) == 0 && strstr(b, "]: hello 42\n") != 0, 1);
	n = read(p[0], big, 4999);
	ok("... and one too long", n > 1000, 1);
}

int
main(int argc, char **argv)
{
	if(argc > 1)
		return getenv("PGT") ? atoi(getenv("PGT")) : 0;
	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, onalarm);
	tstrtol();
	tmktime();
	tunlink();
	tfionread();
	tspawn(argv[0]);
	twnohang();
	tself();
	tchown();
	tmore();
	printf("%d failure(s)\n", fails);
	return fails;
}
