/*
 * connectselect-test: select() and poll() on a socket that is still connecting.
 *
 *	pcc -o connectselect-test connectselect-test.c && ./connectselect-test
 *	gcc -w -o connectselect-test connectselect-test.c && ./connectselect-test
 *
 * From php's test of HTML from a web server, which got nothing back once in
 * fifteen times. select() called the socket writable at once and, asked for
 * reading as well, read from a connection that was not made yet: end of file.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>

enum { N = 150 };

int nfail;

void
check(int ok, char *s, int got)
{
	printf("%s %s", ok? "PASS": "FAIL", s);
	if(!ok){
		printf(": %d", got);
		nfail++;
	}
	printf("\n");
}

int
listener(struct sockaddr_in *a)
{
	int l, n;

	memset(a, 0, sizeof *a);
	a->sin_family = AF_INET;
	a->sin_addr.s_addr = inet_addr("127.0.0.1");
	l = socket(AF_INET, SOCK_STREAM, 0);
	n = sizeof *a;
	if(bind(l, (struct sockaddr*)a, n) < 0 || listen(l, 5) < 0
	|| getsockname(l, (struct sockaddr*)a, &n) < 0){
		perror("listen");
		exit(1);
	}
	return l;
}

/* 0 or an errno; what poll or select said in *said */
int
start(int s, struct sockaddr_in *a, int usepoll, int *said)
{
	struct pollfd p;
	struct timeval t;
	fd_set r, w;
	int e, n;

	*said = 0;
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	if(connect(s, (struct sockaddr*)a, sizeof *a) == 0)
		e = 0;
	else if(errno != EINPROGRESS)
		e = errno;
	else{
		if(usepoll){
			p.fd = s;
			p.events = POLLIN|POLLOUT;
			p.revents = 0;
			n = poll(&p, 1, 10000);
			*said = p.revents & (POLLIN|POLLOUT);
		}else{
			FD_ZERO(&r);
			FD_ZERO(&w);
			FD_SET(s, &r);
			FD_SET(s, &w);
			t.tv_sec = 10;
			t.tv_usec = 0;
			n = select(s+1, &r, &w, 0, &t);
			if(n > 0 && FD_ISSET(s, &r))
				*said |= POLLIN;
			if(n > 0 && FD_ISSET(s, &w))
				*said |= POLLOUT;
		}
		if(n <= 0)
			return -1;
		n = sizeof e;
		if(getsockopt(s, SOL_SOCKET, SO_ERROR, (void*)&e, &n) < 0)
			return -1;
	}
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
	return e;
}

int
main(void)
{
	struct sockaddr_in a;
	struct pollfd p;
	char b[64];
	int l, s, c, i, n, pid, said, refused, eof, early;

	setvbuf(stdout, 0, _IOLBF, 0);
	alarm(100);
#ifdef PLAN9
	{ extern void _connselmark(void); _connselmark(); }
#endif

	l = listener(&a);
	pid = fork();
	if(pid == 0){
		for(;;){
			c = accept(l, 0, 0);
			if(c < 0)
				_exit(1);
			if(read(c, b, 4) == 4)
				write(c, "answer", 6);
			close(c);
		}
	}
	refused = eof = early = 0;
	for(i = 0; i < N; i++){
		s = socket(AF_INET, SOCK_STREAM, 0);
		if(start(s, &a, i&1, &said) != 0)
			refused++;
		else{
			if(said & POLLIN)
				early++;
			write(s, "GET\n", 4);
			for(n = 0; n < 6 && (c = read(s, b+n, 6-n)) > 0; n += c)
				;
			if(n != 6)
				eof++;
		}
		close(s);
	}
	check(refused == 0, "1 every connect succeeds", refused);
	check(early == 0, "2 none is readable before there is data", early);
	check(eof == 0, "3 every request is answered", eof);

	/* only reading is asked for: poll() waits for data, not for the connect */
	s = socket(AF_INET, SOCK_STREAM, 0);
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	connect(s, (struct sockaddr*)&a, sizeof a);
	p.fd = s;
	p.events = POLLIN;
	p.revents = 0;
	n = poll(&p, 1, 700);
	check(n == 0, "4 connected and silent: not readable", n);
	write(s, "GET\n", 4);
	n = poll(&p, 1, 10000);
	check(n == 1 && read(s, b, 6) == 6, "5 and readable when the answer comes", n);
	close(s);
	kill(pid, SIGTERM);
	waitpid(pid, 0, 0);
	close(l);

	/* a port that nobody has */
	l = listener(&a);
	close(l);
	for(i = 0; i < 2; i++){
		s = socket(AF_INET, SOCK_STREAM, 0);
		n = start(s, &a, i, &said);
		check(n == ECONNREFUSED, i? "7 refused, by poll": "6 refused, by select", n);
		close(s);
	}
	printf("%d failures\n", nfail);
	return nfail;
}
