/*
 * fcntllock-test.c -- fcntl() record locks under APExp.
 *
 * ***TWO RUNS, AND BOTH ARE REQUIRED***, the `statvfs-test' reason:
 *
 *	pcc -o fcntllock-test fcntllock-test.c && ./fcntllock-test
 *	APEXP_FCNTLLOCK=strict ./fcntllock-test strict
 *
 * The first must take, test and release locks; the second must be
 * refused with EINVAL.  *A run of only the first cannot tell a working
 * switch from one that is never read.*  The `strict' argument tells the
 * test which answer to expect; the environment variable is what the
 * library reads.
 *
 * WHERE IT CAME FROM.  F_GETLK/F_SETLK/F_SETLKW all answered EINVAL, so
 * NetHack 5.0's lock_file() on `perm' retried ten times and gave up
 * with "Some other process has an unnatural grip" -- on a file nobody
 * held, with mode 777, because the call never looked at the file.  The
 * stub-answers-FAILURE family.  `lib/ap/fcntl/fcntl.c' has the argument
 * and the cost: locks are ACCEPTED AND NOT ENFORCED.
 *
 * Section 3 is NetHack's own sequence.  Nothing here asserts that a
 * second process is excluded, because on APExp it is not -- asserting
 * the cost away would be asserting the answer rather than the rule.
 *
 * THE gcc CONTROL drops the version marker and the strict section:
 *
 *	gcc -DHOSTCHECK -o fcntllock-host fcntllock-test.c && ./fcntllock-host
 *
 * Every section-1 to 3 assertion is a POSIX rule glibc also satisfies
 * (F_GETLK does not report a conflict with the caller's OWN lock), so
 * a failure there on the host is this file's bug.
 *
 * Prints PASS/FAIL per case; exit status is the failure count.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#ifndef HOSTCHECK
extern int _fcntllockmark(void);
#endif

static int failures;

static void
check(int ok, char *what)
{
	if(ok)
		printf("  PASS %s\n", what);
	else{
		printf("  FAIL %s (errno %d: %s)\n", what, errno, strerror(errno));
		failures++;
	}
}

static int
lk(int fd, int cmd, int type)
{
	struct flock fl;

	memset(&fl, 0, sizeof fl);
	fl.l_type = type;
	fl.l_whence = SEEK_SET;
	fl.l_start = 0;
	fl.l_len = 0;
	errno = 0;
	return fcntl(fd, cmd, &fl);
}

int
main(int argc, char **argv)
{
	char path[] = "/tmp/fcntllockXXXXXX";
	struct flock fl;
	int fd, rfd, strict;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("fcntllock-test: starting\n");
#ifndef HOSTCHECK
	printf("_fcntllockmark = %d\n", _fcntllockmark());
#endif
	strict = argc > 1 && strcmp(argv[1], "strict") == 0;

	fd = mkstemp(path);
	if(fd < 0){
		perror("mkstemp");
		return 1;
	}
	rfd = open(path, O_RDONLY);
	if(rfd < 0){
		perror("open");
		return 1;
	}

	if(strict){
#ifdef HOSTCHECK
		printf("strict mode is APExp-only\n");
#else
		printf("section S: APEXP_FCNTLLOCK=strict refuses\n");
		check(lk(fd, F_SETLK, F_WRLCK) == -1 && errno == EINVAL,
			"F_SETLK -> -1/EINVAL");
		check(lk(fd, F_GETLK, F_WRLCK) == -1 && errno == EINVAL,
			"F_GETLK -> -1/EINVAL");
#endif
		goto out;
	}

	printf("section 1: lock, test, unlock\n");
	check(lk(fd, F_SETLK, F_WRLCK) == 0, "F_SETLK F_WRLCK on O_RDWR");
	memset(&fl, 0, sizeof fl);
	fl.l_type = F_WRLCK;
	fl.l_whence = SEEK_SET;
	errno = 0;
	check(fcntl(fd, F_GETLK, &fl) == 0, "F_GETLK succeeds");
	check(fl.l_type == F_UNLCK, "F_GETLK: own lock is no conflict (F_UNLCK)");
	check(lk(fd, F_SETLKW, F_WRLCK) == 0, "F_SETLKW F_WRLCK returns");
	check(lk(fd, F_SETLK, F_UNLCK) == 0, "F_SETLK F_UNLCK");

	printf("section 2: POSIX errors\n");
	check(lk(rfd, F_SETLK, F_WRLCK) == -1 && errno == EBADF,
		"F_WRLCK on O_RDONLY -> EBADF");
	check(lk(rfd, F_SETLK, F_RDLCK) == 0, "F_RDLCK on O_RDONLY");
	check(lk(rfd, F_SETLK, 99) == -1 && errno == EINVAL,
		"bad l_type -> EINVAL");
	check(lk(-1, F_SETLK, F_WRLCK) == -1 && errno == EBADF,
		"fd -1 -> EBADF");

	printf("section 3: NetHack lock_file() sequence\n");
	{
		int lfd, tries;

		lfd = open(path, O_RDWR);
		check(lfd >= 0, "open perm-like file O_RDWR");
		for(tries = 0; tries < 10; tries++)
			if(lk(lfd, F_SETLK, F_WRLCK) == 0)
				break;
		check(tries == 0, "lock taken on the first try");
		check(lk(lfd, F_SETLK, F_UNLCK) == 0, "unlock_file");
		close(lfd);
	}

	printf("section 4: other commands unaffected\n");
	check(fcntl(fd, F_GETFL) >= 0, "F_GETFL still answers");
	check(fcntl(fd, F_SETFD, FD_CLOEXEC) == 0
		&& (fcntl(fd, F_GETFD) & FD_CLOEXEC), "F_SETFD/F_GETFD round trip");

out:
	close(rfd);
	close(fd);
	unlink(path);
	printf("%d failure(s)\n", failures);
	return failures;
}
