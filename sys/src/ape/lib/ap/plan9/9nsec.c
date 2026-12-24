#include "sys9.h"

/*
 * The time in nanoseconds, from the system call of that name.
 *
 * NOT FROM /dev/bintime, WHICH IS WHERE THIS CAME FROM BEFORE. That needs
 * a descriptor, kept open for the life of the process because every
 * gettimeofday() reads it, and there is no number for it that a program
 * does not regard as its own. bash was given 3:
 *
 *	exec 3<file; read -u 3 x
 *
 * dup2()ed the file onto 3, the next gettimeofday() read eight bytes from
 * `the clock', found the read short, closed 3 -- the user's file -- and
 * opened the clock there again. Hence `3: Bad file descriptor' for every
 * `3<<EOF' in bash's heredoc.tests.
 *
 * The kernel has the call "for binary compatibility" (9/port/sysproc.c).
 * It returns the time in a register where a register has 64 bits, and
 * stores it through its argument where it has not.
 */
extern long long _SYSNSEC(long long*);

long long
_NSEC(void)
{
	long long t;

	if(sizeof(char*) == sizeof(long long))
		return _SYSNSEC(&t);
	t = 0;
	_SYSNSEC(&t);
	return t;
}

int _nsecmark = 1;
