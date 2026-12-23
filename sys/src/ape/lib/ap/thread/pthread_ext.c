#include <pthread.h>
#include <errno.h>
#include <string.h>
#include <alltypes.h>
#include "lib.h"

/*
 * pthread_attr_* stubs for APExp
 *
 * The attr is always treated as default (detached=0, stacksize=default)
 * since we have no real thread scheduler.
 *
 * THIS COMMENT USED TO SAY "pthread_create() in APExp currently returns
 * EINVAL if attr != NULL.  These stubs allow code that initialises and
 * destroys attributes to compile and link."  It was accurate, and it
 * described a trap rather than a design: `thread/cond_timedwait.c' was
 * then written to USE one of these stubs, so **pthread_cond_timedwait
 * returned EAGAIN without ever waiting, on every call** -- and a caller
 * that loops on it, which is what xz's `wait_for_work' is, becomes a
 * busy-wait made of `clock_gettime' syscalls.  `pthread_create' accepts
 * the attr now and says at length why.
 *
 * *A stub that lets a program LINK is not a stub that lets it RUN*, and
 * the distance between those two was measured here in a pinned system
 * load.  **detachstate is still not honoured** -- it is a no-op, not a
 * feature -- and that is recorded in `docs/releases/0.6.md' rather than
 * left to be discovered the same way.
 */

int
pthread_attr_init(pthread_attr_t *attr)
{
	if(attr == NULL) return EINVAL;
	*attr = 0;
	return 0;
}

int
pthread_attr_destroy(pthread_attr_t *attr)
{
	if(attr == NULL) return EINVAL;
	*attr = 0;
	return 0;
}

int
pthread_attr_setdetachstate(pthread_attr_t *attr, int state)
{
	if(attr == NULL || state != PTHREAD_CREATE_JOINABLE && state != PTHREAD_CREATE_DETACHED)
		return EINVAL;
	*attr = state;
	return 0;
}

int
pthread_attr_getdetachstate(const pthread_attr_t *attr, int *state)
{
	if(attr == NULL || state == NULL)
		return EINVAL;
	*state = *attr;
	return 0;
}

int
pthread_attr_setstacksize(pthread_attr_t *attr, size_t stacksize)
{
	(void)attr; (void)stacksize;
	return 0;
}

int
pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *stacksize)
{
	(void)attr;
	if(stacksize) *stacksize = 65536; /* nominal default */
	return 0;
}

int
pthread_attr_setstackaddr(pthread_attr_t *attr, void *stackaddr)
{
	(void)attr; (void)stackaddr;
	return 0;
}

int
pthread_attr_setscope(pthread_attr_t *attr, int scope)
{
	(void)attr; (void)scope;
	return 0;
}

int
pthread_attr_setschedpolicy(pthread_attr_t *attr, int policy)
{
	(void)attr; (void)policy;
	return 0;
}

int
pthread_attr_setinheritsched(pthread_attr_t *attr, int inherit)
{
	(void)attr; (void)inherit;
	return 0;
}

/*
 * pthread_detach - mark thread as detached
 * APExp threads are always join-able; detach is a no-op.
 */
int
pthread_detach(pthread_t t)
{
	Thread *priv;
	int exited;

	priv = _pthreadget(t);
	if(priv == NULL)
		return ESRCH;
	lock(&priv->l);
	if(priv->detached){
		unlock(&priv->l);
		return EINVAL;
	}
	priv->detached = 1;
	exited = priv->exited;
	unlock(&priv->l);
	if(exited)
		_pthreadfree(priv);
	return 0;
}

/*
 * pthread_rwlock_* — backed by Plan9 native RWLock (qlock.h)
 *
 * Plan9's RWLock allows true concurrent readers and exclusive writers.
 * pthread_rwlock_t is a union big enough (int[14] = 56 bytes) to hold
 * RWLock (≤40 bytes) plus a one-int write-mode flag.
 *
 * pthread_rwlock_unlock needs to know whether to call runlock or wunlock.
 * We track this with 'write_locked' stored after the RWLock in the opaque
 * storage.  Readers set nothing; only the writer sets write_locked=1 after
 * acquiring, clears it before releasing — safe because writers are exclusive.
 */
#include <qlock.h>
#include <string.h>

typedef struct {
	RWLock rw;
	int    write_locked;
} _RWL;

int
pthread_rwlock_init(pthread_rwlock_t *rwl, const pthread_rwlockattr_t *attr)
{
	(void)attr;
	memset(rwl, 0, sizeof *rwl);
	return 0;
}

int
pthread_rwlock_destroy(pthread_rwlock_t *rwl)
{
	(void)rwl;
	return 0;
}

int
pthread_rwlock_rdlock(pthread_rwlock_t *rwl)
{
	rlock(&((_RWL*)rwl)->rw);
	return 0;
}

int
pthread_rwlock_wrlock(pthread_rwlock_t *rwl)
{
	_RWL *r = (_RWL*)rwl;
	wlock(&r->rw);
	r->write_locked = 1;
	return 0;
}

int
pthread_rwlock_tryrdlock(pthread_rwlock_t *rwl)
{
	return canrlock(&((_RWL*)rwl)->rw) ? 0 : EBUSY;
}

int
pthread_rwlock_trywrlock(pthread_rwlock_t *rwl)
{
	_RWL *r = (_RWL*)rwl;
	if(!canwlock(&r->rw))
		return EBUSY;
	r->write_locked = 1;
	return 0;
}

int
pthread_rwlock_unlock(pthread_rwlock_t *rwl)
{
	_RWL *r = (_RWL*)rwl;
	if(r->write_locked){
		r->write_locked = 0;
		wunlock(&r->rw);
	} else {
		runlock(&r->rw);
	}
	return 0;
}

int
pthread_rwlockattr_init(pthread_rwlockattr_t *attr)
{
	(void)attr; return 0;
}

int
pthread_rwlockattr_destroy(pthread_rwlockattr_t *attr)
{
	(void)attr; return 0;
}

/*
 * pthread_barrier_*
 *
 * These were stubs that returned at once, "with a single-threaded
 * runtime"; the runtime has had threads since pthread_create was
 * repaired, and a barrier that does not wait is a race.  The waiters
 * queue as those of a condition variable do (_condwait.c).
 */
#include "sys9.h"

extern QLp	*_getqlp(void);

typedef struct {
	Lock	l;
	int	count;		/* threads needed */
	int	n;		/* threads waiting */
	QLp	*head;
} _BAR;

int
pthread_barrier_init(pthread_barrier_t *b, const pthread_barrierattr_t *attr,
                     unsigned count)
{
	(void)attr;
	if(count == 0)
		return EINVAL;
	memset(b, 0, sizeof *b);
	((_BAR*)b)->count = count;
	return 0;
}

int
pthread_barrier_destroy(pthread_barrier_t *b)
{
	return ((_BAR*)b)->n > 0 ? EBUSY : 0;
}

int
pthread_barrier_wait(pthread_barrier_t *b)
{
	_BAR *r = (_BAR*)b;
	QLp *p, *next;

	lock(&r->l);
	if(++r->n < r->count){
		p = _getqlp();
		p->state = 0;
		p->next = r->head;
		r->head = p;
		unlock(&r->l);
		while(_SEMACQUIRE(&p->state, 1) < 0)
			;
		p->inuse = 0;
		return 0;
	}
	/* the last one: let the others go */
	p = r->head;
	r->head = NULL;
	r->n = 0;
	unlock(&r->l);
	for(; p != NULL; p = next){
		next = p->next;
		_SEMRELEASE(&p->state, 1);
	}
	return PTHREAD_BARRIER_SERIAL_THREAD;
}

int
pthread_barrierattr_init(pthread_barrierattr_t *attr)
{
	(void)attr; return 0;
}

int
pthread_barrierattr_destroy(pthread_barrierattr_t *attr)
{
	(void)attr; return 0;
}
