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
	void(*f)(int, char*, Ureg*);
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

extern sigset_t	_psigblocked;

void
siglongjmp(sigjmp_buf j, int ret)
{
	struct Ureg *u;

	if(j[0])
		_psigblocked = j[1];
	if(nstack == 0 || pcstack[nstack-1].u->sp > j[2+JMPBUFSP])
		longjmp(j+2, ret);
	u = pcstack[nstack-1].u;
	nstack--;
	u->arg = ret;
	if(ret == 0)
		u->arg = 1;
	u->pc = j[2+JMPBUFPC];
	u->sp = j[2+JMPBUFSP];
	_NOTED(3);	/* NRSTR */
}
