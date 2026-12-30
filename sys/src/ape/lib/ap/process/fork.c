#include "lib.h"
#include <errno.h>
#include <unistd.h>
#include "sys9.h"
#include <pthread.h>

enum {
	NHANDLERS = 100
};

static void (*preparehdlr[NHANDLERS])(void);
static void (*parenthdlr[NHANDLERS])(void);
static void (*childhdlr[NHANDLERS])(void);
static int nprepare;
static int nparent;
static int nchild;
int _forked;			/* somebody else may have our files */
extern int _nkids;		/* wait.c */
extern ulong _waitseq;
extern void _waitforget(int, ulong);
extern void _kidadd(int);
extern int _nokids;		/* rfork.c */

int
pthread_atfork(void (*prepare)(void), void (*parent)(void), void
(*child)(void))
{
	if(prepare != NULL){
		if(nprepare >= NHANDLERS)
			return ENOMEM;
		preparehdlr[nprepare++] = prepare;
	}
	if(parent != NULL){
		if(nparent >= NHANDLERS)
			return ENOMEM;
		parenthdlr[nparent++] = parent;
	}
	if(child != NULL){
		if(nchild >= NHANDLERS)
			return ENOMEM;
		childhdlr[nchild++] = child;
	}
	return 0;
}


pid_t
fork(void)
{
	int n, i;
	ulong seq;
	sigset_t mask;

	sigprocmask(SIG_BLOCK, NULL, &mask);
	for(i = nprepare-1; i >= 0; i--)
		preparehdlr[i]();
	seq = _waitseq;
	n = _RFORK(RFENVG|RFFDG|RFPROC);
	if(n < 0)
		_syserrno();
	if(n == 0) {
		_detachbuf();
		if(_endthreads)
			(*_endthreads)(1);
		_sigforked(mask);
		_sessleader = 0;
		_nkids = 0;
		_nokids = getpid();
		_forked = 1;
		for(i = 0; i < nchild; i++)
			childhdlr[i]();
		return 0;
	}
	if(n > 0){
		_waitforget(n, seq);
		_kidadd(n);
		_nkids++;
		_forked = 1;
	}
	for(i = 0; i < nparent; i++)
		parenthdlr[i]();
	return n;
}
