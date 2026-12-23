#include <pthread.h>
#include "lib.h"

extern int	_condwait(pthread_cond_t*, pthread_mutex_t*, const struct timespec*);

int
pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
	return _condwait(cond, mutex, NULL);
}
