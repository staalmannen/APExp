#include <pthread.h>
#include <string.h>

int
pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
	memset(cond, 0, sizeof(*cond));
	cond->r.l = &cond->l;
	if(attr)
		cond->l.locked = *attr;	/* the clock: see _condwait.c */
	return 0;
}
