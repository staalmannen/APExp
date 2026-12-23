#include <pthread.h>
#include "lib.h"

extern int	_condwake(pthread_cond_t*, int);

int
pthread_cond_broadcast(pthread_cond_t *cond)
{
	return _condwake(cond, 1);
}
