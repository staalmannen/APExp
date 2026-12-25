/* posix */
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>

/* bsd extensions */
#include <sys/uio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/un.h>
#include <sys/select.h>
#include <sys/time.h>

#include "lib.h"
#include "sys9.h"
#include "priv.h"

/*
 * ASYNCHRONOUS connect(), and why it needs a process.
 *
 * WHERE THIS CAME FROM. Tcl's socket-14.14 and 14.15 do
 *
 *	set s [socket -async localhost [randport]]
 *
 * and they had been PASSING -- because `randport' certifies a port free
 * by opening and closing a server socket on it, and the listener leak
 * left a process holding the very port it had just certified. The
 * async connect reached that leftover and succeeded. Fixing the leak
 * made the port genuinely dead, the connect genuinely refused, and the
 * error came back from the `socket' command itself. That is when it
 * became visible that **-async had never worked here at all**: this
 * file had no O_NONBLOCK, no EINPROGRESS and no deferred completion.
 *
 * WHY A PROCESS. On Plan 9 a connect is `write(ctl, "connect a!p")',
 * and that write does not return until the conversation is made or
 * refused. There is no "start it and tell me later" form of it. So an
 * asynchronous connect is another process doing the write while the
 * caller returns to its event loop -- the same shape as listenproc, for
 * the same reason.
 *
 * WHAT TCL EXPECTS, read from tclUnixSock.c rather than assumed: the
 * socket is put in non-blocking mode, `connect' is expected to return
 * -1 with EINPROGRESS, a WRITABLE|EXCEPTION handler is registered, and
 * when it fires the result is read with getsockopt(SO_ERROR).
 *
 * select() has to know of it: _sock_select(), below.  A socket that is not
 * connected yet is neither writable nor readable, and its data file must not
 * be READ, which a copy process of plan9/_buf.c does as soon as select() or
 * poll() ask whether it is readable: that read ends at once, and the program
 * then sees an end of file on a connection that has just been made.
 */

extern int	(*_selecthook)(int, fd_set*, fd_set*, fd_set*, struct timeval*);
extern int	_select(int, fd_set*, fd_set*, fd_set*, struct timeval*);

static int	npending;	/* connects nobody has the result of yet */

/* the connect of r is over, or r is; also from socket.c */
void
_sock_settled(Rock *r)
{
	if(r->cpid != 0 && r->cerr < 0 && npending > 0 && --npending == 0)
		_selecthook = 0;
}

/* take the result; waits for it */
static void
settle(Rock *r)
{
	int e, n;

	while((n = read(r->cfd, &e, sizeof e)) < 0 && errno == EINTR)
		;
	_sock_settled(r);
	r->cerr = (n == sizeof e) ? e : 0;
	close(r->cfd);
	r->cfd = -1;
}

/*
 * select() while a connect is under way: the pipe its result comes through
 * stands in for the socket.  Then the socket is writable, and readable too if
 * the connect failed, as on Unix; until then it is neither.
 */
static int
_sock_select(int nfds, fd_set *rfds, fd_set *wfds, fd_set *efds, struct timeval *timeout)
{
	fd_set r, w, e, r0, w0, e0;
	Rock *rk[OPEN_MAX];
	struct timeval t, now, end;
	int i, n, m, top, any, done;

	FD_ZERO(&r0);
	FD_ZERO(&w0);
	FD_ZERO(&e0);
	if(nfds > OPEN_MAX)
		nfds = OPEN_MAX;
	if(rfds != 0)
		r0 = *rfds;
	if(wfds != 0)
		w0 = *wfds;
	if(efds != 0)
		e0 = *efds;
	if(timeout != 0){
		t = *timeout;
		gettimeofday(&end, 0);
		end.tv_sec += t.tv_sec;
		end.tv_usec += t.tv_usec;
		end.tv_sec += end.tv_usec/1000000;
		end.tv_usec %= 1000000;
	}
	for(;;){
		r = r0;
		w = w0;
		e = e0;
		top = nfds;
		any = 0;
		for(i = 0; i < nfds; i++){
			rk[i] = 0;
			if(!FD_ISSET(i, &r0) && !FD_ISSET(i, &w0) && !FD_ISSET(i, &e0))
				continue;
			rk[i] = _sock_findrock(i, 0);
			if(rk[i] == 0 || rk[i]->cpid == 0 || rk[i]->cerr >= 0){
				rk[i] = 0;
				continue;
			}
			any = 1;
			FD_CLR(i, &r);
			FD_CLR(i, &w);
			FD_CLR(i, &e);
		}
		if(any)
			for(i = 0; i < nfds; i++)
				if(rk[i] != 0){
					FD_SET(rk[i]->cfd, &r);
					if(rk[i]->cfd >= top)
						top = rk[i]->cfd + 1;
				}
		n = _select(top, &r, &w, &e, timeout != 0 ? &t : 0);
		if(n < 0)
			return n;
		done = 0;
		if(any && n > 0)
			for(i = 0; i < nfds; i++){
				if(rk[i] == 0)
					continue;
				m = rk[i]->cfd;
				if(m < 0 || !FD_ISSET(m, &r))
					continue;
				settle(rk[i]);
				FD_CLR(m, &r);
				n--;
				done = 1;
				if(FD_ISSET(i, &w0)){
					FD_SET(i, &w);
					n++;
				}
				if(rk[i]->cerr != 0 && FD_ISSET(i, &r0)){
					FD_SET(i, &r);
					n++;
				}
			}
		/* connected, but the question was whether there is data */
		if(n > 0 || !done)
			break;
		if(timeout != 0){
			gettimeofday(&now, 0);
			t.tv_sec = end.tv_sec - now.tv_sec;
			t.tv_usec = end.tv_usec - now.tv_usec;
			if(t.tv_usec < 0){
				t.tv_usec += 1000000;
				t.tv_sec--;
			}
			if(t.tv_sec < 0)
				t.tv_sec = t.tv_usec = 0;
		}
	}
	if(rfds != 0)
		*rfds = r;
	if(wfds != 0)
		*wfds = w;
	if(efds != 0)
		*efds = e;
	return n;
}

/*
 * Do the connect, now, in this process. Returns 0 or an errno; it does
 * NOT leave errno set, because the caller may be a child reporting it
 * down a pipe. close() can clobber errno, so the value is saved first.
 */
static int
doconnect(Rock *r, char *msg)
{
	int cfd, n, e;

	if((cfd = open(r->ctl, O_RDWR)) < 0)
		return errno ? errno : EIO;
	n = write(cfd, msg, strlen(msg));
	e = (n < 0) ? (errno ? errno : EIO) : 0;
	close(cfd);
	return e;
}

/*
 * Start the connect in another process and return -1/EINPROGRESS.
 * Falls back to doing it here if the process cannot be made: a slow
 * answer is better than a false one.
 */
static int
asyncconnect(Rock *r, char *msg)
{
	int p[2], i, e, pid;

	if(pipe(p) < 0)
		goto now;
	/*
	 * RFNOWAIT, as _timerproc uses, so this leaves no wait record for
	 * anyone to reap. Nothing calls wait() for it and a process that
	 * has to be waited for is exactly what this tree has just spent
	 * several rounds cleaning up. RFFDG so the closing below is ours.
	 */
	if((pid = _RFORK(RFFDG|RFPROC|RFNOWAIT)) < 0){
		close(p[0]);
		close(p[1]);
		goto now;
	}
	if(pid == 0){
		_ishelper();
		/*
		 * EVERY OTHER DESCRIPTOR GOES. listen.c records what an
		 * inherited copy of descriptor 1 costs: a Plan 9 pipe
		 * reports end of file only when every copy of the other
		 * end is shut, so a child holding one wedges whoever is
		 * reading it. The ctl file is opened by name below, so
		 * nothing here is needed but the pipe.
		 */
		for(i = 0; i < OPEN_MAX; i++)
			if(i != p[1] && (_fdinfo[i].flags & FD_ISOPEN))
				_CLOSE(i);
		e = doconnect(r, msg);
		_WRITE(p[1], &e, sizeof e);
		_exit(0);	/* _exit: a child must not run atexit handlers */
	}
	close(p[1]);
	/*
	 * A previous connect on this socket whose result nobody read
	 * leaves its pipe open; shut it before overwriting the record, so
	 * the cost is bounded at one descriptor per socket.
	 */
	_sock_settled(r);
	if(r->cpid != 0 && r->cfd >= 0)
		close(r->cfd);
	r->cpid = pid;
	r->cfd = p[0];
	r->cerr = -1;
	npending++;
	_selecthook = _sock_select;
	errno = EINPROGRESS;
	return -1;

now:
	if((e = doconnect(r, msg)) != 0){
		errno = e;
		return -1;
	}
	return 0;
}

/*
 * The result of a connect started above. Called from getsockopt(SO_ERROR).
 * WAITS for the answer -- see the note at the top on why that is better
 * than reporting 0 -- and then forgets it, because POSIX says reading
 * SO_ERROR clears the error.
 */
int
_sock_connectdone(Rock *r)
{
	int e;

	if(r->cpid == 0)
		return 0;
	if(r->cerr < 0)
		settle(r);
	r->cpid = 0;
	e = r->cerr;
	r->cerr = -1;
	return e;
}

int
connect(int fd, void *a, int alen)
{
	Rock *r;
	int n, nfd;
	char msg[8+256+1], file[8+256+1];
	struct sockaddr *sa;
	struct sockaddr_un *runix;
	static int vers;

	r = _sock_findrock(fd, 0);
	if(r == 0){
		errno = ENOTSOCK;
		return -1;
	}
	sa = (struct sockaddr*)a;
	if(sa->sa_family != r->domain){
		errno = EAFNOSUPPORT;
		return -1;
	}
	if(alen > sizeof(r->raddr)){
		errno = ENAMETOOLONG;
		return -1;
	}
	memmove(&r->raddr, a, alen);

	switch(r->domain){
	case PF_INET:
	case PF_INET6:
		/*
		 * Build the message BEFORE deciding who writes it: the
		 * child below needs the same string, and building it twice
		 * is how the two copies drift apart.
		 */
		if(_sock_inport(&r->addr) > 0) {
			snprintf(msg, sizeof msg, "connect %s!%d%s %d",
				_sock_ntop(sa->sa_family, _sock_inip(sa), file, sizeof(file)),
				_sock_inport(sa),
				r->reserved ? "!r" : "",
				_sock_inport(&r->addr));
		} else {
			snprintf(msg, sizeof msg, "connect %s!%d%s",
				_sock_ntop(sa->sa_family, _sock_inip(sa), file, sizeof(file)),
				_sock_inport(sa),
				r->reserved ? "!r" : "");
		}
		if(r->cpid != 0){
			/* one is under way on this socket, or is over */
			if(r->cerr < 0)
				errno = EALREADY;
			else if((n = _sock_connectdone(r)) != 0)
				errno = n;
			else
				errno = EISCONN;
			return -1;
		}
		if((_fdinfo[fd].oflags & O_NONBLOCK) != 0)
			return asyncconnect(r, msg);
		if((n = doconnect(r, msg)) != 0){
			errno = n;
			return -1;
		}
		return 0;
	case PF_UNIX:
		/* null terminate the address */
		if(alen == sizeof(r->raddr))
			alen--;
		*(((char*)&r->raddr)+alen) = 0;

		if(r->other < 0){
			errno = EGREG;
			return -1;
		}

		/* put far end of our pipe in /srv */
		snprintf(msg, sizeof msg, "UD.%d.%d", getpid(), vers++);
		if(_sock_srv(msg, r->other) < 0){
			r->other = -1;
			return -1;
		}
		r->other = -1;

		/* tell server the /srv file to open */
		runix = (struct sockaddr_un*)&r->raddr;
		_sock_srvname(file, runix->sun_path);
		nfd = open(file, O_RDWR);
		if(nfd < 0){
			unlink(msg);
			return -1;
		}
		if(write(nfd, msg, strlen(msg)) < 0){
			close(nfd);
			unlink(msg);
			return -1;
		}
		close(nfd);

		/* wait for server to open it and then remove it */
		read(fd, file, sizeof(file));
		_sock_srvname(file, msg);
		unlink(file);
		return 0;
	default:
		errno = EAFNOSUPPORT;
		return -1;
	}
}

/* version marker for connectselect-test.c */
void
_connselmark(void)
{
}
