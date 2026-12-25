#include <pthread.h>
#include <time.h>
#include <errno.h>

/* a condattr is the clock */
int
pthread_condattr_init(pthread_condattr_t *a)
{
	*a = CLOCK_REALTIME;
	return 0;
}

int
pthread_condattr_destroy(pthread_condattr_t *a)
{
	(void)a;
	return 0;
}

int
pthread_condattr_setclock(pthread_condattr_t *a, clockid_t clock)
{
	if(clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC)
		return EINVAL;
	*a = clock;
	return 0;
}

int
pthread_condattr_getclock(const pthread_condattr_t *a, clockid_t *clock)
{
	*clock = *a;
	return 0;
}
