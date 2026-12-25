#include "../include/lib.h"
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

/*
 * _sighdlr has the handler, _sigact what else there is; signal() clears the
 * latter.  SA_RESTART does nothing: a note interrupts a system call.
 */
int
sigaction(int sig, const struct sigaction *act, struct sigaction *old)
{
	extern void (*_sighdlr[])(int);
	struct sigaction o;

	if(sig <= 0 || sig >= NSIG ||
	   act != NULL && (sig == SIGKILL || sig == SIGSTOP)){
		errno = EINVAL;
		return -1;
	}
	memset(&o, 0, sizeof o);
	o.sa_handler = _sighdlr[sig];
	o.sa_flags = _sigact[sig].flags;
	o.sa_mask = _sigact[sig].mask;
	if(act != NULL){
		signal(sig, act->sa_handler);	/* or sa_sigaction: a union */
		_sigact[sig].flags = act->sa_flags;
		_sigact[sig].mask = act->sa_mask;
		_sigact[sig].set = 1;
	}
	if(old != NULL)
		*old = o;
	return 0;
}

/*
 * psignal - print signal description to stderr
 */
void
psignal(int signum, const char *s)
{
	const char *desc = strsignal(signum);
	if(s != NULL && *s != '\0')
		fprintf(stderr, "%s: %s\n", s, desc);
	else
		fprintf(stderr, "%s\n", desc);
}

void
psiginfo(const siginfo_t *si, const char *s)
{
	psignal(si->si_signo, s);
}
