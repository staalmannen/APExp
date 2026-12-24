#ifndef __THREADS_H
#define __THREADS_H
#pragma lib "/$M/lib/ape/libap.a"

/*
 * C11 threads (7.26) over <pthread.h>: thread/c11threads.c.
 *
 * As with pthreads here, a thread does not see the stack of the others:
 * give it the address of something static or from malloc().
 * There is no `thread_local': the compiler has no thread storage.
 */
#include <time.h>
#include <pthread.h>

typedef pthread_t	thrd_t;
typedef int		(*thrd_start_t)(void*);
typedef pthread_mutex_t	mtx_t;
typedef pthread_cond_t	cnd_t;
typedef pthread_key_t	tss_t;
typedef void		(*tss_dtor_t)(void*);
typedef pthread_once_t	once_flag;

enum {
	thrd_success	= 0,
	thrd_busy	= 1,
	thrd_error	= 2,
	thrd_nomem	= 3,
	thrd_timedout	= 4,

	mtx_plain	= 0,
	mtx_recursive	= 1,
	mtx_timed	= 2,
};

#define ONCE_FLAG_INIT		PTHREAD_ONCE_INIT
#define TSS_DTOR_ITERATIONS	PTHREAD_DESTRUCTOR_ITERATIONS

#ifdef __cplusplus
extern "C" {
#endif

extern int	thrd_create(thrd_t*, thrd_start_t, void*);
extern int	thrd_join(thrd_t, int*);
extern int	thrd_detach(thrd_t);
extern void	thrd_exit(int);
extern thrd_t	thrd_current(void);
extern int	thrd_equal(thrd_t, thrd_t);
extern int	thrd_sleep(const struct timespec*, struct timespec*);
extern void	thrd_yield(void);

extern int	mtx_init(mtx_t*, int);
extern int	mtx_lock(mtx_t*);
extern int	mtx_timedlock(mtx_t*, const struct timespec*);
extern int	mtx_trylock(mtx_t*);
extern int	mtx_unlock(mtx_t*);
extern void	mtx_destroy(mtx_t*);

extern int	cnd_init(cnd_t*);
extern int	cnd_signal(cnd_t*);
extern int	cnd_broadcast(cnd_t*);
extern int	cnd_wait(cnd_t*, mtx_t*);
extern int	cnd_timedwait(cnd_t*, mtx_t*, const struct timespec*);
extern void	cnd_destroy(cnd_t*);

extern int	tss_create(tss_t*, tss_dtor_t);
extern void	*tss_get(tss_t);
extern int	tss_set(tss_t, void*);
extern void	tss_delete(tss_t);

extern void	call_once(once_flag*, void (*)(void));

#ifdef __cplusplus
}
#endif

#endif
