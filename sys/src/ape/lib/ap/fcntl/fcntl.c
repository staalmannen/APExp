#include "lib.h"
#include <unistd.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>	/* getenv */
#include <string.h>
#include "sys9.h"

/*
 * ADVISORY RECORD LOCKS ARE ACCEPTED AND NOT ENFORCED.
 *
 * Plan 9 has no byte-range locks and no way to build them: 9P has no
 * lock message, and the one exclusion the kernel offers (DMEXCL, the
 * `l' mode bit) is a different contract -- it refuses a second OPEN,
 * it is set on the FILE rather than taken by a process, and it would
 * turn a caller's advisory lock into a mandatory one on everybody.
 *
 * F_GETLK/F_SETLK/F_SETLKW used to answer EINVAL, which is the
 * stub-answers-FAILURE family again: a caller cannot tell "this
 * platform has no locks" from "somebody holds the lock", and the
 * ordinary caller retries and then gives up.  NetHack's lock_file()
 * did exactly that on `perm' -- ten retries, then "Some other process
 * has an unnatural grip" -- on a file nobody held, and no chmod could
 * help because the call never looked at the file.
 *
 * So the default is the answer that lets ordinary code run: SETLK and
 * SETLKW succeed, and GETLK reports F_UNLCK, "nothing would conflict".
 * WHAT THAT COSTS, recorded rather than hidden: two processes that rely
 * on the lock for mutual exclusion get none.  For the usual caller --
 * one program guarding its own files against a second copy of itself
 * on a single-user machine -- that is the same outcome as a free lock.
 * `$APEXP_FCNTLLOCK=strict' restores the refusal, the `$APEXP_STATVFS'
 * idiom (`stat/statvfs.c').
 *
 * The argument is a POINTER for these three commands.  It used to be
 * fetched as `int' along with everyone else's, which on amd64 keeps the
 * low 32 bits of a 64-bit address; harmless only while nothing read it.
 */
static int lockstrict = -1;

static int
fcntllock_strict(void)
{
	char *s;

	if(lockstrict < 0){
		s = getenv("APEXP_FCNTLLOCK");
		lockstrict = s != 0 && strcmp(s, "strict") == 0;
	}
	return lockstrict;
}

static int
fcntllock(Fdinfo *fi, int cmd, struct flock *fl)
{
	if(fcntllock_strict())
		return EINVAL;
	if(fl == 0)
		return EFAULT;
	switch(fl->l_type){
	case F_RDLCK:
	case F_WRLCK:
	case F_UNLCK:
		break;
	default:
		return EINVAL;
	}
	switch(fl->l_whence){
	case SEEK_SET:
	case SEEK_CUR:
	case SEEK_END:
		break;
	default:
		return EINVAL;
	}
	/* POSIX: a lock needs the matching access mode, or EBADF. */
	if(cmd != F_GETLK){
		if(fl->l_type == F_RDLCK && (fi->oflags&O_ACCMODE) == O_WRONLY)
			return EBADF;
		if(fl->l_type == F_WRLCK && (fi->oflags&O_ACCMODE) == O_RDONLY)
			return EBADF;
	}
	if(cmd == F_GETLK)
		fl->l_type = F_UNLCK;	/* nothing would block it */
	return 0;
}

#define OFL (O_ACCMODE|O_NONBLOCK|O_APPEND)

int
fcntl(int fd, int cmd, ...)
{
	int arg, i, ans, err;
	Fdinfo *fi, *fans;
	struct flock *fl;
	va_list va;
	unsigned long oflags;

	err = 0;
	ans = 0;
	arg = 0;
	fl = 0;
	va_start(va, cmd);
	if(cmd == F_GETLK || cmd == F_SETLK || cmd == F_SETLKW)
		fl = va_arg(va, struct flock *);
	else
		arg = va_arg(va, int);
	va_end(va);
	fi = &_fdinfo[fd];
	if(fd<0 || fd>=OPEN_MAX || !(fi->flags&FD_ISOPEN))
		err = EBADF;
	else switch(cmd){
		case F_DUPFD_CLOEXEC:
		case F_DUPFD:
			/*
			 * A BUFFERED DESCRIPTOR USED TO BE UNDUPLICATABLE,
			 * and the arm that refused it answered `EGREG'.
			 *
			 * Two separate faults. The errno first: EGREG is
			 * APE's own, `_errno.c' maps Plan 9's "ken has left
			 * the building" to it, and `strerror' prints
			 * `Unknown error' -- which is also what an errno out
			 * of range gives, so the two are indistinguishable
			 * from outside. bash's `read7.sub' line 60 is
			 * `read -e -t .001 a <<<abcde': `-e' makes readline
			 * `select()' fd 0, which BUFFERS it, and the
			 * here-string then makes bash save fd 0 with a dup.
			 * It printed `cannot duplicate fd: Unknown error'.
			 *
			 * And the scope is far wider than fcntl, because
			 * `dup()' and `dup2()' are both one line of
			 * `fcntl(.., F_DUPFD, ..)'. So **any APE program that
			 * had ever select()ed a descriptor could no longer
			 * dup it** -- which, since select() is how an event
			 * loop works and dup is how a shell redirects, is a
			 * good deal of ordinary code.
			 *
			 * WHY IT WAS REFUSED, AND WHY CLEARING THE BITS IS
			 * THE ANSWER RATHER THAN AN INVENTION.
			 *
			 * `Muxbuf' is keyed on the descriptor NUMBER
			 * (`_buf.c''s `b->fd'), and `Fdinfo' carries a `buf'
			 * pointer beside the flag. Copy `fi->flags' wholesale
			 * onto a new number and `_readbuf' finds
			 * `b->fd != fd' and answers EBADF on every read --
			 * so simply deleting the arm would trade a refusal
			 * for a descriptor that reads as broken, which is
			 * worse. That is what the arm was protecting against.
			 *
			 * But those two bits are **facts about a descriptor
			 * number in one process image, not about the open
			 * file** -- which is the invariant `_fdinfo.c' already
			 * states for FD_BUFFEREDX, and `sfdinit' already
			 * scrubs exactly this pair on exec for exactly this
			 * reason, in exactly these two lines. The kernel's
			 * `_DUP' gives a real second descriptor on the same
			 * open file; what it does not give is a second
			 * Muxbuf, and the new number must not claim one.
			 * FD_ISTTY and FD_ISREG are facts about the FILE and
			 * are carried over unchanged.
			 *
			 * THE LIMIT, recorded rather than hidden: bytes the
			 * copy process has already drained into the Muxbuf
			 * are not visible through the new descriptor, so the
			 * two do not share a read position the way POSIX says
			 * two dups of one open file description do. There is
			 * nowhere to put them -- a Muxbuf cannot be split --
			 * and a reader of the dup was already competing with
			 * the copy process, which is the keystroke-thief
			 * hazard this tree has measured. Losing that is
			 * strictly better than failing the dup, and the
			 * overwhelming use of dup here (a shell saving a
			 * descriptor to restore later) never reads it at all.
			 */
			oflags = fi->oflags;
			/*
			 * THE KERNEL PICKS THE DESCRIPTOR, NOT `_fdinfo[]`.
			 *
			 * This used to scan `_fdinfo` for the first slot
			 * without FD_ISOPEN and `_DUP(fd, i)` onto it -- and
			 * `_fdinfo` is libap's own bookkeeping, which knows
			 * only about descriptors opened through APE. Anything
			 * libap opened with the raw `_OPEN` syscall is invisible
			 * to it, so the scan called that slot free and the
			 * `_DUP` SILENTLY CLOSED A LIVE FILE.
			 *
			 * `plan9/9nsec.c` was the one that mattered: it opened
			 * `/dev/bintime` with `_OPEN` and caches the descriptor
			 * in a static for the life of the process, because every
			 * `gettimeofday()` reads it. `listen()` opens with
			 * `nfd = dup(fd)`, so one `socket -server` after the
			 * first timestamp could take that descriptor over. The
			 * cached number then names whatever landed there next --
			 * a pipe, a socket -- and `_NSEC`'s `_PREAD` on it never
			 * returns.
			 *
			 * Measured: Tcl's `zlib-9.2` froze with `acid` showing
			 * the test process in `_NSEC` -> `_PREAD(fd=7)` under an
			 * `after 1000`, while its listener process reported
			 * `nfd=0x7` for the socket it had been handed. One
			 * descriptor, two owners.
			 *
			 * `_DUP(fd, -1)` asks the kernel for the lowest free
			 * descriptor, which cannot collide with anything. POSIX
			 * wants the lowest free >= `arg`, so anything below
			 * `arg` is held until we are past it and then released.
			 */
			{
				int held[OPEN_MAX], nheld;

				nheld = 0;
				for(;;){
					ans = _DUP(fd, -1);
					if(ans < 0){
						_syserrno();
						err = errno;
						break;
					}
					if(ans >= arg || nheld >= OPEN_MAX)
						break;
					held[nheld++] = ans;
				}
				for(i = 0; i < nheld; i++)
					_CLOSE(held[i]);
			}
			if(err)
				break;
			if(ans >= OPEN_MAX){
				_CLOSE(ans);
				err = EMFILE;
				break;
			}
			fans = &_fdinfo[ans];
			fans->flags = fi->flags&~FD_CLOEXEC;
			if(cmd == F_DUPFD_CLOEXEC)
				fans->flags |= FD_CLOEXEC;
			/*
			 * The two lines from `_fdinfo.c''s exec scrub, and
			 * the SECOND one is the one that would be forgotten:
			 * clearing the flag without clearing the pointer
			 * leaves a stale `Muxbuf *' behind a bit that says
			 * not to look at it, which is one edit away from
			 * being believed again.
			 */
			fans->flags &= ~(FD_BUFFERED|FD_BUFFEREDX);
			fans->buf = 0;
			fans->oflags = oflags;
			fans->appstate = fi->appstate;
			fans->appkey = fi->appkey;
			fans->uid = fi->uid;
			fans->gid = fi->gid;
			break;
		case F_GETFD:
			ans = fi->flags&FD_CLOEXEC;
			break;
		case F_SETFD:
			fi->flags = (fi->flags&~FD_CLOEXEC)|(arg&FD_CLOEXEC);
			break;
		case F_GETFL:
			ans = fi->oflags&OFL;
			break;
		case F_SETFL:
			fi->oflags = (fi->oflags&~OFL)|(arg&OFL);
			break;
		case F_GETLK:
		case F_SETLK:
		case F_SETLKW:
			err = fcntllock(fi, cmd, fl);
			break;
		}
	if(err){
		errno = err;
		ans = -1;
	}
	return ans;
}

/*
 * Version marker for `dupbuf-test.c'. `pcc -o x x.c' relinks against the
 * INSTALLED libap, so a test built from a fresh pull can run days-old
 * library code and report a pass on it; a test that calls this will not
 * LINK against a libap predating the F_DUPFD fix above. The idiom has
 * paid five times already (`_sock_listenmark', `_execmark', `_ttymark',
 * `_getcwdmark', `_printfmark').
 */
int
_dupmark(void)
{
	return 1;
}

/*
 * Version marker for `fcntllock-test.c': a libap whose F_SETLK still
 * answers EINVAL does not define this, so the test will not link
 * against it.
 */
int
_fcntllockmark(void)
{
	return 1;
}
