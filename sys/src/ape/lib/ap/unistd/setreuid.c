#include <sys/types.h>
#include <unistd.h>
#include <errno.h>

/*
 * Nobody can become somebody else this way on Plan 9, but to become who one
 * is must succeed: programs that drop their privileges give up otherwise.
 */
int
setreuid(uid_t r, uid_t e)
{
	uid_t id;

	/* -1 leaves it as it is */
	id = getuid();
	if((r == (uid_t)-1 || r == id) && (e == (uid_t)-1 || e == id))
		return 0;
	errno = EPERM;
	return -1;
}
