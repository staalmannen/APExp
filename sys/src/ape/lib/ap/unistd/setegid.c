#include <sys/types.h>
#include <unistd.h>
#include <errno.h>

/*
 * Nobody can become somebody else this way on Plan 9, but to become who one
 * is must succeed: programs that drop their privileges give up otherwise.
 */
int
setegid(gid_t id)
{
	if(id == getgid())
		return 0;
	errno = EPERM;
	return -1;
}
