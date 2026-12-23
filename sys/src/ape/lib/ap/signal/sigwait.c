#include "lib.h"
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <time.h>

extern int _sigtake(const sigset_t*, long long);

int
sigtimedwait(const sigset_t *restrict set, siginfo_t *restrict info,
	const struct timespec *restrict t)
{
	long long ms;
	int sig;

	ms = -1;
	if(t != NULL){
		if(t->tv_sec < 0 || t->tv_nsec < 0 || t->tv_nsec >= 1000000000){
			errno = EINVAL;
			return -1;
		}
		ms = (long long)t->tv_sec*1000 + (t->tv_nsec+999999)/1000000;
	}
	sig = _sigtake(set, ms);
	if(sig == 0){
		errno = EAGAIN;
		return -1;
	}
	if(info != NULL){
		memset(info, 0, sizeof *info);
		info->si_signo = sig;
		info->si_code = SI_USER;
	}
	return sig;
}

int
sigwaitinfo(const sigset_t *restrict set, siginfo_t *restrict info)
{
	return sigtimedwait(set, info, NULL);
}

int
sigwait(const sigset_t *restrict set, int *restrict sig)
{
	*sig = _sigtake(set, -1);
	return 0;
}

int
sigqueue(pid_t pid, int signo, const union sigval value)
{
	(void)value;
	return kill(pid, signo);
}
