#include <pthread.h>
#include <stdlib.h>
#include "lib.h"

extern void	_EXITS(char *);

void
pthread_exit(void *retval)
{
	Thread *priv;
	int detached;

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
	lock(&priv->l);
	priv->exited = 1;
	priv->ret = retval;
	detached = priv->detached;
	unlock(&priv->l);
	if(detached)
		_pthreadfree(priv);
	else
		_SEMRELEASE(&priv->done, 1);
	_EXITS(0);
}
