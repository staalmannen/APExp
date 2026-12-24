#include <lib9.h>

extern	int	_RFORK(int);

/*
 * The process for which _nkids (wait.c) is right, so that 0 there means no
 * children: set by wait4() when it has looked through /proc, and in the child
 * of a fork().  fork() counts; what forks without counting sets 0 here.
 * Here and not in wait.c, so that a program with its own wait() does not get
 * that object too.
 */
int	_nokids;

int
rfork(int flags)
{
	_nokids = 0;
	return _RFORK(flags);
}
