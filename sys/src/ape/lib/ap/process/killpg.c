#include <sys/types.h>
#include <signal.h>
#include <errno.h>

/* it was a stub that answered ESRCH, and kill() has always done this */
int
killpg(pid_t pgrp, int sig)
{
	if(pgrp < 0 || pgrp == 1){	/* kill(-1) is another thing */
		errno = EINVAL;
		return -1;
	}
	return kill(-pgrp, sig);
}
