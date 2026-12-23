#include "lib.h"
#include "sys9.h"
#include <signal.h>
#include <errno.h>

extern volatile int _sigcaught;

/*
 * A signal can come between the test and _SLEEP(), so this is a loop of
 * short ones; usually it interrupts the sleep.
 *
 * Nobody sends SIGCHLD here.  Who waits for it with children about gets it
 * now and then, and finds out with waitpid() whether there was reason to.
 */
int
sigsuspend(const sigset_t *set)
{
	extern int _nkids;
	sigset_t *m, old;
	char *p;
	int n, i;

	m = _sigstate(&p);
	old = *m;
	n = _sigcaught;
	*m = *set & ~(BIT(SIGKILL)|BIT(SIGSTOP));
	_sigdeliver();
	for(i = 1; n == _sigcaught; i++){
		_SLEEP(20);
		if(i%5 == 0 && _nkids > 0 && !(*m & BIT(SIGCHLD)))
			_sigcall(SIGCHLD, "", 0);
	}
	*m = old;
	_sigdeliver();
	errno = EINTR;
	return -1;
}

/* the first of set that is pending; ms < 0 waits for ever */
int
_sigtake(const sigset_t *set, long long ms)
{
	sigset_t *m, old;
	char *p;
	int s, d;

	m = _sigstate(&p);
	old = *m;
	*m |= *set;
	for(;;){
		for(s = 1; s < NSIG; s++)
			if(p[s] && (*set & BIT(s))){
				p[s] = 0;
				goto Out;
			}
		if(ms == 0)
			break;
		d = ms > 0 && ms < 20? (int)ms: 20;
		_SLEEP(d);
		if(ms > 0)
			ms -= d;
	}
	s = 0;
Out:
	*m = old;
	_sigdeliver();
	return s;
}
