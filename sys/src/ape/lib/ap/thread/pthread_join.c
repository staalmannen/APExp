#include <pthread.h>
#include <signal.h>
#include <errno.h>
#include <stdlib.h>
#include "lib.h"

int
pthread_join(pthread_t t, void **ret)
{
	Thread *priv;
	int r;

	if(t == pthread_self())
		return EDEADLK;
	priv = _pthreadget(t);
	if(priv == NULL)
		return ESRCH;
	if(priv->detached || !priv->created)
		return EINVAL;
	/*
	 * A thread that dies of a note does not get to pthread_exit, so
	 * look now and then whether it is still there.
	 */
	while((r = _TSEMACQUIRE(&priv->done, 1000)) != 1){
		pthread_testcancel();
		if(r == 0 && kill(t, 0) < 0 && _TSEMACQUIRE(&priv->done, 0) != 1){
			r = priv->cancelled ? 0 : ESRCH;
			if(ret != NULL)
				*ret = PTHREAD_CANCELED;
			free(priv->stk);
			_pthreadfree(priv);
			return r;
		}
	}
	if(ret != NULL)
		*ret = priv->ret;
	_pthreadfree(priv);
	return 0;
}
