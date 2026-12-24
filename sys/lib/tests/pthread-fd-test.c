/*
 * pthread-fd-test: threads share descriptors, whoever opened them and when.
 *
 *	pcc -o pthread-fd-test pthread-fd-test.c && ./pthread-fd-test
 *	gcc -pthread -o pthread-fd-test pthread-fd-test.c
 *
 * pthread_create() rforked with RFFDG, so a thread had the descriptors of
 * the moment it was made. A pool that is made first and then given a file to
 * read, which is what zstd does, got "Read error" (EBADF) from every file.
 */
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>

int nfail;

void
ok(int c, char *s)
{
	printf("%s %s\n", c? "PASS": "FAIL", s);
	if(!c)
		nfail++;
}

#define FILE1 "/tmp/pthread-fd-test.1"

sem_t go, done;
int fd = -1, fd2 = -1, p[2];
FILE *fp;
int r1, r2, r3, r4, r5;
char b1[8], b2[8];

void*
worker(void *v)
{
	sem_wait(&go);
	r1 = read(fd, b1, 4);
	r2 = fread(b2, 1, 4, fp);
	fd2 = open(FILE1, O_RDONLY);
	sem_post(&done);

	sem_wait(&go);
	r3 = close(fd);
	r4 = close(p[1]);
	sem_post(&done);
	return 0;
}

int
main(void)
{
	pthread_t t;
	char b[8];
	int n;

	setvbuf(stdout, NULL, _IOLBF, 0);
	alarm(20);
#ifndef __linux__
	{ extern int _pthreadmark(void); ok(_pthreadmark() >= 4, "0 this libap"); }
#endif
	sem_init(&go, 0, 0);
	sem_init(&done, 0, 0);
	pthread_create(&t, NULL, worker, NULL);

	fd = open(FILE1, O_RDWR|O_CREAT|O_TRUNC, 0644);
	write(fd, "abcdefgh", 8);
	lseek(fd, 0, SEEK_SET);
	fp = fopen(FILE1, "r");
	pipe(p);
	sem_post(&go);
	sem_wait(&done);
	ok(r1 == 4 && memcmp(b1, "abcd", 4) == 0, "1 read of a descriptor opened later");
	ok(r2 == 4 && memcmp(b2, "abcd", 4) == 0, "2 and of a FILE");
	ok(read(fd, b, 4) == 4 && memcmp(b, "efgh", 4) == 0, "3 with one file offset");
	ok(fd2 >= 0 && read(fd2, b, 8) == 8, "4 the thread opened, we read");

	sem_post(&go);
	sem_wait(&done);
	ok(r3 == 0 && r4 == 0, "5 the thread closed ours");
	n = read(fd, b, 1);
	ok(n == -1 && errno == EBADF, "6 so it is closed");
	ok(read(p[0], b, 1) == 0, "7 and the pipe has ended");
	pthread_join(t, NULL);
	ok(read(fd2, b, 1) == 0, "8 the thread's descriptor outlives it");
	unlink(FILE1);
	printf("%d failures\n", nfail);
	return nfail;
}
