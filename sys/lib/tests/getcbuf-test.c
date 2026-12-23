/*
 * getcbuf-test.c -- getc() fills the buffer, and what follows from that.
 *
 * WHERE IT CAME FROM.  cpfe took minutes for a small file and spent 40% of
 * them in the kernel: libap's getc() was one read(2) of one byte, for every
 * byte, on every stream.  The size of the read shows in the file offset.
 * A stream that reads ahead must also give back what it did not use when it
 * is flushed, closed or left by exit(), since a child may read on.
 * The rest was found beside it: fread() on an unbuffered stream said EOF,
 * ungetc() failed there and wrote before the buffer given to setvbuf(), and
 * a stream of fmemopen() longer than BUFSIZ lost its beginning.
 *
 *	pcc -o getcbuf-test getcbuf-test.c && ./getcbuf-test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

enum { N = 100000 };
static int fail;
static char name[] = "/tmp/getcbufXXXXXX";
static char big[N], got[N];

static void
check(const char *what, int ok)
{
	printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	if(!ok)
		fail++;
}

static int
same(FILE *f)
{
	int i, c;

	for(i = 0; (c = getc(f)) != EOF; i++)
		if(i >= N || c != big[i])
			return 0;
	return i == N && feof(f) && !ferror(f);
}

int
main(void)
{
	static struct { char before[16], b[64], after[16]; } u;
	int fd, i, st, p[2];
	char line[100], x;
	FILE *f;
	pid_t pid;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for(i = 0; i < N; i++)
		big[i] = 'a' + (i*7 + i/1000) % 26;
	fd = mkstemp(name);
	write(fd, big, N);
	close(fd);

	f = fopen(name, "r");
	getc(f);
	check("getc reads ahead", lseek(fileno(f), 0, SEEK_CUR) > 1);
	check("ftell does not", ftell(f) == 1);
	fflush(f);
	check("fflush gives it back", lseek(fileno(f), 0, SEEK_CUR) == 1);
	check("the next one", getc(f) == big[1]);
	fseek(f, 10, SEEK_CUR);
	check("a relative seek", getc(f) == big[12]);
	ungetc('!', f);
	check("ungetc", getc(f) == '!' && getc(f) == big[13]);
	rewind(f);
	check("all of it", same(f));
	rewind(f);
	getc(f);
	memset(got, 0, N);
	check("fread after getc", fread(got, 1, N, f) == N-1 && memcmp(got, big+1, N-1) == 0 && feof(f));
	fclose(f);

	/* what fclose and exit() leave to others */
	fd = open(name, O_RDONLY);
	f = fdopen(dup(fd), "r");
	getc(f); getc(f);
	fclose(f);
#ifndef __GLIBC__	/* POSIX has it so; glibc took it out again, bug 12724 */
	check("fclose gives it back", read(fd, &x, 1) == 1 && x == big[2]);
#endif
	lseek(fd, 0, SEEK_SET);
	fflush(stdout);
	if((pid = fork()) == 0) {
		dup2(fd, 0);
		getchar(); getchar(); getchar();
		exit(0);
	}
	waitpid(pid, &st, 0);
	check("so does exit()", read(fd, &x, 1) == 1 && x == big[3]);
	close(fd);

	/* unbuffered */
	f = fopen(name, "r");
	setvbuf(f, NULL, _IONBF, 0);
	getc(f);
	check("unbuffered: no more than asked for", lseek(fileno(f), 0, SEEK_CUR) == 1);
	check("... ungetc", ungetc('?', f) == '?' && getc(f) == '?');
	check("... fread", fread(got, 1, 5000, f) == 5000 && memcmp(got, big+1, 5000) == 0);
	check("... where it is", lseek(fileno(f), 0, SEEK_CUR) == 5001);
	fclose(f);

	/* a buffer of the caller's */
	memset(&u, 'u', sizeof u);
	f = fopen(name, "r");
	setvbuf(f, u.b, _IOFBF, sizeof u.b);
	getc(f);
	ungetc('1', f);
	ungetc('2', f);
	ungetc('3', f);
	for(i = 0, st = 1; i < 16; i++)
		st &= u.before[i] == 'u' && u.after[i] == 'u';
	check("ungetc stays in the caller's buffer", st);
	rewind(f);
	check("all of it with a small buffer", same(f));
	fclose(f);
	f = fopen(name, "r");
	setvbuf(f, u.b, _IOFBF, 3);
	check("... a very small one", same(f));
	fclose(f);
	f = fopen(name, "r");
	setvbuf(f, NULL, _IOFBF, 50000);
	check("... a large one of the library's", same(f));
	fclose(f);

	/* a pipe: what is there now, not a full buffer */
	pipe(p);
	f = fdopen(p[0], "r");
	write(p[1], "one\ntwo", 7);
	check("a line from a pipe", fgets(line, sizeof line, f) && strcmp(line, "one\n") == 0);
	write(p[1], "\n", 1);
	close(p[1]);
	check("the rest", fgets(line, sizeof line, f) && strcmp(line, "two\n") == 0);
	check("its end", fgets(line, sizeof line, f) == NULL && feof(f));
	fclose(f);

	/* memory */
	f = fmemopen(big, N, "r");
	check("fmemopen, getc", same(f));
	rewind(f);
	memset(got, 0, N);
	check("fmemopen, fread", fread(got, 1, N, f) == N && memcmp(got, big, N) == 0);
	check("... not at the end yet, or just now", getc(f) == EOF && feof(f));
	rewind(f);
	getc(f);
	check("... ftell", ftell(f) == 1);
	fclose(f);

	/* both ways */
	f = fopen(name, "r+");
	getc(f); getc(f);
	fseek(f, 0, SEEK_CUR);
	putc('#', f);
	fseek(f, 0, SEEK_CUR);
	check("read, write, read", getc(f) == big[3]);
	rewind(f);
	getc(f); getc(f);
	check("... and it is there", getc(f) == '#' && getc(f) == big[3]);
	fclose(f);

	/* writing: what is buffered shows in the length of the file */
	f = fopen(name, "w+");
	fputs("one\n", f);
	fwrite("two\n", 1, 4, f);
	fprintf(f, "%s\n", "three");
	putc('4', f);
	check("a file is fully buffered", lseek(fileno(f), 0, SEEK_END) == 0);
	check("... ftell", ftell(f) == 15);
	fflush(f);
	check("... flushed", lseek(fileno(f), 0, SEEK_CUR) == 15);
	rewind(f);
	check("... and read", fread(got, 1, 20, f) == 15 && memcmp(got, "one\ntwo\nthree\n4", 15) == 0);
	rewind(f);
	check("more than the buffer", fputs("x", f) >= 0 && fwrite(big, 1, N, f) == N && fputs("y", f) >= 0);
	rewind(f);
	check("... in order", getc(f) == 'x' && fread(got, 1, N, f) == N && memcmp(got, big, N) == 0 && getc(f) == 'y');
	fclose(f);
	f = fopen(name, "w");
	setvbuf(f, NULL, _IOLBF, 100);
	fputs("a line\nand", f);
	check("line buffered", lseek(fileno(f), 0, SEEK_CUR) == 7);
	fclose(f);
	f = fopen(name, "w");
	setvbuf(f, NULL, _IONBF, 0);
	check("unbuffered: fprintf's count", fprintf(f, "%d %s\n", 12, "ab") == 6);
	fputs("cd", f);
	putc('e', f);
	check("... is there", lseek(fileno(f), 0, SEEK_CUR) == 9);
	fclose(f);
	f = fopen(name, "r");
	check("... and right", fread(got, 1, 20, f) == 9 && memcmp(got, "12 ab\ncde", 9) == 0);
	check("no writing to it", fputs("no", f) == EOF && ferror(f));
	fclose(f);
	pipe(p);
	fflush(stdout);
	if((pid = fork()) == 0) {
		dup2(p[1], 2);
		fprintf(stderr, "%s %d\n", "in one piece", 7);
		_exit(0);
	}
	st = read(p[0], got, 50);
	check("stderr writes once for fprintf", st == 15 && memcmp(got, "in one piece 7\n", 15) == 0);
	waitpid(pid, NULL, 0);

	unlink(name);
	printf("%d failure(s)\n", fail);
	return fail;
}
