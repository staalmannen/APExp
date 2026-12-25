/*
 * inet6-test: IPv6 addresses as text, and who a caller is.
 *
 *	pcc -o inet6-test inet6-test.c && ./inet6-test
 *	gcc -w -o inet6-test inet6-test.c && ./inet6-test
 *
 * inet_ntop wrote 0:0:0:0:0:0:0:1 for ::1. And a listener of AF_INET on any
 * address, which on Plan 9 takes IPv6 calls too, said that they came from
 * 0.0.0.0 (section 2; on Linux there is nothing to ask). inet_pton took 1:2:3
 * and 1.2.3 (5, 6), and ::ffff:10.2.0.1 was written 10.2.0.1 (7).
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

int nfail;

void
eq(char *got, char *want, char *s)
{
	int c = got != 0 && strcmp(got, want) == 0;

	printf("%s %s", c? "PASS": "FAIL", s);
	if(!c){
		printf(": %s, not %s", got? got: "nil", want);
		nfail++;
	}
	printf("\n");
}

char *addrs[] = {
	"::1", "::", "1::", "fe80::1", "2001:db8::1:0:0:1", "2001:db8:0:1:1:1:1:1",
	"1:2:3:4:5:6:7:8", "1:0:0:2::3", "ff02::1:ff00:42", "1:2:3:4:5:6::",
	"0:1:2:3:4:5:6:7", "abcd:ef01:2345:6789:abcd:ef01:2345:6789",
};

int
caller(int server, char *s, int n)
{
	struct sockaddr_storage st;
	struct sockaddr_in a4;
	struct sockaddr_in6 a6;
	socklen_t len;
	int l, c, d, port;

	memset(&a4, 0, sizeof a4);
	a4.sin_family = AF_INET;
	memset(&a6, 0, sizeof a6);
	a6.sin6_family = AF_INET6;
	l = socket(server, SOCK_STREAM, 0);
	if(server == AF_INET){
		if(bind(l, (struct sockaddr*)&a4, sizeof a4) < 0) return -1;
	}else{
		if(bind(l, (struct sockaddr*)&a6, sizeof a6) < 0) return -1;
	}
	if(listen(l, 5) < 0)
		return -1;
	len = sizeof st;
	getsockname(l, (struct sockaddr*)&st, &len);
	port = server == AF_INET? ((struct sockaddr_in*)&st)->sin_port: ((struct sockaddr_in6*)&st)->sin6_port;

	c = socket(AF_INET6, SOCK_STREAM, 0);
	a6.sin6_addr = in6addr_loopback;
	a6.sin6_port = port;
	if(connect(c, (struct sockaddr*)&a6, sizeof a6) < 0)
		return -1;
	len = sizeof st;
	d = accept(l, (struct sockaddr*)&st, &len);
	if(d < 0 || st.ss_family != AF_INET6)
		strcpy(s, "not of IPv6");
	else
		inet_ntop(AF_INET6, &((struct sockaddr_in6*)&st)->sin6_addr, s, n);
	close(d);
	close(c);
	close(l);
	return 0;
}

/* getaddrinfo with no host: an address of each family */
char*
nohost(int passive, char *s)
{
	struct addrinfo h, *a, *p;
	int n4 = 0, n6 = 0;

	memset(&h, 0, sizeof h);
	h.ai_socktype = SOCK_STREAM;
	if(passive)
		h.ai_flags = AI_PASSIVE;
	if(getaddrinfo(0, "80", &h, &a) != 0)
		return 0;
	for(p = a; p != 0; p = p->ai_next){
		if(p->ai_family == AF_INET && ((struct sockaddr_in*)p->ai_addr)->sin_port == htons(80))
			n4++;
		if(p->ai_family == AF_INET6 && ((struct sockaddr_in6*)p->ai_addr)->sin6_port == htons(80))
			n6++;
	}
	freeaddrinfo(a);
	sprintf(s, "%d of IPv4, %d of IPv6", n4, n6);
	return s;
}

/* inet_pton took these */
static char *bad6[] = { "1:2:3", "fe80::1%0", ":1::2", "1::2::3", "12345::", "1:2:3:4:5:6:7:8:9", "::1.2.3.400", "" };
static char *bad4[] = { "1.2.3", "01.2.3.4", "1.2.3.4 ", "256.1.1.1", "0x1.2.3.4", "" };

int
main(void)
{
	struct in6_addr a;
	char s[INET6_ADDRSTRLEN], m[80];
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	alarm(20);
	for(i = 0; i < sizeof addrs/sizeof addrs[0]; i++){
		sprintf(m, "1 %s", addrs[i]);
		if(inet_pton(AF_INET6, addrs[i], &a) != 1)
			eq(0, addrs[i], m);
		else
			eq((char*)inet_ntop(AF_INET6, &a, s, sizeof s), addrs[i], m);
	}
#ifndef __linux__
	if(caller(AF_INET, s, sizeof s) < 0)
		printf("SKIP 2 no ::1 here\n");
	else
		eq(s, "::1", "2 an IPv6 caller of an AF_INET listener");
#endif
	if(caller(AF_INET6, s, sizeof s) < 0)
		printf("SKIP 3 no ::1 here\n");
	else
		eq(s, "::1", "3 of an AF_INET6 one");
	/* with AI_PASSIVE only one on Plan 9, whose `*' is both; see getaddrinfo.c */
	for(i = 0; i < sizeof bad6/sizeof bad6[0]; i++){
		sprintf(m, "5 no IPv6 address: '%s'", bad6[i]);
		eq(inet_pton(AF_INET6, bad6[i], &a) == 0? "0": "1", "0", m);
	}
	for(i = 0; i < sizeof bad4/sizeof bad4[0]; i++){
		sprintf(m, "6 no IPv4 address: '%s'", bad4[i]);
		eq(inet_pton(AF_INET, bad4[i], &a) == 0? "0": "1", "0", m);
	}
	if(inet_pton(AF_INET6, "0:0:0:0:0:FFFF:A02:1", &a) == 1)
		eq((char*)inet_ntop(AF_INET6, &a, s, sizeof s), "::ffff:10.2.0.1", "7 an IPv4 one in IPv6");
	eq(nohost(0, m), "1 of IPv4, 1 of IPv6", "4 no host");
	printf("%d failures\n", nfail);
	return nfail;
}
