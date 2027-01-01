#include <_apetypes.h>
#include <sys/types.h>
#include <sys/limits.h>
#include <fcntl.h>
#include <ureg.h>

/* pthread lib.h */
#include <signal.h>
#include <pthread.h>
#include "sys9.h"

#define nelem(a)	(sizeof(a)/sizeof((a)[0]))

struct Thread {
	int		inuse;
	pid_t		pid;

	Lock		l;
	int		exited;
	void		*ret;
	sigset_t	sigset;
	int		state;		/* cancel state: 0=enable, 1=disable */
	int		canceltype;	/* cancel type: 0=deferred, 1=async */
	int		cancelled;	/* cancellation pending */
	int		created;	/* by pthread_create, so not the main thread */
	int		detached;	/* nobody will join it */
	int		done;		/* semaphore: 1 when it has exited */
	char		sigpend[NSIG];	/* blocked, and has come */
	void		*(*f)(void*);
	void		*arg;
	int		forkret;	/* what rfork() said to the creator */
	void		*stk;		/* to free() when it is over */
	char		*stktop;	/* 0: the kernel's stack will do */
};
typedef struct Thread Thread;

#ifdef __cplusplus
extern "C" {
#endif

extern void	_syserrno(void);

extern Thread*	_pthreadalloc(void);
extern void	_pthreadsetpid(Thread*, pthread_t);
extern Thread*	_pthreadnew(pthread_t);
extern Thread*	_pthreadget(pthread_t);
extern void	_pthreadkeydtors(void);
extern void	_pthreadkeyforget(void*);
extern void	_pthreadfree(Thread*);
extern int	_pthreadlive(void);

/* plan9/callmain.c: the handlers that a thread is in; arch/notetramp.c */
#define NOTESTK	4096
extern void	*_notestk;

/* thread/_stack.c */
#if defined(__x86_64__) || defined(__i386__) || defined(__arm64__) || defined(__riscv)
#define _SHAREDSTACKS	1
#endif
#define _THREADSTK	(sizeof(void*) == 8 ? 8*1024*1024 : 4*1024*1024)
typedef struct Mainargs {
	int	(*f)(int, char**);
	int	argc;
	char	**argv;
} Mainargs;
extern void	(*_mainstack)(void (*)(Mainargs*), Mainargs*);
extern int	_threadstack(Thread*, const pthread_attr_t*);
extern char	*_privsp;
extern void	_offstack(void (*)(void*), Thread*);
extern void	_onstack(void*, void (*)(void*), void*);	/* arch/ */

#ifdef __cplusplus
}
#endif

/* end pthread lib.h */

typedef struct Ureg Ureg;

/* mux buf for selecting (see _buf.c) */
enum {
	READMAX = 8192,			/* read at most this much with _READ */
	PERFDMAX = 2*READMAX,		/* stop _READing an fd when it has this much */
	INITBUFS = 4,			/* allow enough room for this many PERFDMAX */
};

typedef struct Muxbuf {
	int n;				/* # unprocessed chars in buf */
	unsigned char*	putnext;	/* place for copy process to put next data */
	unsigned char*	getnext;	/* place for parent process to get next data */
	/*
	 * AN int, NOT A char. It was a `char`, so a descriptor was
	 * truncated to eight signed bits on the way into the slot:
	 * 128 and up read back negative, and **255 read back as -1,
	 * which is this field's own marker for a FREE SLOT** -- so a
	 * process that reached descriptor 255 would have handed its
	 * buffer to the next caller that asked for one. OPEN_MAX is
	 * 256 and select-test.c section 11 reached 136 by ordinary
	 * dup, so the range is real rather than theoretical.
	 *
	 * This moves every field below it. Every object that touches a
	 * Muxbuf must therefore be rebuilt together -- mk nuke, not an
	 * incremental build; see the HFILES note in CLAUDE.md for what
	 * a half-rebuilt shared struct looks like from the outside.
	 */
	int		fd;		/* fd for which this is a buffer */
	unsigned char	eof;		/* true if eof after current data exhausted */
	unsigned char	roomwait;	/* true if copy process is waiting for room */
	unsigned char	datawait;	/* true if parent process is waiting for data */
	int		copypid;	/* pid of copyproc */
	unsigned char	data[PERFDMAX];
	/*
	 * APPENDED, and deliberately after `data' -- see the note above.
	 * Every existing field keeps its offset, so a half-rebuilt tree
	 * still agrees about all of them. sizeof(Muxbuf) changes, so
	 * Muxseg's layout does: this still needs `mk distclean'.
	 *
	 * ON-DEMAND READING, for terminals only. The copy process used to
	 * read its descriptor continuously for the life of the caller,
	 * wanted or not -- which is right for a pipe nobody else reads
	 * and WRONG for a console, where it steals input from every other
	 * program sharing the window. Measured: with an interactive bash
	 * in a rio window, `echo $SHELL' typed into a vtwin running there
	 * arrived as `e c h $ S L' at the terminal and `o HEL' at bash's
	 * own prompt -- the two readers partitioned it exactly.
	 *
	 *	ondemand  this buffer's fd is a terminal: do not read ahead
	 *	want      a reader has asked and has not been answered yet
	 *	readwait  the copy process is asleep waiting for `want'
	 *
	 * `want' is STATE, not an event, and is always tested under
	 * mux->lock -- so a request that arrives while the copy process
	 * is between the unlock and its own test is seen rather than
	 * lost.
	 */
	unsigned char	ondemand;
	unsigned char	want;
	unsigned char	readwait;
} Muxbuf;

/* be sure to change _fdinfo[] init in _fdinfo if you change this */
typedef struct Fdinfo{
	unsigned long	flags;
	unsigned long	oflags;
	uid_t	uid;
	gid_t	gid;	
	char		*name;
	/*
	 * the following is used if flags&FD_BUFFERED
	 */
	Muxbuf	*buf;	/* holds buffered data and state */
	/*
	 * O_APPEND, unistd/_append.c: the lock of this file.  It is the
	 * file's, so a dup() has it too, and close() and open() forget it.
	 */
	int	appstate;	/* 0: not asked yet, 1: has one, -1: needs none */
	unsigned long long	appkey;	/* its qid.path */
} Fdinfo;

extern long	_append(int, const void*, long);

/* #define FD_CLOEXEC 1 is in fcntl.h */

#define FD_ISOPEN	0x2
#define FD_BUFFERED	0x4
#define FD_BUFFEREDX	0x8
#define FD_ISTTY	0x20
/*
 * Is this descriptor a REGULAR FILE? Asked once and remembered, because
 * read() needs it on every non-blocking read and a stat per read on a
 * socket in an event loop would be a real cost. Two bits, so that "not
 * asked yet" is distinguishable from "asked, and it is not".
 *
 * LIKE FD_ISTTY, THESE GO STALE ACROSS AN EXEC -- the flags word travels
 * in $_fdinfo while the descriptor behind it may have been redirected,
 * which is exactly the bug _fdinfo.c records for FD_ISTTY. They are
 * cleared there on the way back in, so the first read asks again.
 */
#define FD_REGCHECKED	0x40
#define FD_ISREG	0x80

/*
 * Is this descriptor a regular file?  Cached in the two flag bits
 * above, so it costs one fstat per descriptor and nothing after.
 * read() has used it since the O_NONBLOCK-on-a-regular-file fix.
 *
 * select() does NOT use it and must not: _isregular answers "O_NONBLOCK
 * does not apply here", select needs "this cannot block", and on Plan 9
 * those differ -- _dirtostat calls every file reached through a 9P mount
 * regular, rio's /dev/mouse among them.  _selregular is the strict form;
 * read.c says at length what the difference cost.
 */
extern int _isregular(int);
extern int _selregular(int);

#define MAXSIG (NSIG-1)

extern Fdinfo	_fdinfo[];

extern void	_threadsinit(void);
extern int	_finishing;
extern void	(*_endthreads)(int);
extern void	_ishelper(void);
extern Thread	*(*_threadself)(void);	/* signal/sigprocmask.c */
extern void	_sigforked(sigset_t);
extern sigset_t	*_sigstate(char**);
extern void	_sigdeliver(void);
extern void	_sigcall(int, char*, Ureg*);
#define BIT(s)	((sigset_t)2<<(s))	/* as in signal/sigset.c */
struct _sigact {
	int		set;		/* by sigaction() */
	int		flags;
	sigset_t	mask;
};
extern struct _sigact	_sigact[];
extern void	_noteexit(char*);
extern int	_sessleader;
extern void	(*_sighdlr[])(int);
extern char	*_sigstring(int);
extern int	_stringsig(char *);
extern long	_psigblocked;
extern int	_startbuf(int);
extern void	_bufwaitfresh(int);
extern int	_selbuf(int);
extern void	_closebuf(int);
extern int	_killwait(int);
extern void	_helpers(void);
extern int _readbuf(int, void*, int, int);
extern int _peekbuf(int, void*, int, int);
extern void	_detachbuf(void);
extern void	_finish(int, char *);
extern char	*_ultoa(char *, unsigned long);
extern int	_notehandler(void *, char *);
extern void	_notetramp(int, void (*)(int, char*, Ureg*), Ureg*, char*);
extern void	_syserrno(void);
extern int	_getpw(int *, char **, char **);
extern int _isatty(int);
extern void _fdinit(char*, char*);


void checkbug(char *, int);

/*
 * ap/network/_sock_listenpid.c. Declared here rather than in priv.h
 * because close() needs the second one and does not otherwise know
 * anything about sockets; priv.h would bring struct sockaddr with it.
 * A missing prototype would corrupt the argument -- sizeof is 32-bit
 * here -- so it is declared rather than assumed.
 */
extern void _sock_setlisten(int, int);
extern int	_sock_takelisten(int);
extern void	_sock_endlisten(int);
extern int  _sock_listenmark(void);	/* which libap is linked in */
extern int  _execmark(void);		/* which libap is linked in */

/*
 * ap/plan9/tty.c -- the console's raw/cooked switch, owned in ONE
 * place. Plan 9 has no per-flag terminal control: /dev/consctl's
 * "rawon" stops echo and line assembly together, namespace-wide, and
 * the descriptor must stay open for it to hold. termios and getpass
 * both go through here; two files each keeping their own consctl
 * descriptor would fight, the last close dropping the console back to
 * cooked under the other one.
 *
 * _tty_raw() is absolute and returns the PREVIOUS state (0 or 1), or
 * -1 if the mode could not be changed. Asking for the state it is
 * already in is not a failure and does not touch consctl.
 */
extern int  _tty_raw(int);
extern int  _tty_israw(void);
extern int  _ttymark(void);		/* which libap is linked in */
extern int  _fdinfomark(void);		/* ditto, for _fdinfo.c */
extern int  _tempmark(void);		/* ditto, for temp/mktemp.c */
extern int  _bufmark(void);		/* ditto, for plan9/_buf.c */

/* ap/malloc/malloc.c -- read $APEXP_MALLOCMAX. Called from _apemain
 * ONLY: the allocator cannot read it itself, because environ is made
 * by a malloc and getenv does not check for null. */
extern void _malloc_watchinit(void);

/* ap/plan9/_apdbg.c -- one debug line, under $APEXP_DEBUG. Labels may be 0. */
/*
 * The process file-creation mask. umask() owns it; open() and mkdir()
 * are the only two callers, which is why it is here rather than in
 * <sys/stat.h> -- it is libap's own state, not a POSIX interface.
 */
extern mode_t _umaskbits(void);
extern int _umaskmark(void);		/* which libap is linked in */

extern int _apdbgon(void);
extern void _apdbg(const char *msg, const char *l1, int v1,
	const char *l2, int v2);
