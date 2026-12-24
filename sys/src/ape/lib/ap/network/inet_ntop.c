/* posix */
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* bsd extensions */
#include <sys/uio.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include <errno.h>

char*
inet_ntop(int af, void *src, char *dst, int size)
{
	static unsigned char v4prefix[12] = {
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0xff, 0xff, };

	unsigned char *p;
	char *t;
	int i, j, best, bestn;

	if(af == AF_INET){
		p = (unsigned char*)&(((struct in_addr*)src)->s_addr);
Dot4:
		if(size < INET_ADDRSTRLEN){
			errno = ENOSPC;
			return 0;
		}
		snprintf(dst, size, "%d.%d.%d.%d", p[0], p[1], p[2], p[3]);
		return dst;
	}

	if(af != AF_INET6){
		errno = EAFNOSUPPORT;
		return 0;
	}

	p = (unsigned char*)((struct in6_addr*)src)->s6_addr;
	if(memcmp(p, v4prefix, 12) == 0){
		p += 12;
		goto Dot4;
	}

	if(size < INET6_ADDRSTRLEN){
		errno = ENOSPC;
		return 0;
	}

	/* RFC 5952: `::' for the longest run of zeros, if of two or more */
	best = -1;
	bestn = 1;
	for(i = 0; i < 8; i = j+1){
		for(j = i; j < 8 && p[2*j] == 0 && p[2*j+1] == 0; j++)
			;
		if(j-i > bestn){
			best = i;
			bestn = j-i;
		}
	}
	t = dst;
	for(i = 0; i < 8; i++){
		if(i == best){
			*t++ = ':';
			i += bestn-1;
			if(i == 7)
				*t++ = ':';
			continue;
		}
		if(i > 0)
			*t++ = ':';
		t += sprintf(t, "%x", p[2*i]<<8 | p[2*i+1]);
	}
	*t = '\0';
	return dst;
}
