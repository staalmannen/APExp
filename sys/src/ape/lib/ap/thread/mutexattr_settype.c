#include <pthread.h>
#include <errno.h>

/* a mutexattr is the type */
int
pthread_mutexattr_settype(pthread_mutexattr_t *attr, int kind)
{
	if(kind < PTHREAD_MUTEX_DEFAULT || kind > PTHREAD_MUTEX_ERRORCHECK)
		return EINVAL;
	*attr = kind;
	return 0;
}

int
pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *kind)
{
	*kind = *attr;
	return 0;
}

/* no mutex here is robust, or raises the priority of who has it */
int
pthread_mutexattr_setrobust(pthread_mutexattr_t *attr, int robust)
{
	(void)attr;
	if(robust == PTHREAD_MUTEX_ROBUST)
		return ENOTSUP;
	return robust == PTHREAD_MUTEX_STALLED? 0: EINVAL;
}

int
pthread_mutexattr_getrobust(const pthread_mutexattr_t *attr, int *robust)
{
	(void)attr;
	*robust = PTHREAD_MUTEX_STALLED;
	return 0;
}

int
pthread_mutex_consistent(pthread_mutex_t *mutex)
{
	(void)mutex;
	return EINVAL;		/* so none is in need of it */
}

int
pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol)
{
	(void)attr;
	if(protocol == PTHREAD_PRIO_INHERIT || protocol == PTHREAD_PRIO_PROTECT)
		return ENOTSUP;
	return protocol == PTHREAD_PRIO_NONE? 0: EINVAL;
}

int
pthread_mutexattr_getprotocol(const pthread_mutexattr_t *attr, int *protocol)
{
	(void)attr;
	*protocol = PTHREAD_PRIO_NONE;
	return 0;
}
