#include <unistd.h>

pid_t
setpgrp(void)
{
	setpgid(0, getpid());
	return getpgrp();
}
