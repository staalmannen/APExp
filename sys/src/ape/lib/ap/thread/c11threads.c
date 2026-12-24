/* C11 threads (7.26), over the pthreads of this directory */
#include <threads.h>
#include <errno.h>
#include <sched.h>
#include <stdlib.h>
#include "lib.h"

typedef struct Start Start;
struct Start {
	thrd_start_t	func;
	void		*arg;
};

static int
result(int e)
{
	switch(e){
	case 0:
		return thrd_success;
	case EBUSY:
		return thrd_busy;
	case ENOMEM:
		return thrd_nomem;
	case ETIMEDOUT:
		return thrd_timedout;
	}
	return thrd_error;
}

/* func returns an int and pthread_create() wants a void* */
static void*
start(void *v)
{
	Start s;

	s = *(Start*)v;
	free(v);
	return (void*)(long long)s.func(s.arg);
}

int
thrd_create(thrd_t *t, thrd_start_t func, void *arg)
{
	Start *s;
	int e;

	s = malloc(sizeof *s);
	if(s == NULL)
		return thrd_nomem;
	s->func = func;
	s->arg = arg;
	e = pthread_create(t, NULL, start, s);
	if(e != 0)
		free(s);
	return result(e);
}

int
thrd_join(thrd_t t, int *res)
{
	void *v;
	int e;

	v = NULL;
	e = pthread_join(t, &v);
	if(e == 0 && res != NULL)
		*res = (int)(long long)v;
	return result(e);
}

int
thrd_detach(thrd_t t)
{
	return result(pthread_detach(t));
}

void
thrd_exit(int res)
{
	pthread_exit((void*)(long long)res);
}

thrd_t
thrd_current(void)
{
	return pthread_self();
}

int
thrd_equal(thrd_t a, thrd_t b)
{
	return pthread_equal(a, b);
}

/* 0, -1 for a signal, or less for anything else */
int
thrd_sleep(const struct timespec *t, struct timespec *left)
{
	if(nanosleep((struct timespec*)t, left) == 0)
		return 0;
	return errno == EINTR? -1: -2;
}

void
thrd_yield(void)
{
	sched_yield();
}

int
mtx_init(mtx_t *m, int type)
{
	pthread_mutexattr_t a;

	pthread_mutexattr_init(&a);
	pthread_mutexattr_settype(&a,
		type & mtx_recursive? PTHREAD_MUTEX_RECURSIVE: PTHREAD_MUTEX_NORMAL);
	return result(pthread_mutex_init(m, &a));
}

int
mtx_lock(mtx_t *m)
{
	return result(pthread_mutex_lock(m));
}

int
mtx_trylock(mtx_t *m)
{
	return result(pthread_mutex_trylock(m));
}

/* a QLock cannot be waited for with a limit, so this looks again and again */
int
mtx_timedlock(mtx_t *m, const struct timespec *until)
{
	struct timespec now, nap;
	int e;

	nap.tv_sec = 0;
	nap.tv_nsec = 1000000;
	while((e = pthread_mutex_trylock(m)) == EBUSY){
		timespec_get(&now, TIME_UTC);
		if(now.tv_sec > until->tv_sec ||
		   now.tv_sec == until->tv_sec && now.tv_nsec >= until->tv_nsec)
			return thrd_timedout;
		nanosleep(&nap, NULL);
		if(nap.tv_nsec < 20000000)
			nap.tv_nsec *= 2;
	}
	return result(e);
}

int
mtx_unlock(mtx_t *m)
{
	return result(pthread_mutex_unlock(m));
}

void
mtx_destroy(mtx_t *m)
{
	pthread_mutex_destroy(m);
}

int
cnd_init(cnd_t *c)
{
	return result(pthread_cond_init(c, NULL));
}

int
cnd_signal(cnd_t *c)
{
	return result(pthread_cond_signal(c));
}

int
cnd_broadcast(cnd_t *c)
{
	return result(pthread_cond_broadcast(c));
}

int
cnd_wait(cnd_t *c, mtx_t *m)
{
	return result(pthread_cond_wait(c, m));
}

int
cnd_timedwait(cnd_t *c, mtx_t *m, const struct timespec *until)
{
	return result(pthread_cond_timedwait(c, m, until));
}

void
cnd_destroy(cnd_t *c)
{
	pthread_cond_destroy(c);
}

int
tss_create(tss_t *k, tss_dtor_t f)
{
	return result(pthread_key_create(k, f));
}

void*
tss_get(tss_t k)
{
	return pthread_getspecific(k);
}

int
tss_set(tss_t k, void *v)
{
	return result(pthread_setspecific(k, v));
}

void
tss_delete(tss_t k)
{
	pthread_key_delete(k);
}

void
call_once(once_flag *f, void (*func)(void))
{
	pthread_once(f, func);
}
