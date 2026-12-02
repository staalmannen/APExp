/* posix */
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>

/* bsd extensions */
#include <sys/uio.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>

#include "priv.h"

#include <lock.h>

static Lock _sock_lock;
static Rock *_sock_rock;

Rock*
_sock_findrock(int fd, struct stat *dp)
{
	Rock *r;
	struct stat d;

	if(dp == 0)
		dp = &d;
	if(fstat(fd, dp) < 0)
		return 0;
	lock(&_sock_lock);
	for(r = _sock_rock; r; r = r->next){
		if(r->inode == dp->st_ino
		&& r->dev == dp->st_dev)
			break;
	}
	unlock(&_sock_lock);
	return r;
}

Rock*
_sock_newrock(int fd)
{
	Rock *r;
	struct stat d;

	if(fstat(fd, &d) < 0)
		return 0;
	lock(&_sock_lock);
	for(r = _sock_rock; r; r = r->next){
		if(r->inode == d.st_ino
		&& r->dev == d.st_dev)
			break;
	}
	if(r == 0){
		r = malloc(sizeof(Rock));
		if(r == 0){
			unlock(&_sock_lock);
			return 0;
		}
		r->dev = d.st_dev;
		r->inode = d.st_ino;
		/*
		 * malloc does not zero, and the tail of this function now
		 * CLOSES a descriptor it finds in cfd -- so a fresh Rock
		 * must carry valid values before it gets there, or the
		 * first close would be of whatever was in that memory.
		 */
		r->cpid = 0;
		r->cfd = -1;
		r->cerr = -1;
		r->next = _sock_rock;
		_sock_rock = r;
	}
	unlock(&_sock_lock);
	memset(&r->raddr, 0, sizeof(r->raddr));
	memset(&r->addr, 0, sizeof(r->addr));
	r->reserved = 0;
	r->announced = 0;
	r->other = -1;
	/*
	 * A Rock is REUSED when the dev/inode match, and the malloc above
	 * does not zero one, so every field that means something has to be
	 * reset here -- which is a rule this tree already carries. A stale
	 * `cpid' would make connect() answer EALREADY for a socket with
	 * nothing in flight, and _sock_connectdone() read from whatever
	 * `cfd' used to be.
	 *
	 * And a connect whose result NOBODY EVER COLLECTED still has its
	 * pipe open, so recycling the Rock is where that descriptor gets
	 * shut. It is one per socket rather than one per connect, which is
	 * where the bound comes from; see the note in connect.c.
	 */
	if(r->cpid != 0 && r->cfd >= 0)
		close(r->cfd);
	r->cpid = 0;
	r->cfd = -1;
	r->cerr = -1;
	return r;
}

int
_sock_data(int cfd, char *net, int domain, int stype, int protocol, Rock **rp)
{
	int n, fd;
	Rock *r;
	char name[Ctlsize];

	/* get the data file name */
	n = read(cfd, name, sizeof(name)-1);
	if(n < 0){
		close(cfd);
		errno = ENOBUFS;
		return -1;
	}
	name[n] = 0;
	n = strtoul(name, 0, 0);
	snprintf(name, sizeof name, "/net/%s/%d/data", net, n);

	/* open data file */
	fd = open(name, O_RDWR);
	close(cfd);
	if(fd < 0){
		errno = ENOBUFS;
		return -1;
	}

	/* hide stuff under the rock */
	snprintf(name, sizeof name, "/net/%s/%d/ctl", net, n);
	r = _sock_newrock(fd);
	if(r == 0){
		close(fd);
		errno = ENOBUFS;
		return -1;
	}
	r->domain = domain;
	r->stype = stype;
	r->protocol = protocol;
	strcpy(r->ctl, name);
	if(rp)
		*rp = r;
	return fd;
}

/*
 * SOCK_NONBLOCK and SOCK_CLOEXEC ride in the type argument (Linux).
 * They are taken off before the type is examined or recorded -- so
 * getsockopt(SO_TYPE) still answers SOCK_STREAM -- and applied to the
 * new descriptor exactly as the equivalent fcntl calls would be, which
 * is what read() and connect() consult. See <sys/socket.h> for what it
 * cost while they were defined as 0.
 */
int
_sock_typeflags(int fd, int flags)
{
	int fl;

	if(fd < 0)
		return fd;
	if(flags & SOCK_NONBLOCK){
		fl = fcntl(fd, F_GETFL, 0);
		if(fl < 0 || fcntl(fd, F_SETFL, fl|O_NONBLOCK) < 0)
			goto bad;
	}
	if(flags & SOCK_CLOEXEC)
		if(fcntl(fd, F_SETFD, FD_CLOEXEC) < 0)
			goto bad;
	return fd;
bad:
	close(fd);
	return -1;
}

/* Version marker for socknonblock-test.c; see the Testing notes. */
int _socknbmark;

int
socket(int domain, int stype, int protocol)
{
	Rock *r;
	int cfd, fd, n, tflags;
	int pfd[2];
	char *net;

	tflags = stype & (SOCK_NONBLOCK|SOCK_CLOEXEC);
	stype &= ~(SOCK_NONBLOCK|SOCK_CLOEXEC);

	switch(domain){
	case PF_INET:
	case PF_INET6:
		/* get a free network directory */
		switch(stype){
		case SOCK_DGRAM:
			net = "udp";
			cfd = open("/net/udp/clone", O_RDWR);
			break;
		case SOCK_STREAM:
			net = "tcp";
			cfd = open("/net/tcp/clone", O_RDWR);
			break;
		case SOCK_RDM:
			net = "il";
			cfd = open("/net/il/clone", O_RDWR);
			break;
		default:
			errno = EPROTONOSUPPORT;
			return -1;
		}
		if(cfd < 0)
			return -1;
		return _sock_typeflags(_sock_data(cfd, net, domain, stype, protocol, 0), tflags);
	case PF_UNIX:
		if(pipe(pfd) < 0)
			return -1;
		r = _sock_newrock(pfd[0]);
		if(r == 0){
			close(pfd[0]);
			close(pfd[1]);
			errno = ENOBUFS;
			return -1;
		}
		r->domain = domain;
		r->stype = stype;
		r->protocol = protocol;
		r->other = pfd[1];
		return _sock_typeflags(pfd[0], tflags);
	default:
		errno = EPROTONOSUPPORT;
		return -1;
	}
}

int
issocket(int fd)
{
	Rock *r;

	r = _sock_findrock(fd, 0);
	return (r != 0);
}

/*
 * Write a control message to a socket's Plan9 ctl file.
 * Returns 0 on success, -1 on error (errno set).
 */
static int
sockctl(int fd, const char *msg)
{
	Rock *r;
	int cfd, n;

	r = _sock_findrock(fd, NULL);
	if(r == NULL || r->ctl[0] == '\0'){
		errno = ENOTSOCK;
		return -1;
	}
	cfd = open(r->ctl, O_WRONLY);
	if(cfd < 0)
		return -1;
	n = strlen(msg);
	if(write(cfd, msg, n) != n){
		close(cfd);
		return -1;
	}
	close(cfd);
	return 0;
}

int
getsockopt(int fd, int level, int opt, void *v, int *len)
{
	Rock *r;

	r = _sock_findrock(fd, NULL);

	switch(level){
	case SOL_SOCKET:
		switch(opt){
		case SO_ERROR:
			/*
			 * THIS RETURNED 0 UNCONDITIONALLY, which is the stub
			 * that answers as though it had done the work -- the
			 * commonest bug in this tree -- and it is the whole of
			 * what an asynchronous connect reports through. Tcl
			 * reads it to find out whether `socket -async'
			 * succeeded or failed (tclUnixSock.c:1420).
			 *
			 * _sock_connectdone() waits for a connect still in
			 * flight rather than answering 0 for it; see the note
			 * at the top of network/connect.c for why waiting is
			 * the lesser evil while select() reports every write
			 * descriptor ready at once.
			 */
			if(*len >= (int)sizeof(int)){
				*(int*)v = (r == NULL) ? 0 : _sock_connectdone(r);
				*len = sizeof(int);
			}
			return 0;
		case SO_TYPE:
			if(r == NULL){ errno = ENOTSOCK; return -1; }
			if(*len >= (int)sizeof(int)){
				*(int*)v = r->stype;
				*len = sizeof(int);
			}
			return 0;
		case SO_RCVBUF:
		case SO_SNDBUF:
			if(*len >= (int)sizeof(int)){
				*(int*)v = 65536;
				*len = sizeof(int);
			}
			return 0;
		case SO_KEEPALIVE:
		case SO_REUSEADDR:
		case SO_BROADCAST:
		case SO_OOBINLINE:
		case SO_DEBUG:
		case SO_DONTROUTE:
		case SO_ACCEPTCONN:
			if(*len >= (int)sizeof(int)){
				*(int*)v = 0;
				*len = sizeof(int);
			}
			return 0;
		case SO_RCVTIMEO:
		case SO_SNDTIMEO:
			if(*len >= (int)sizeof(struct timeval)){
				memset(v, 0, sizeof(struct timeval));
				*len = sizeof(struct timeval);
			}
			return 0;
		case SO_LINGER:
			if(*len >= (int)sizeof(struct linger)){
				memset(v, 0, sizeof(struct linger));
				*len = sizeof(struct linger);
			}
			return 0;
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	case IPPROTO_TCP:
		switch(opt){
		case TCP_NODELAY:
		case TCP_MAXSEG:
			if(*len >= (int)sizeof(int)){
				*(int*)v = 0;
				*len = sizeof(int);
			}
			return 0;
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	case IPPROTO_IP:
		switch(opt){
		case IP_TTL:
		case IP_TOS:
			if(*len >= (int)sizeof(int)){
				*(int*)v = 0;
				*len = sizeof(int);
			}
			return 0;
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	case IPPROTO_IPV6:
		switch(opt){
		case IPV6_V6ONLY:
			/* Plan9 opens dual-stack by default; report not v6only */
			if(*len >= (int)sizeof(int)){
				*(int*)v = 0;
				*len = sizeof(int);
			}
			return 0;
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	default:
		errno = ENOPROTOOPT;
		return -1;
	}
}

int
setsockopt(int fd, int level, int opt, void *v, int len)
{
	int ival;

	ival = (v != NULL && len >= (int)sizeof(int)) ? *(int*)v : 0;
	(void)ival;

	switch(level){
	case SOL_SOCKET:
		switch(opt){
		case SO_KEEPALIVE:
			if(ival)
				return sockctl(fd, "keepalive 120000");
			return 0;
		case SO_REUSEADDR:
		case SO_BROADCAST:
		case SO_OOBINLINE:
		case SO_DEBUG:
		case SO_DONTROUTE:
		case SO_SNDBUF:
		case SO_RCVBUF:
		case SO_LINGER:
			/* Plan9 handles these transparently or they have no equivalent */
			return 0;
		case SO_RCVTIMEO: {
			/* map struct timeval to milliseconds for Plan9 readtimeout */
			char buf[40];
			long long ms;
			struct timeval *tv = (struct timeval *)v;
			if(tv == NULL || len < (int)sizeof(struct timeval))
				return 0;
			ms = (long long)tv->tv_sec * 1000 + tv->tv_usec / 1000;
			if(ms <= 0) return 0;
			snprintf(buf, sizeof buf, "readtimeout %lld", ms);
			sockctl(fd, buf);	/* best-effort; ignore error */
			return 0;
		}
		case SO_SNDTIMEO: {
			char buf[40];
			long long ms;
			struct timeval *tv = (struct timeval *)v;
			if(tv == NULL || len < (int)sizeof(struct timeval))
				return 0;
			ms = (long long)tv->tv_sec * 1000 + tv->tv_usec / 1000;
			if(ms <= 0) return 0;
			snprintf(buf, sizeof buf, "writetimeout %lld", ms);
			sockctl(fd, buf);
			return 0;
		}
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	case IPPROTO_TCP:
		switch(opt){
		case TCP_NODELAY:
			if(ival)
				return sockctl(fd, "nodelay");
			return 0;
		case TCP_MAXSEG:
			return 0;
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	case IPPROTO_IP:
		switch(opt){
		case IP_TTL:
		case IP_TOS:
		case IP_HDRINCL:
		case IP_OPTIONS:
		case IP_MULTICAST_IF:
		case IP_MULTICAST_TTL:
			/* Plan9 kernel manages these; accept silently */
			return 0;

		/*
		 * IP_MULTICAST_LOOP gets a DIFFERENT answer from its two
		 * neighbours above, and the asymmetry is the point.
		 *
		 * Loopback of one's own multicast is ON by default here as
		 * everywhere, so a caller ENABLING it is asking for the state
		 * the socket is already in: that is "nothing to do", and 0 is
		 * the true answer. A caller DISABLING it is asking for
		 * something this stack cannot do, and answering 0 would tell
		 * it the packets have stopped coming back when they have not.
		 *
		 * *A stub that answers "failure" is not the same as one that
		 * answers "nothing to do"* -- the commonest bug shape in this
		 * tree -- and the two halves of this option fall on opposite
		 * sides of that line, so they are answered separately rather
		 * than lumped in above.
		 */
		case IP_MULTICAST_LOOP:
			if(ival)
				return 0;
			errno = ENOPROTOOPT;
			return -1;

		/*
		 * IP_ADD_MEMBERSHIP / IP_DROP_MEMBERSHIP are deliberately NOT
		 * listed, so they reach the default below and answer
		 * ENOPROTOOPT.
		 *
		 * Plan 9 CAN do this -- `/net/udp/N/ctl' takes `addmulti' and
		 * `remmulti' -- so this is a gap rather than a limit, and it
		 * wants its own round with something that measures it.
		 * Accepting silently in the meantime would be the worst of
		 * the three options available: a program would believe it had
		 * joined a group and then receive nothing, with no error
		 * anywhere to say why. The names are declared in
		 * <netinet/in.h> so that such a program COMPILES and gets a
		 * truthful refusal at run time.
		 */
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	case IPPROTO_IPV6:
		switch(opt){
		case IPV6_V6ONLY:
		case IPV6_MULTICAST_HOPS:
		case IPV6_MULTICAST_IF:
		case IPV6_MULTICAST_LOOP:
		case IPV6_UNICAST_HOPS:
		case IPV6_RECVPKTINFO:
			/* Plan9 is dual-stack by default; accept silently */
			return 0;
		default:
			errno = ENOPROTOOPT;
			return -1;
		}
	default:
		errno = ENOPROTOOPT;
		return -1;
	}
}
