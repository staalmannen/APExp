#include <pthread.h>
#include <errno.h>

/*
 * A lock in memory shared by two processes does not work: who waits is in
 * a queue in bss (qlock.c), and that is shared by threads only.
 */
static int
set(int shared)
{
	if(shared == PTHREAD_PROCESS_SHARED)
		return ENOTSUP;
	return shared == PTHREAD_PROCESS_PRIVATE? 0: EINVAL;
}

static int
get(int *shared)
{
	*shared = PTHREAD_PROCESS_PRIVATE;
	return 0;
}

#define PAIR(kind) \
int \
pthread_##kind##_setpshared(pthread_##kind##_t *a, int shared) \
{ \
	(void)a; \
	return set(shared); \
} \
int \
pthread_##kind##_getpshared(const pthread_##kind##_t *a, int *shared) \
{ \
	(void)a; \
	return get(shared); \
}

PAIR(mutexattr)
PAIR(condattr)
PAIR(rwlockattr)
PAIR(barrierattr)
