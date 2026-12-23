#include <sys/types.h>
#include <sys/uio.h>
#include <sys/socket.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/*
 * sendmsg and recvmsg, for what Plan 9 has: gathering and scattering.
 * It has no ancillary data, so descriptor passing is refused and not
 * quietly dropped.
 *
 * The pieces go through one buffer, because one write is one datagram
 * and must stay so.
 */

static long
total(const struct msghdr *m)
{
	long n;
	int i;

	if(m == NULL || m->msg_iovlen < 0 || m->msg_iovlen > 1024)
		return -1;
	n = 0;
	for(i = 0; i < m->msg_iovlen; i++){
		if(m->msg_iov[i].iov_len > 0x7fffffff - n)
			return -1;
		n += m->msg_iov[i].iov_len;
	}
	return n;
}

ssize_t
sendmsg(int fd, const struct msghdr *m, int flags)
{
	char *buf, *p;
	long n;
	int i, r, e;

	n = total(m);
	if(n < 0){
		errno = EINVAL;
		return -1;
	}
	if(m->msg_control != NULL && m->msg_controllen > 0){
		errno = EOPNOTSUPP;
		return -1;
	}
	buf = malloc(n+1);
	if(buf == NULL){
		errno = ENOMEM;
		return -1;
	}
	p = buf;
	for(i = 0; i < m->msg_iovlen; i++){
		memcpy(p, m->msg_iov[i].iov_base, m->msg_iov[i].iov_len);
		p += m->msg_iov[i].iov_len;
	}
	r = sendto(fd, buf, n, flags, m->msg_name, m->msg_namelen);
	e = errno;
	free(buf);
	errno = e;
	return r;
}

ssize_t
recvmsg(int fd, struct msghdr *m, int flags)
{
	char *buf, *p;
	long n, l, k;
	int i, r, e, type, tl;

	n = total(m);
	if(n < 0){
		errno = EINVAL;
		return -1;
	}
	/* one byte more, to see whether a datagram was longer */
	type = SOCK_STREAM;
	tl = sizeof type;
	getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &tl);
	buf = malloc(n+1);
	if(buf == NULL){
		errno = ENOMEM;
		return -1;
	}
	r = recvfrom(fd, buf, type == SOCK_DGRAM ? n+1 : n, flags,
		m->msg_name, m->msg_name ? &m->msg_namelen : NULL);
	e = errno;
	if(r >= 0){
		m->msg_controllen = 0;
		m->msg_flags = 0;
		if(r > n){
			r = n;
			m->msg_flags = MSG_TRUNC;
		}
		p = buf;
		l = r;
		for(i = 0; i < m->msg_iovlen && l > 0; i++){
			k = m->msg_iov[i].iov_len;
			if(k > l)
				k = l;
			memcpy(m->msg_iov[i].iov_base, p, k);
			p += k;
			l -= k;
		}
	}
	free(buf);
	errno = e;
	return r;
}
