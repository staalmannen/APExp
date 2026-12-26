#include <pthread.h>
#include <errno.h>
#include <string.h>
#include <sched.h>
#include <limits.h>
#include "lib.h"

/*
 * Of all these pthread_create() only looks at the detach state and the
 * stack (_stack.c).  There is one kind of scheduling and no guard page, so
 * the others are kept, and read back as they were set.
 */
int
pthread_attr_init(pthread_attr_t *a)
{
	if(a == NULL)
		return EINVAL;
	memset(a, 0, sizeof *a);
	a->detach = PTHREAD_CREATE_JOINABLE;
	a->inherit = PTHREAD_INHERIT_SCHED;
	a->scope = PTHREAD_SCOPE_SYSTEM;
	a->policy = SCHED_OTHER;
	a->stacksize = _THREADSTK;
	return 0;
}

int
pthread_attr_destroy(pthread_attr_t *a)
{
	return a == NULL? EINVAL: 0;
}

int
pthread_attr_setdetachstate(pthread_attr_t *a, int state)
{
	if(state != PTHREAD_CREATE_JOINABLE && state != PTHREAD_CREATE_DETACHED)
		return EINVAL;
	a->detach = state;
	return 0;
}

int
pthread_attr_getdetachstate(const pthread_attr_t *a, int *state)
{
	*state = a->detach;
	return 0;
}

int
pthread_attr_setstacksize(pthread_attr_t *a, size_t n)
{
	if(n < PTHREAD_STACK_MIN)
		return EINVAL;
	a->stacksize = n;
	return 0;
}

int
pthread_attr_getstacksize(const pthread_attr_t *a, size_t *n)
{
	*n = a->stacksize;
	return 0;
}

/* obsolete: nobody agreed which end it was, so it is only kept */
int
pthread_attr_setstackaddr(pthread_attr_t *a, void *addr)
{
	a->stackaddr = addr;
	return 0;
}

int
pthread_attr_getstackaddr(const pthread_attr_t *a, void **addr)
{
	*addr = a->stackaddr;
	return 0;
}

int
pthread_attr_setstack(pthread_attr_t *a, void *addr, size_t n)
{
	if(n < PTHREAD_STACK_MIN)
		return EINVAL;
	a->stackaddr = addr;
	a->stacksize = n;
	a->ownstack = 1;
	return 0;
}

int
pthread_attr_getstack(const pthread_attr_t *a, void **addr, size_t *n)
{
	*addr = a->stackaddr;
	*n = a->stacksize;
	return 0;
}

int
pthread_attr_setguardsize(pthread_attr_t *a, size_t n)
{
	a->guardsize = n;
	return 0;
}

int
pthread_attr_getguardsize(const pthread_attr_t *a, size_t *n)
{
	*n = a->guardsize;
	return 0;
}

int
pthread_attr_setscope(pthread_attr_t *a, int scope)
{
	if(scope == PTHREAD_SCOPE_PROCESS)
		return ENOTSUP;
	if(scope != PTHREAD_SCOPE_SYSTEM)
		return EINVAL;
	a->scope = scope;
	return 0;
}

int
pthread_attr_getscope(const pthread_attr_t *a, int *scope)
{
	*scope = a->scope;
	return 0;
}

int
pthread_attr_setinheritsched(pthread_attr_t *a, int inherit)
{
	if(inherit != PTHREAD_INHERIT_SCHED && inherit != PTHREAD_EXPLICIT_SCHED)
		return EINVAL;
	a->inherit = inherit;
	return 0;
}

int
pthread_attr_getinheritsched(const pthread_attr_t *a, int *inherit)
{
	*inherit = a->inherit;
	return 0;
}

int
pthread_attr_setschedpolicy(pthread_attr_t *a, int policy)
{
	if(policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR)
		return EINVAL;
	a->policy = policy;
	return 0;
}

int
pthread_attr_getschedpolicy(const pthread_attr_t *a, int *policy)
{
	*policy = a->policy;
	return 0;
}

int
pthread_attr_setschedparam(pthread_attr_t *a, const struct sched_param *p)
{
	a->priority = p->sched_priority;
	return 0;
}

int
pthread_attr_getschedparam(const pthread_attr_t *a, struct sched_param *p)
{
	p->sched_priority = a->priority;
	return 0;
}
