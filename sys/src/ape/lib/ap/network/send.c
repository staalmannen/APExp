/* posix */
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

/* bsd extensions */
#include <sys/uio.h>
#include <sys/socket.h>

#include "priv.h"

extern int	_peekbuf(int, void*, int, int);

int
send(int fd, char *a, int n, int flags)
{
	if(flags & MSG_OOB){
		errno = EOPNOTSUPP;
		return -1;
	}
	return write(fd, a, n);
}

int
recv(int fd, char *a, int n, int flags)
{
	if(flags & MSG_OOB){
		errno = EOPNOTSUPP;
		return -1;
	}
	/*
	 * This flag used to be ignored, and the data a caller only wanted to
	 * look at was gone.
	 */
	if(flags & MSG_PEEK){
		int fl;

		if((fl = fcntl(fd, F_GETFL)) < 0)
			return -1;
		if(n <= 0)
			return 0;
		return _peekbuf(fd, a, n, fl & O_NONBLOCK);
	}
	return read(fd, a, n);
}

/* version marker for sockmsg-test.c */
int
_sockmsgmark(void)
{
	return 1;
}
