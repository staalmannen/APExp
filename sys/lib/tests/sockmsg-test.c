/*
 * sockmsg-test.c -- sendmsg, recvmsg, MSG_PEEK, and who sent it.
 *
 * FROM: php's ext/sockets, which could not be built: recvmsg was declared
 * and defined nowhere, and sendmsg answered ENOSYS.  Reading the
 * neighbours for that found two more: recv(MSG_PEEK) consumed the data,
 * and recvfrom() gave the caller's OWN address as the sender's.
 *
 *   gcc -Wno-pointer-sign -o sockmsg-test sockmsg-test.c
 *   pcc -o sockmsg-test sockmsg-test.c && ./sockmsg-test
 *
 * Needs the loopback address.  Exit status is the number of failures; 99
 * is the alarm.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#ifndef __linux__
extern int	_sockmsgmark(void);
#define socklen_t int
#endif

static int fails;

static void
ok(const char *what, long got, long want)
{
	printf("%s  %s: got %ld, want %ld\n",
		got == want ? "PASS" : "FAIL", what, got, want);
	if(got != want)
		fails++;
}

static void
onalarm(int sig)
{
	(void)sig;
	printf("FAIL  BLOCKED\n");
	fflush(stdout);
	_exit(99);
}

int
main(void)
{
	int l, c, s, fd, on;
	struct sockaddr_in a, b, mine;
	socklen_t n;
	struct msghdr m;
	struct iovec v[3];
	struct cmsghdr *cm;
	struct rlimit rl;
	char b1[4], b2[8], buf[64];
	union { char c[64]; long long align; } u;

	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, onalarm);
	alarm(30);
#ifndef __linux__
	printf("_sockmsgmark = %d\n", _sockmsgmark());
#endif
	l = socket(AF_INET, SOCK_STREAM, 0);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = inet_addr("127.0.0.1");
	if(bind(l, (void*)&a, sizeof a) < 0 || listen(l, 1) < 0){
		perror("bind/listen");
		return 1;
	}
	n = sizeof a;
	getsockname(l, (void*)&a, &n);
	c = socket(AF_INET, SOCK_STREAM, 0);
	if(connect(c, (void*)&a, sizeof a) < 0){
		perror("connect");
		return 1;
	}
	n = sizeof b;
	s = accept(l, (void*)&b, &n);
	ok("accept", s >= 0, 1);

	printf("--- 1. gather and scatter ---\n");
	memset(&m, 0, sizeof m);
	v[0].iov_base = "abc"; v[0].iov_len = 3;
	v[1].iov_base = ""; v[1].iov_len = 0;
	v[2].iov_base = "defgh"; v[2].iov_len = 5;
	m.msg_iov = v;
	m.msg_iovlen = 3;
	ok("sendmsg", sendmsg(c, &m, 0), 8);
	usleep(200000);
	memset(b1, 0, sizeof b1);
	memset(b2, 0, sizeof b2);
	v[0].iov_base = b1; v[0].iov_len = 4;
	v[1].iov_base = b2; v[1].iov_len = 8;
	m.msg_iovlen = 2;
	m.msg_flags = -1;
	ok("recvmsg", recvmsg(s, &m, 0), 8);
	ok("  first piece", memcmp(b1, "abcd", 4), 0);
	ok("  second piece", memcmp(b2, "efgh\0\0\0\0", 8), 0);
	ok("  msg_flags", m.msg_flags, 0);

	printf("--- 2. a descriptor cannot be passed over tcp ---\n");
	memset(&m, 0, sizeof m);
	v[0].iov_base = "x"; v[0].iov_len = 1;
	m.msg_iov = v;
	m.msg_iovlen = 1;
	memset(&u, 0, sizeof u);
	m.msg_control = u.c;
	m.msg_controllen = CMSG_SPACE(sizeof(int));
	cm = CMSG_FIRSTHDR(&m);
	cm->cmsg_level = SOL_SOCKET;
	cm->cmsg_type = SCM_RIGHTS;
	cm->cmsg_len = CMSG_LEN(sizeof(int));
	fd = 1;
	memcpy(CMSG_DATA(cm), &fd, sizeof fd);
	ok("CMSG_NXTHDR: only one", CMSG_NXTHDR(&m, cm) == NULL, 1);
#ifndef __linux__
	/* Linux ignores it on tcp; here it must not look delivered */
	errno = 0;
	ok("sendmsg refuses it", sendmsg(c, &m, 0), -1);
	ok("  EOPNOTSUPP", errno, EOPNOTSUPP);
#endif

	printf("--- 3. MSG_PEEK leaves the data ---\n");
	write(c, "hello", 5);
	usleep(200000);
	memset(buf, 0, sizeof buf);
	ok("peek", recv(s, buf, 3, MSG_PEEK), 3);
	ok("  the start", strcmp(buf, "hel"), 0);
	ok("peek again, all", recv(s, buf, sizeof buf, MSG_PEEK), 5);
	memset(buf, 0, sizeof buf);
	ok("read", read(s, buf, sizeof buf), 5);
	ok("  everything", strcmp(buf, "hello"), 0);
	on = fcntl(s, F_GETFL);
	fcntl(s, F_SETFL, on | O_NONBLOCK);
	errno = 0;
	ok("peek at nothing, non-blocking", recv(s, buf, 1, MSG_PEEK), -1);
	ok("  EAGAIN", errno == EAGAIN || errno == EWOULDBLOCK, 1);
	fcntl(s, F_SETFL, on);

	printf("--- 4. the end of the stream ---\n");
	close(c);
	ok("peek at EOF", recv(s, buf, 1, MSG_PEEK), 0);
	ok("read at EOF", read(s, buf, 1), 0);

	printf("--- 5. recvfrom names the sender ---\n");
	{
		int x, y;

		x = socket(AF_INET, SOCK_DGRAM, 0);
		y = socket(AF_INET, SOCK_DGRAM, 0);
		a.sin_port = 0;
		bind(x, (void*)&a, sizeof a);
		bind(y, (void*)&a, sizeof a);
		n = sizeof a;
		getsockname(x, (void*)&a, &n);
		n = sizeof mine;
		getsockname(y, (void*)&mine, &n);
		if(connect(y, (void*)&a, sizeof a) < 0 ||
		   connect(x, (void*)&mine, sizeof mine) < 0)
			perror("udp connect");
		ok("send a datagram", send(y, "datagram", 8, 0), 8);
		n = sizeof b;
		memset(&b, 0, sizeof b);
		ok("recvfrom", recvfrom(x, buf, sizeof buf, 0, (void*)&b, &n), 8);
		ok("  its port", ntohs(b.sin_port), ntohs(mine.sin_port));
		send(y, "datagram", 8, 0);
		memset(&m, 0, sizeof m);
		v[0].iov_base = b1; v[0].iov_len = 4;
		m.msg_iov = v;
		m.msg_iovlen = 1;
		ok("recvmsg with too little room", recvmsg(x, &m, 0), 4);
		ok("  says MSG_TRUNC", m.msg_flags & MSG_TRUNC, MSG_TRUNC);
	}

	printf("--- 6. the stack has a limit ---\n");
	getrlimit(RLIMIT_STACK, &rl);
	ok("RLIMIT_STACK is not infinite", rl.rlim_cur != RLIM_INFINITY, 1);

	printf("%d failure(s)\n", fails);
	return fails;
}
