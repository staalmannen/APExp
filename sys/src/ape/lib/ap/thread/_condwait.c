#include <pthread.h>
#include <errno.h>
#include <time.h>
#include "lib.h"
#include "sys9.h"

/*
 * CONDITION VARIABLES, one queue of semaphores.
 *
 * They used to be Plan 9's Rendez, with three faults, all measured by
 * pthread-test and pthread-cond-test:
 *
 * 1. PTHREAD_COND_INITIALIZER IS { 0 }, AND NOTHING SET r.l BUT
 *    pthread_cond_init.  Every operation on a condition variable
 *    initialised the way most programs do it was qlock(NULL).
 *
 * 2. pthread_cond_timedwait NEVER ANSWERED ETIMEDOUT.  It started a
 *    thread that slept and then set `fired' in a struct on the
 *    WAITER'S STACK, and a stack is not shared (pthread-stack-test).
 *    The thread also outlived the wait, and signalled the condition
 *    variable later whether or not it still existed.
 *
 * 3. A WAKEUP COULD BE LOST.  pthread_cond_wait released the mutex
 *    before it was in the queue, so a signal sent between the two found
 *    nobody waiting.
 *
 * A waiter now queues a QLp from qlock.c's pool, which is in bss and so
 * is shared, and sleeps in semacquire on its `state'.  tsemacquire is
 * the same with a time limit, so a timed wait costs no process.
 *
 * l.locked is free, and holds the clock pthread_condattr_setclock() gave.
 *
 * The layout of pthread_cond_t is as it was: l.lock guards r.head and
 * r.tail, and all zeros is a valid, empty condition variable.  The
 * condition variable itself must be in shared memory: anywhere on amd64 and
 * 386 (_stack.c), and not in a local variable on the others.
 */
extern QLp	*_getqlp(void);

/* milliseconds until @t, rounded up; 0 when it has passed */
static long
msuntil(int clock, const struct timespec *t)
{
	struct timespec now;
	long long ns;

	clock_gettime(clock, &now);
	ns = ((long long)t->tv_sec - now.tv_sec) * 1000000000LL
		+ (t->tv_nsec - now.tv_nsec);
	if(ns <= 0)
		return 0;
	ns = (ns + 999999) / 1000000;
	/* a very long wait goes in pieces */
	return ns > 1000000 ? 1000000 : (long)ns;
}

/* take @me out of the queue; 0 if a signal has already done it */
static int
unqueue(pthread_cond_t *cond, QLp *me)
{
	QLp *p, *prev;

	lock(&cond->l.lock);
	prev = NULL;
	for(p = cond->r.head; p != NULL; prev = p, p = p->next)
		if(p == me){
			if(prev == NULL)
				cond->r.head = me->next;
			else
				prev->next = me->next;
			if(cond->r.tail == me)
				cond->r.tail = prev;
			unlock(&cond->l.lock);
			return 1;
		}
	unlock(&cond->l.lock);
	return 0;
}

int
_condwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const struct timespec *t)
{
	QLp *me;
	long ms;
	int r;

	me = _getqlp();
	me->state = 0;
	lock(&cond->l.lock);
	if(cond->r.head == NULL)
		cond->r.head = me;
	else
		cond->r.tail->next = me;
	cond->r.tail = me;
	unlock(&cond->l.lock);

	/* in the queue: from here on no signal can be missed */
	r = pthread_mutex_unlock(mutex);
	if(r != 0){
		if(!unqueue(cond, me))
			while(_SEMACQUIRE(&me->state, 1) < 0)
				;
		me->inuse = 0;
		return r;
	}

	/* -1 is a note, which is no reason to stop waiting */
	if(t == NULL)
		while(_SEMACQUIRE(&me->state, 1) < 0)
			;
	else
		for(;;){
			ms = msuntil(cond->l.locked, t);
			if(ms > 0 && _TSEMACQUIRE(&me->state, ms) == 1)
				break;
			if(msuntil(cond->l.locked, t) > 0)
				continue;
			if(unqueue(cond, me)){
				r = ETIMEDOUT;
				break;
			}
			/* signalled just now: that one is ours */
			while(_SEMACQUIRE(&me->state, 1) < 0)
				;
			break;
		}
	me->inuse = 0;
	pthread_mutex_lock(mutex);
	return r;
}

/* wake the first waiter, or all of them */
int
_condwake(pthread_cond_t *cond, int all)
{
	QLp *p, *next;

	lock(&cond->l.lock);
	p = cond->r.head;
	if(p == NULL){
		unlock(&cond->l.lock);
		return 0;
	}
	if(all){
		cond->r.head = NULL;
		cond->r.tail = NULL;
	}else{
		cond->r.head = p->next;
		if(cond->r.head == NULL)
			cond->r.tail = NULL;
		p->next = NULL;
	}
	unlock(&cond->l.lock);
	for(; p != NULL; p = next){
		next = p->next;		/* the waiter gives p back */
		_SEMRELEASE(&p->state, 1);
	}
	return 0;
}

/*
 * Version marker for pthread-cond-test.c, as _pthreadmark is for
 * pthread-test.c.
 */
int
_condmark(void)
{
	return 1;
}
