#include "../../include/lib.h"
#include "../../include/sys9.h"
#include <signal.h>
#include <setjmp.h>
#include <string.h>

/*
 * A stack to hold pcs when signals nest.  Each thread has its own: _callmain()
 * has the room for it on the kernel's stack, which threads do not share.
 */
#define MAXSIGSTACK 20
typedef struct Pcstack Pcstack;
struct Pcstack {
	int sig;
	void (*hdlr)(int, char*, Ureg*);
	unsigned long long restorepc;
	Ureg *u;
	char msg[ERRMAX];
};
typedef struct Notestk {
	int	n;
	Pcstack	s[MAXSIGSTACK];
} Notestk;
typedef char _notestkfits[sizeof(Notestk) <= NOTESTK? 1: -1];
#define	nstack	(((Notestk*)_notestk)->n)
#define	pcstack	(((Notestk*)_notestk)->s)

static void notecont(void);

void
_notetramp(int sig, void (*hdlr)(int, char*, Ureg*), Ureg *u, char *msg)
{
	Pcstack *p;

	if(nstack >= MAXSIGSTACK)
		_NOTED(1);	/* nesting too deep; just do system default */
	p = &pcstack[nstack];
	p->restorepc = u->pc;
	p->sig = sig;
	p->hdlr = hdlr;
	p->u = u;
	if(msg)
		strncpy(p->msg, msg, ERRMAX-1);
	else
		p->msg[0] = '\0';
	nstack++;
	u->pc = (unsigned long long) notecont;
	_NOTED(2);	/* NSAVE: clear note but hold state */
}

static void
notecont(void)
{
	Pcstack *p;
	void (*f)(int, char*, Ureg*);
	Ureg *u;

	p = &pcstack[nstack-1];
	f = p->hdlr;
	u = p->u;
	u->pc = p->restorepc;
	nstack--;
	(*f)(p->sig, p->msg, u);
	_NOTED(3);	/* NRSTR */
}

#define JMPBUFPC 1
#define JMPBUFSP 0

/*
 * sigjmp_buf layout — must match sigsetjmp in setjmp.s:
 *   [0]  set       — savemask flag (low 32 bits; upper 32 undefined)
 *   [8]  blocked   — _psigblocked VALUE (8 bytes)
 *  [16]  jmpbuf[0] = SP
 *  [24]  jmpbuf[1] = PC
 *  [32]  jmpbuf[2] = BP
 *  [40]  jmpbuf[3] = BX
 *  [48]  jmpbuf[4] = R12
 *  [56]  jmpbuf[5] = R13
 *  [64]  jmpbuf[6] = R14
 *  [72]  jmpbuf[7] = R15  (REGEXT global-register cache)
 */
typedef struct {
	unsigned long long	set;
	unsigned long long	blocked;
	unsigned long long	jmpbuf[8];
} sigjmp_buf_amd64;

void
siglongjmp(sigjmp_buf j, int ret)
{
	struct Ureg *u;
	sigjmp_buf_amd64 *jb;
	sigset_t m;

	jb = (sigjmp_buf_amd64*)j;

	if(jb->set & 0xFFFFFFFF)
	{
		m = jb->blocked;
		sigprocmask(SIG_SETMASK, &m, NULL);	/* and what it held back */
	}

	/*
	 * If we are jumping "out" of one or more signal handlers,
	 * we must pop the corresponding pcstack entries.
	 */
	while(nstack > 0 && pcstack[nstack-1].u->sp < jb->jmpbuf[JMPBUFSP])
		nstack--;

	if(nstack == 0 || pcstack[nstack-1].u->sp > jb->jmpbuf[JMPBUFSP])
		longjmp((void*)jb->jmpbuf, ret);

	u = pcstack[nstack-1].u;
	nstack--;
	/*
	 * Full register sync into Ureg before NRSTR.
	 * The kernel's noted(NRSTR) reloads ALL general-purpose registers
	 * from the Ureg.  We must restore every callee-saved register that
	 * sigsetjmp captured; otherwise the setjmp-site code sees stale
	 * values (especially R15=REGEXT) and faults immediately.
	 */
	u->ax  = (ret == 0) ? 1 : ret;
	u->pc  = jb->jmpbuf[JMPBUFPC];
	u->sp  = jb->jmpbuf[JMPBUFSP] + 8;
	u->bp  = jb->jmpbuf[2];
	u->bx  = jb->jmpbuf[3];
	u->r12 = jb->jmpbuf[4];
	u->r13 = jb->jmpbuf[5];
	u->r14 = jb->jmpbuf[6];
	u->r15 = jb->jmpbuf[7];
	_NOTED(3);	/* NRSTR */
}
