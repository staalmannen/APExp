#include <pthread.h>
#include <errno.h>
#include "lib.h"

extern int	_condwait(pthread_cond_t*, pthread_mutex_t*, const struct timespec*);

/* the work, and what this used to do wrong, are in _condwait.c */
int
pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                       const struct timespec *abstime)
{
	if(abstime == NULL || abstime->tv_nsec < 0 ||
	   abstime->tv_nsec >= 1000000000L)
		return EINVAL;
	return _condwait(cond, mutex, abstime);
}
