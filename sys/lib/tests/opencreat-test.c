/*
 * opencreat-test.c -- open() with O_CREAT, by several processes at once.
 *
 * libap looked whether the file was there, and if not called create(); and a
 * Plan 9 create() of a file that has come into being in the meantime EMPTIES
 * it.  So O_EXCL could let two processes have the same lock file, and of two
 * that opened a new log one lost what it had written (append-test, 5, one
 * time in ten on a busy machine).  It is OEXCL now, and look again.
 *
 * Correct on gcc.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define NPROC	4
#define ROUNDS	150

static int nfail;
static char path[] = "opencreat-test.tmp";

static void
ok(int good, const char *what)
{
	printf("%s: %s\n", good? "PASS": "FAIL", what);
	nfail += !good;
}

int
main(void)
{
	struct stat st;
	int r, i, s, fd, won, bad;
	char b[8];

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("opencreat-test: starting\n");

	bad = 0;
	for(r = 0; r < ROUNDS; r++){
		unlink(path);
		for(i = 0; i < NPROC; i++)
			if(fork() == 0)
				_exit(open(path, O_WRONLY|O_CREAT|O_EXCL, 0666) >= 0);
		won = 0;
		while(wait(&s) > 0)
			won += WEXITSTATUS(s);
		bad += won != 1;
	}
	printf("  note %d of %d rounds without exactly one winner\n", bad, ROUNDS);
	ok(bad == 0, "O_EXCL: one of four gets the file");

	bad = 0;
	for(r = 0; r < ROUNDS; r++){
		unlink(path);
		for(i = 0; i < NPROC; i++)
			if(fork() == 0){
				fd = open(path, O_RDWR|O_CREAT, 0666);
				b[0] = 'a'+i;
				_exit(fd < 0 || pwrite(fd, b, 1, i) != 1);
			}
		while(wait(&s) > 0)
			bad += WEXITSTATUS(s) != 0;
		memset(b, 0, sizeof b);
		fd = open(path, O_RDONLY);
		if(read(fd, b, sizeof b) != NPROC || memcmp(b, "abcd", NPROC) != 0)
			bad++;
		close(fd);
	}
	printf("  note %d of %d rounds with something lost\n", bad, ROUNDS);
	ok(bad == 0, "O_CREAT: nobody empties what another has written");

	errno = 0;
	ok(open(path, O_WRONLY|O_CREAT|O_EXCL, 0666) == -1 && errno == EEXIST, "O_EXCL: EEXIST");
	fd = open(path, O_WRONLY|O_CREAT, 0666);
	ok(fd >= 0 && fstat(fd, &st) == 0 && st.st_size == NPROC, "O_CREAT keeps a file that is there");
	close(fd);
	fd = open(path, O_WRONLY|O_CREAT|O_TRUNC, 0666);
	ok(fd >= 0 && fstat(fd, &st) == 0 && st.st_size == 0, "O_CREAT|O_TRUNC empties it");
	close(fd);
	unlink(path);
	errno = 0;
	ok(open("opencreat-test.no/x", O_WRONLY|O_CREAT, 0666) == -1 && errno == ENOENT, "no such directory: ENOENT");
	printf("%d failure(s)\n", nfail);
	return nfail;
}
