#include <pthread.h>
#include <stdlib.h>
#include "lib.h"

extern void	_EXITS(char *);

/* on the kernel's stack: ours can be somebody else's in a moment */
static void
finish(void *v)
{
	Thread *priv = v;
	int detached;

	free(priv->stk);
	priv->stk = NULL;
	lock(&priv->l);
	priv->exited = 1;
	detached = priv->detached;
	unlock(&priv->l);
	if(detached)
		_pthreadfree(priv);
	else
		_SEMRELEASE(&priv->done, 1);
	_EXITS(0);
}

void
pthread_exit(void *retval)
{
	Thread *priv;

	/* POSIX: thread-specific data destructors run when a thread
	   exits, before it is finished with. This is the only place a
	   thread ends -- pthread_create's wrapper calls pthread_exit
	   when the start routine returns. */
	_pthreadkeydtors();

	priv = _pthreadget(pthread_self());
	if(priv == NULL || !priv->created){
		/* the main thread: the process lasts as long as the others */
		while(_pthreadlive())
			_SLEEP(20);
		exit(0);
	}
	priv->ret = retval;
	_offstack(finish, priv);
}
