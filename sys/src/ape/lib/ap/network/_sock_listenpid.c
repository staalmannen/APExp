/*
 * _sock_listenpid.c -- remember which process is listening on a socket,
 * so that close() can end it.
 *
 * WHERE THIS CAME FROM. `socket -server dodo 1` in Tcl, followed by
 * `close $msg`, and then, in a fresh tclsh on a machine with no suite
 * running:
 *
 *	% socket -server {apply {{c a p} {}}} 1
 *	couldn't open socket: address already in use
 *
 * The port was still announced. A closed listening socket must release
 * its port, and this one did not -- for days, across reboots of the
 * interpreter, because nothing but the death of the process group ever
 * freed it.
 *
 * WHY close() COULD NOT DO IT. listen() does not keep the socket in the
 * calling process at all: ap/network/listen.c replaces the descriptor
 * with a PIPE (so that select() works) and forks a child that holds the
 * real network descriptor and blocks in open("/net/tcp/N/listen"). So
 * the parent's close() shuts a pipe, while the announcement is held by
 * a descriptor in another process. Nothing connected the two.
 *
 * killhelpers() in _buf.c ends them all when the program does; that is not
 * enough for one that closes a listener and keeps running, as Tcl's socket
 * tests do.
 *
 * WHAT THIS COSTS IF IT IS WRONG, which is why the owner is recorded.
 * These entries are inherited by every fork, exactly like the atexit
 * handlers. A child that closed an inherited descriptor would kill its
 * PARENT's listener. _buf.c has the same rule written on it in capitals
 * after it cost a round:
 *
 *	ONLY THE PROCESS THAT FORKED THE TIMER MAY KILL IT
 *
 * -- the asymmetry there meant any forked child leaving through exit()
 * took the parent's timer with it. So the owner is stored beside the
 * pid and checked before the kill, and a table inherited by a fork is
 * inert in the child rather than dangerous.
 *
 * SIGKILL rather than SIGTERM: the listener is blocked in an open() that
 * will not return until a call arrives, and the point is to stop it now.
 * _closebuf kills its copy processes the same way.
 *
 * AND THE ENTRY IS KEYED ON THE FILE, NOT ON THE DESCRIPTOR NUMBER,
 * which the first version of this file got wrong and which cost a whole
 * suite run. A descriptor number is reused constantly; nothing clears an
 * entry when one is retired by dup2() or by a raw _CLOSE() that does not
 * go through close(). So a stale pid could sit against a number that had
 * come back as something else entirely, and the next close() of it would
 * SIGKILL a live and unrelated process.
 *
 * kill() is what makes that certain rather than theoretical: it opens
 * /proc/N/note and CLOSES it, so every kill from here re-enters this
 * function on whatever descriptor number that open happened to get.
 *
 * What it looked like from outside was the suite freezing in chanio.test
 * at low CPU -- and _buf.c already says why that is the expected shape:
 * kill the timer process or a copy process and every blocking select()
 * that needs a wakeup waits for ever. Same family as the timer bug two
 * hundred lines away, reached by a different route.
 *
 * So dev/ino are recorded with the pid and checked with fstat() before
 * the kill. A reused number does not match, and a reused number is
 * exactly the dangerous case.
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "lib.h"
#include "sys9.h"

typedef struct Lproc Lproc;
struct Lproc {
	int		pid;	/* the listening process, 0 for none */
	int		owner;	/* the process that forked it */
	dev_t		dev;	/* the file this descriptor WAS, so that a */
	ino_t		ino;	/* number that came back as something else */
};				/* cannot be mistaken for it */

static Lproc lproc[OPEN_MAX];

/*
 * WHAT ACTUALLY HAPPENED, ON DEMAND. Two rounds went on guesses about
 * why a closed listener still held its port -- an ordering that turned
 * out not to matter, and a teardown that turned out not to close the
 * descriptor. Both were reasoning where a printed line would have
 * settled it in one run, which is this tree's oldest rule.
 *
 * $APEXP_LISTENDEBUG turns on one line per decision, on standard error.
 * write(2) and a hand-rolled number: stdio here would pull the whole of
 * it into close.o, which every program links.
 */
int
_sock_listenmark(void)
{
	return 9;	/* 9: a child keeps the socket that its parent closes */
}

/*
 * The debug lines moved to plan9/_apdbg.c when _buf.c wanted the same
 * instrument; this is the shim that keeps the wording here.
 */
static void
dbg(const char *what, int fd, int pid)
{
	_apdbg(what, "fd", fd, "pid", pid);
}

void
_sock_setlisten(int fd, int pid)
{
	struct stat st;

	if(fd < 0 || fd >= OPEN_MAX)
		return;
	if(fstat(fd, &st) < 0)
		return;			/* cannot identify it: do not record it */
	lproc[fd].pid = pid;
	lproc[fd].owner = getpid();
	lproc[fd].dev = st.st_dev;
	lproc[fd].ino = st.st_ino;
	dbg("recorded a listener", fd, pid);
}

/* Cached: this is on the path of every close() in every program. */
static int
listendbg(void)
{
	static int on = -1;

	if(on < 0)
		on = getenv("APEXP_LISTENDEBUG") != 0;
	return on;
}

/*
 * close() is about to close fd: the process that listens for it, if it is
 * ours to end, for _sock_endlisten() once fd is closed.  Otherwise 0.
 */
int
_sock_takelisten(int fd)
{
	struct stat st;
	int pid;

	if(fd < 0 || fd >= OPEN_MAX)
		return 0;
	if((pid = lproc[fd].pid) <= 0){
		/*
		 * NOT under the general $APEXP_DEBUG: every close of every
		 * descriptor in every program comes through here, and
		 * almost none of them has a listener, so this one line
		 * drowned the read() and select() traces it was sitting
		 * beside -- three lines of noise per useful line under vts.
		 * It is kept for $APEXP_LISTENDEBUG, whose whole subject
		 * is this table, and where "nothing was recorded for this
		 * fd" is a real answer.
		 */
		if(listendbg() != 0)
			dbg("close of a descriptor with no listener", fd, 0);
		return 0;
	}
	/*
	 * IS THIS STILL THE SAME FILE? If the number has come back as
	 * something else the entry is stale, and killing on it would kill
	 * a live process that has nothing to do with this descriptor.
	 * Clear it and do nothing -- the listener it named is unreachable
	 * from here either way, and a wrong kill is far worse than a
	 * missed one.
	 */
	if(fstat(fd, &st) < 0
	|| st.st_dev != lproc[fd].dev || st.st_ino != lproc[fd].ino){
		lproc[fd].pid = 0;
		lproc[fd].owner = 0;
		dbg("STALE: fstat says this is a different file now", fd, pid);
		return 0;
	}
	/*
	 * Forget it either way: an inherited entry must not be retried,
	 * and the number is about to be reused.
	 */
	lproc[fd].pid = 0;
	if(lproc[fd].owner != getpid()){
		dbg("NOT OURS: recorded by another process", fd, pid);
		return 0;		/* not ours to kill -- see above */
	}
	lproc[fd].owner = 0;
	return pid;
}

/*
 * The socket is closed: let its listener go, and wait until it has.
 *
 * SIGTERM and not SIGKILL.  A child of fork() may have the socket still, or a
 * dup() of it: php's http tests open the socket, fork the server and close it
 * in the parent, and the server lost its listener.  The listener (tick() in
 * listen.c) sees whether anybody has the other end of its pipe, and ends when
 * nobody does.
 *
 * Waiting is needed because a note is asynchronous: until the listener has
 * gone, the very next bind() finds the port in use.  After a fork() it may
 * well stay, so then we do not wait for long.
 */
void
_sock_endlisten(int pid)
{
	extern int _forked;		/* fork.c */
	int i, n, e;

	e = errno;
	dbg("ending the listener", -1, pid);
	n = _forked ? 12 : 60;
	for(i = 0; kill(pid, 0) == 0; i++){
		if(i >= n){
			dbg("...it goes on: somebody has the socket", -1, pid);
			break;
		}
		if(i%10 == 0)
			kill(pid, SIGTERM);
		_SLEEP(i < 10 ? 1 : 20);
	}
	errno = e;
}
