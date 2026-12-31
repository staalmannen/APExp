#include <errno.h>
#include <signal.h>
#include "lib.h"
#include "sys9.h"

/*
 * write() to a descriptor with O_APPEND.
 *
 * 9P has no "write at the end": it is a seek and a write, and another
 * process that seeks in between writes over ours, or we over its
 * (append-test: 1280 of 2050 bytes gone).  DMAPPEND would do it, but that
 * is a property of the file, for every program, and for good.
 *
 * So those who append take turns.  The lock is a file in #s, created with
 * OEXCL and named after the qid of the file: #s is the kernel's, the same
 * in every name space, costs no 9P, and with ORCLOSE the kernel removes
 * the file when a process dies with it.
 *
 * What it does not do: hold off a program that is not APExp's (rc's >>), or
 * one on another machine.  And who cannot get the lock writes without,
 * which is what everybody did before.
 *
 * The signals wait until we have let go of it: a handler could append to
 * the same file, or never come back here.
 */

extern sigset_t	*_sigstate(char**);
extern void	_sigdeliver(void);
extern struct Thread	*(*_threadself)(void);

enum {
	YIELDS	= 50,		/* first only let the others run */
	TRIES	= YIELDS+1000,	/* then sleep(1), which can be 10 ms */
};

/* does it need a lock, and which?  No malloc: we can be in a handler. */
static int
askkey(int d, Fdinfo *fi)
{
	unsigned char b[1024], *p;
	unsigned long long k;
	int i;

	/* size[2] type[2] dev[4] qid.type[1] qid.vers[4] qid.path[8] ... */
	if(_FSTAT(d, b, sizeof b) < 21)
		return -1;
	/* a file server's (#M), and one that does not append by itself */
	if(b[2] != 'M' || b[3] != 0 || (b[8] & (QTAPPEND|QTDIR)))
		return -1;
	p = b+13;
	k = 0;
	for(i = 7; i >= 0; i--)
		k = k<<8 | p[i];
	fi->appkey = k;
	return 1;
}

static void
lockname(char *s, unsigned long long k)
{
	char *p;
	int i;

	for(p = "#s/append."; *p; )
		*s++ = *p++;
	for(i = 60; i >= 0; i -= 4)
		*s++ = "0123456789abcdef"[(k>>i) & 15];
	*s = 0;
}

static int
take(char *name)
{
	int i, fd;

	for(i = 0; i < TRIES; i++){
		fd = _CREATE(name, OWRITE|OEXCL|ORCLOSE|OCEXEC, 0600);
		if(fd >= 0)
			return fd;
		_syserrno();
		if(errno != EEXIST)
			break;
		_SLEEP(i < YIELDS? 0: 1);
	}
	return -1;
}

long
_append(int d, const void *buf, long n)
{
	Fdinfo *fi;
	sigset_t *m, old;
	char name[32], *p;
	int fd, e, werr;

	fi = &_fdinfo[d];
	e = errno;
	if(fi->appstate == 0)
		fi->appstate = askkey(d, fi);
	if(fi->appstate < 0){
		_SEEK(d, 0, 2);
		n = _PWRITE(d, (void*)buf, n, -1LL);
		if(n < 0)
			_syserrno();
		return n;
	}
	lockname(name, fi->appkey);
	m = _sigstate(&p);
	old = *m;
	*m = ~(sigset_t)0;
	fd = take(name);
	_SEEK(d, 0, 2);
	n = _PWRITE(d, (void*)buf, n, -1LL);
	werr = e;
	if(n < 0){
		_syserrno();
		werr = errno;
	}
	if(fd >= 0){
		/* a fork() in another thread has a copy, and that one is open */
		if(_threadself)
			_REMOVE(name);
		_CLOSE(fd);
	}
	*m = old;
	_sigdeliver();
	errno = werr;
	return n;
}
