#include <unistd.h>

/*
 * There are no sessions, only note groups.  setsid() makes a new one, so
 * the group is right for as long as nobody calls setpgid() after it.
 */
pid_t
getsid(pid_t pid)
{
	return getpgid(pid);
}
