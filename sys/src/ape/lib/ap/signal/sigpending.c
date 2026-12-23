#include "lib.h"
#include <signal.h>

int
sigpending(sigset_t *set)
{
	char *p;
	int s;

	_sigstate(&p);
	*set = 0;
	for(s = 1; s < NSIG; s++)
		if(p[s])
			*set |= BIT(s);
	return 0;
}
