#include <pthread.h>
#include <stdlib.h>
#include <errno.h>
#include "lib.h"

extern int	_RFORK(int);

/*
 * pthread_create -- AND THE THREE BUGS IT CARRIED, all of which `xz'
 * found at once and none of which anything else in the tree had ever
 * reached.  The evidence is two acid stacks, not an argument:
 *
 *	79207  Rendez  0:00 0:00
 *	    _RENDEZVOUS  <- pthread_create+0x63
 *	                 <- mythread_create <- initialize_new_thread
 *	                 <- get_thread <- stream_encode_in <- main
 *
 *	79206  Ready   0:18 0:34        <- note the SYSTEM figure
 *	    _PREAD <- _NSEC <- nsec <- clock_gettime
 *	           <- pthread_cond_timedwait+0x40
 *	           <- mythread_cond_timedwait <- wait_for_work <- main
 *
 * 1. **THE CHILD'S RENDEZVOUS HAD NO PARTNER.**  The child called
 *    `_RENDEZVOUS(tag, 0)' and the parent fell straight through to
 *    `return 0'.  A grep for `_RENDEZVOUS' across the whole thread
 *    directory finds that ONE call, so nothing could ever answer it:
 *    **every thread this function created blocked for ever before
 *    reaching `f', and the creator was told it had succeeded.**  That
 *    is process 79207 above -- xz's first worker, parked in the
 *    handshake, 0:00 of CPU, while xz waited for work nobody was going
 *    to do.
 *
 *    *The handshake is not decoration.*  `pthread_exit' does
 *    `_pthreadget(pthread_self())' and ASSERTS the result is not null,
 *    and `pthread_join' looks the thread up the same way -- so the
 *    parent has to register the child's pid before the child runs any
 *    of its own code.  The rendezvous is exactly that barrier, and the
 *    half that does the registering was missing.
 *
 * 2. **`*t' WAS NEVER WRITTEN.**  The out parameter was simply unused,
 *    so every caller got whatever was on its stack and handed that to
 *    `pthread_join'.  `_pthreadsetpid' already existed for this and
 *    had no callers at all.
 *
 * 3. **`attr != NULL' RETURNED EINVAL, AND libap ITSELF ALWAYS PASSES
 *    ONE.**  `thread/cond_timedwait.c:107' does `pthread_attr_init',
 *    `pthread_attr_setdetachstate(PTHREAD_CREATE_DETACHED)' and then
 *    `pthread_create(&tid, &attr, ...)' -- which this function rejected
 *    out of hand, so `pthread_cond_timedwait' returned EAGAIN
 *    **without ever waiting**, on every call, for its whole existence.
 *    That is process 79206: `wait_for_work' is a loop, an instant
 *    return makes it a busy one, and each turn costs a `clock_gettime'
 *    -- which on Plan 9 is a `_PREAD'.  **A spin made of syscalls,
 *    which is why the `s' figure was pinned and the `l' figure was
 *    not.**
 *
 *    `pthread_ext.c' said so in a comment -- "pthread_create() in
 *    APExp currently returns EINVAL if attr != NULL. These stubs allow
 *    code that ... compile and link" -- and then a second libap file
 *    was written against the stubs.  *A capability declared and not
 *    present, which is this tree's commonest bug wearing its other
 *    face.*
 *
 * detachstate and the stack are honoured; the other attributes are not.
 *
 * RFNOWAIT: a thread is no child process, and wait() must not report it.
 * pthread_join waits on a semaphore instead, so any thread can join any
 * other, where only its creator could.
 */
static void
start(void *v)
{
	Thread *priv = v;

	pthread_exit((*priv->f)(priv->arg));
	abort(); /* can't reach here */
}

/*
 * On the kernel's stack (see _stack.c), of which the child has its own copy.
 * So nothing here is disturbed when the parent returns.
 */
static void
mkthread(void *v)
{
	Thread *priv = v;
	int pid;

	/*
	 * No RFFDG: descriptors belong to the process. With a copy a file
	 * opened after the thread began was not open in it, though _fdinfo,
	 * which is shared, said so: zstd's readers got "Read error".
	 */
	pid = _RFORK(RFPROC|RFMEM|RFNOWAIT);
	if(pid != 0){
		if(pid < 0)
			_syserrno();
		priv->forkret = pid;
		return;
	}
	/*
	 * Wait for the parent to put our pid in the Thread record.
	 * Until it has, pthread_self() names a thread _pthreadget()
	 * cannot find, and pthread_exit's assert would fire on the
	 * way out of f().
	 */
	priv->pid = getpid();	/* for _endthreads() */
	*(int*)_notestk = 0;	/* a handler that our creator is in is not ours */
	_RENDEZVOUS(priv, (void *)0);
#ifdef _SHAREDSTACKS
	if(priv->stktop != NULL)
		_onstack(priv->stktop, start, priv);
#endif
	start(priv);
}

int
pthread_create(pthread_t *t, const pthread_attr_t *attr, void *(*f)(void*), void *arg)
{
	int e;
	Thread *priv;

	priv = _pthreadalloc();
	if(priv == NULL)
		return EAGAIN;
	priv->created = 1;
	priv->f = f;
	priv->arg = arg;
	_threadsinit();
	sigprocmask(SIG_BLOCK, NULL, &priv->sigset);
	priv->detached = attr != NULL && attr->detach == PTHREAD_CREATE_DETACHED;
	e = _threadstack(priv, attr);
	if(e != 0){
		_pthreadfree(priv);
		return e;
	}
	_offstack(mkthread, priv);
	if(priv->forkret < 0){
		e = errno;
		free(priv->stk);
		_pthreadfree(priv);
		return e;
	}
	_pthreadsetpid(priv, priv->forkret);
	if(t != NULL)
		*t = priv->forkret;
	_RENDEZVOUS(priv, (void *)0);
	return 0;
}

/*
 * Version marker for `pthread-test.c'.  `pcc -o x x.c' relinks against
 * the INSTALLED libap, so a test built from a fresh pull can run
 * days-old library code and report on it.  A test that calls this will
 * not LINK against a libap predating the three fixes above.  Tenth use
 * of the idiom, after _sock_listenmark, _execmark, _ttymark,
 * _getcwdmark, _printfmark, _dupmark, _dotdirmark, _tempmark,
 * _fdinfomark, _umaskmark, _bufmark, _rdevmark and _selregmark.
 * 2: detached threads, and pthread_join from any thread.
 * 4: descriptors are shared.
 * 5: so are stacks, on amd64 and 386, and each has its own signals.
 */
int
_pthreadmark(void)
{
	return 5;
}
