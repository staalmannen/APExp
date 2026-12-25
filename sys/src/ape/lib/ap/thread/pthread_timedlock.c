#include <pthread.h>
#include <time.h>
#include <errno.h>
#include "lib.h"
#include "sys9.h"

/*
 * Who waits in qlock.c cannot be taken out of the queue again, so these
 * try, and sleep in between for up to 10 ms: late by that at most, and
 * others can get the lock first.
 */
static int
timed(int (*try)(void*), void *l, const struct timespec *t)
{
	struct timespec now;
	long long ms;
	int r, d;

	for(d = 1; (r = (*try)(l)) == EBUSY; d = d < 10? d+1: 10){
		if(t->tv_nsec < 0 || t->tv_nsec >= 1000000000L)
			return EINVAL;
		clock_gettime(CLOCK_REALTIME, &now);
		ms = ((long long)t->tv_sec - now.tv_sec)*1000
			+ (t->tv_nsec - now.tv_nsec + 999999)/1000000;
		if(ms <= 0)
			return ETIMEDOUT;
		_SLEEP(ms < d? (int)ms: d);
	}
	return r;
}

int
pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *t)
{
	if(m->attr == PTHREAD_MUTEX_ERRORCHECK && m->pid == pthread_self())
		return EDEADLK;
	return timed((int(*)(void*))pthread_mutex_trylock, m, t);
}

int
pthread_rwlock_timedrdlock(pthread_rwlock_t *l, const struct timespec *t)
{
	return timed((int(*)(void*))pthread_rwlock_tryrdlock, l, t);
}

int
pthread_rwlock_timedwrlock(pthread_rwlock_t *l, const struct timespec *t)
{
	return timed((int(*)(void*))pthread_rwlock_trywrlock, l, t);
}
