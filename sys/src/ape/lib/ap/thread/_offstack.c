#include <pthread.h>
#include "lib.h"

/* free room on the kernel's stack; set by _stack.c, if that is linked */
char	*_privsp;

/* f(priv), off the shared stacks */
void
_offstack(void (*f)(void*), Thread *priv)
{
#ifdef _SHAREDSTACKS
	if(_privsp != NULL){
		_onstack(_privsp, f, priv);
		return;
	}
#endif
	(*f)(priv);
}
