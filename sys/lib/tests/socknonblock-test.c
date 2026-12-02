/*
 * socknonblock-test -- SOCK_NONBLOCK and SOCK_CLOEXEC must DO something.
 *
 *	pcc -o socknonblock-test socknonblock-test.c && ./socknonblock-test
 *	gcc -DHOSTCHECK -o socknonblock-test socknonblock-test.c && ./socknonblock-test
 *
 * WHERE IT CAME FROM. `curl -sSI --max-time 15 https://registry.npmjs.org/x'
 * printed the whole response and never returned, which also hung every
 * qpm `info' on qjs (std.urlGet waits for curl to exit). acid put curl in
 * its graceful TLS shutdown -- ossl_shutdown -> SSL_read -> recv -> read
 * -> _readbuf -> _RENDEZVOUS -- a BLOCKING read waiting for a close_notify
 * the server never sent, where curl expected EAGAIN and its own 2-second
 * poll budget. <sys/socket.h> defined SOCK_NONBLOCK as 0: curl saw the
 * name, asked socket() for a non-blocking socket instead of calling
 * fcntl, and got a blocking one. Every curl socket on APExp was blocking.
 *
 * Sections 1-4 are the flags; section 5 is the behaviour that hung, a
 * non-blocking read with nothing to read, and it is LAST and under an
 * alarm because against the broken library it blocks for ever.
 *
 * Exit status is the number of failures. Prints `socknonblock-test:
 * starting' first, so silence and a crash are different outputs.
 */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifndef HOSTCHECK
/* Fails to LINK against a libap predating the fix: a stale library would
 * otherwise answer section 5 by hanging, which looks like a test bug. */
extern int _socknbmark;
#endif

static int failures;

static void
check(int ok, char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		failures++;
}

static void
onalarm(int sig)
{
	(void)sig;
	printf("FAIL: 5 non-blocking read BLOCKED (alarm after 5s)\n");
	printf("socknonblock-test: %d failure(s)\n", failures + 1);
	fflush(stdout);
	_exit(failures + 1);
}

int
main(void)
{
	int s, sv[2], fl, fd, t;
	socklen_t len;
	char c;
	ssize_t n;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("socknonblock-test: starting\n");
#ifndef HOSTCHECK
	_socknbmark = 1;
#endif

	/* 1: the names are real flags, distinct from every socket type */
	check(SOCK_NONBLOCK != 0, "1a SOCK_NONBLOCK is not 0");
	check(SOCK_CLOEXEC != 0, "1b SOCK_CLOEXEC is not 0");
	check((SOCK_NONBLOCK & SOCK_CLOEXEC) == 0, "1c the two flags are distinct");
	check(((SOCK_NONBLOCK|SOCK_CLOEXEC) & (SOCK_STREAM|SOCK_DGRAM|SOCK_RAW)) == 0,
		"1d neither overlaps a socket type");

	/* 2: a plain socket is blocking and not close-on-exec (the control:
	 * a library that set O_NONBLOCK on everything passes section 3) */
	s = socket(AF_INET, SOCK_STREAM, 0);
	check(s >= 0, "2a socket(AF_INET, SOCK_STREAM)");
	if(s >= 0){
		fl = fcntl(s, F_GETFL, 0);
		check(fl >= 0 && (fl & O_NONBLOCK) == 0, "2b plain socket: O_NONBLOCK clear");
		fl = fcntl(s, F_GETFD, 0);
		check(fl >= 0 && (fl & FD_CLOEXEC) == 0, "2c plain socket: FD_CLOEXEC clear");
		close(s);
	}

	/* 3: SOCK_NONBLOCK sets O_NONBLOCK, and the type is still a type */
	s = socket(AF_INET, SOCK_STREAM|SOCK_NONBLOCK, 0);
	check(s >= 0, "3a socket(AF_INET, SOCK_STREAM|SOCK_NONBLOCK)");
	if(s >= 0){
		fl = fcntl(s, F_GETFL, 0);
		check(fl >= 0 && (fl & O_NONBLOCK) != 0, "3b O_NONBLOCK set");
		fl = fcntl(s, F_GETFD, 0);
		check(fl >= 0 && (fl & FD_CLOEXEC) == 0, "3c FD_CLOEXEC not set by SOCK_NONBLOCK");
		t = -1;
		len = sizeof t;
		check(getsockopt(s, SOL_SOCKET, SO_TYPE, &t, &len) == 0 && t == SOCK_STREAM,
			"3d SO_TYPE is SOCK_STREAM, flag not kept in the type");
		close(s);
	}

	/* 4: SOCK_CLOEXEC sets FD_CLOEXEC */
	s = socket(AF_INET, SOCK_DGRAM|SOCK_CLOEXEC, 0);
	check(s >= 0, "4a socket(AF_INET, SOCK_DGRAM|SOCK_CLOEXEC)");
	if(s >= 0){
		fl = fcntl(s, F_GETFD, 0);
		check(fl >= 0 && (fl & FD_CLOEXEC) != 0, "4b FD_CLOEXEC set");
		fl = fcntl(s, F_GETFL, 0);
		check(fl >= 0 && (fl & O_NONBLOCK) == 0, "4c O_NONBLOCK not set by SOCK_CLOEXEC");
		close(s);
	}

	/* 5: the behaviour that hung -- read on an empty non-blocking socket */
	signal(SIGALRM, onalarm);
	alarm(5);
	check(socketpair(AF_UNIX, SOCK_STREAM|SOCK_NONBLOCK, 0, sv) == 0,
		"5a socketpair(AF_UNIX, SOCK_STREAM|SOCK_NONBLOCK)");
	fd = sv[0];
	fl = fcntl(fd, F_GETFL, 0);
	check(fl >= 0 && (fl & O_NONBLOCK) != 0, "5b socketpair end: O_NONBLOCK set");
	printf("5c: about to read an empty non-blocking socket (hang = FAIL)\n");
	errno = 0;
	n = read(fd, &c, 1);
	check(n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK),
		"5c read returns -1/EAGAIN instead of blocking");
	/* and data that IS there still arrives */
	check(write(sv[1], "x", 1) == 1, "5d write one byte to the other end");
	n = -1;
	for(t = 0; t < 200 && n != 1; t++){
		n = read(fd, &c, 1);
		if(n != 1)
			usleep(10000);
	}
	check(n == 1 && c == 'x', "5e the byte arrives through the non-blocking end");
	alarm(0);

	printf("socknonblock-test: %d failure(s)\n", failures);
	return failures;
}
