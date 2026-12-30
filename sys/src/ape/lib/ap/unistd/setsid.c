#include "lib.h"
#include <unistd.h>
#include "sys9.h"

pid_t
setsid(void)
{
	if(_RFORK(RFNAMEG|RFNOTEG) < 0){
		_syserrno();
		return -1;
	}
	_sessleader = 1;
	/* 9front gives the new group our pid, Bell Labs' kernel a number */
	if(getpgrp() != getpid())
		setpgid(0, getpid());
	return getpgrp();
}
