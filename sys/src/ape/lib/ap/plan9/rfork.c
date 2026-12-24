#include <lib9.h>

extern	int	_RFORK(int);

/*
 * The process that is known to have no children: set by wait4() when it has
 * looked through /proc, 0 after every fork.  Here and not in wait.c, so that
 * a program with its own wait() does not get that object too.
 */
int	_nokids;

int
rfork(int flags)
{
	_nokids = 0;
	return _RFORK(flags);
}
