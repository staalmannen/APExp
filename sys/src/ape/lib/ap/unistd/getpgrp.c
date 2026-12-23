#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include "sys9.h"
#include "lib.h"

pid_t
getpgrp(void)
{
	int n, f, pid;
	char pgrpbuf[15], fname[30];

	pid = getpid();
	sprintf(fname, "/proc/%d/noteid", pid);
	f = _OPEN(fname, 0);	/* raw: used from the note handler */
	n = _READ(f, pgrpbuf, sizeof pgrpbuf - 1);
	if(n < 0)
		_syserrno();
	else{
		pgrpbuf[n] = '\0';
		n = atoi(pgrpbuf);
	}
	_CLOSE(f);
	return n;
}
