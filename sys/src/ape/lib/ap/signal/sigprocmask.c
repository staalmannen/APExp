#include "lib.h"
#include "sys9.h"
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

/*
 * The signal mask.  Plan 9 cannot hold a note back: it comes, and
 * _notehandler() puts it aside in `pending' if its signal is blocked.  So a
 * system call is still interrupted by one.
 *
 * A thread has a mask of its own; everybody else's is _psigblocked, which
 * the sigsetjmp.s of each architecture reads.
 */
sigset_t _psigblocked;
static char pending[NSIG];		/* bytes: a note can come in between */
struct Thread *(*_threadself)(void);	/* nil unless in a pthread_create()d one */

struct _sigact _sigact[NSIG];		/* what sigaction() adds to _sighdlr */
extern void (*_sighdlr[])(int);
volatile int _sigcaught;		/* handlers run */


sigset_t *
_sigstate(char **p)
{
	Thread *t;

	if(_threadself && (t = (*_threadself)()) != 0){
		*p = t->sigpend;
		return &t->sigset;
	}
	*p = pending;
	return &_psigblocked;
}

/* for _notehandler(): is it blocked?  then we keep it */
int
_sighold(int sig, int keep)
{
	char *p;

	if(sig == SIGKILL || sig == SIGSTOP || !(*_sigstate(&p) & BIT(sig)))
		return 0;
	if(keep)
		p[sig] = 1;
	return 1;
}

/* call the handler of sig, with the mask it is to have */
void
_sigcall(int sig, char *msg, Ureg *u)
{
	struct _sigact *a;
	void (*f)(int);
	sigset_t *m, old;
	siginfo_t si;
	char *p;
	int e;

	f = _sighdlr[sig];
	if(f == SIG_DFL || f == SIG_ERR || f == SIG_IGN)
		return;			/* it changed in the meantime */
	a = &_sigact[sig];
	m = _sigstate(&p);
	old = *m;
	*m |= a->mask;
	if(a->set && !(a->flags & SA_NODEFER))
		*m |= BIT(sig);
	_sigcaught++;
	e = errno;
	if(a->flags & SA_SIGINFO){
		memset(&si, 0, sizeof si);
		si.si_signo = sig;
		si.si_code = SI_USER;
		if(msg && (p = strstr(msg, "addr=")) != 0){
			si.si_code = 1;
			si.si_addr = (void*)(uintptr_t)strtoull(p+5, 0, 0);
		}
		if(a->flags & SA_RESETHAND)
			signal(sig, SIG_DFL);
		((void(*)(int, siginfo_t*, void*))f)(sig, &si, 0);
	}else{
		if(a->flags & SA_RESETHAND)
			signal(sig, SIG_DFL);
		((void(*)(int, char*, Ureg*))f)(sig, msg, u);
	}
	errno = e;
	*_sigstate(&p) = old;
}

/* those that are pending and not blocked any more */
void
_sigdeliver(void)
{
	void (*f)(int);
	sigset_t *m;
	char *p;
	int s;

	m = _sigstate(&p);
	for(s = 1; s < NSIG; s++){
		if(!p[s] || (*m & BIT(s)))
			continue;
		p[s] = 0;
		f = _sighdlr[s];
		if(f == SIG_DFL || f == SIG_ERR){
			if(s != SIGCHLD && s != SIGCONT && s != SIGWINCH && s != SIGURG)
				kill(getpid(), s);
		}else if(f != SIG_IGN){
			_sigcall(s, "", 0);
			s = 0;		/* again: from the start */
		}
	}
}

/* what _notetramp() calls */
void
_sigrun(int sig, char *msg, Ureg *u)
{
	_sigcall(sig, msg, u);
	_sigdeliver();
}

/* the only one now: the child of a fork(), or a helper */
void
_sigforked(sigset_t m)
{
	_threadself = 0;
	_psigblocked = m;
	memset(pending, 0, sizeof pending);
}

int
sigprocmask(int how, const sigset_t *set, sigset_t *oset)
{
	sigset_t *m, s;
	char *p;

	m = _sigstate(&p);
	s = set? *set: 0;		/* they can be the same */
	if(oset)
		*oset = *m;
	if(set == 0)
		return 0;
	switch(how){
	case SIG_BLOCK:
		*m |= s;
		break;
	case SIG_UNBLOCK:
		*m &= ~s;
		break;
	case SIG_SETMASK:
		*m = s;
		break;
	default:
		errno = EINVAL;
		return -1;
	}
	_sigdeliver();
	return 0;
}
