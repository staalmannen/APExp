#include <errno.h>
#include <inttypes.h>
#include <unistd.h>
#include "lib.h"
#include "sys9.h"

static int
isopen(int d)
{
	if(d<0 || d>=OPEN_MAX || !(_fdinfo[d].flags&FD_ISOPEN)){
		errno = EBADF;
		return 0;
	}
	return 1;
}

/*
 * O_APPEND says nothing here: POSIX wants it at the offset, and the
 * position of the descriptor stays what it was.
 */
ssize_t
pwrite(int d, const void *buf, size_t nbytes, off_t offset)
{
	int n;

	if(!isopen(d))
		return -1;
	if(offset < 0){
		errno = EINVAL;		/* to the kernel -1 is "where we are" */
		return -1;
	}
	n = _PWRITE(d, buf, nbytes, offset);
	if(n < 0)
		_syserrno();
	return n;
}

ssize_t
write(int d, const void *buf, size_t nbytes)
{
	int n;

	if(!isopen(d))
		return -1;
	if(_fdinfo[d].oflags&O_APPEND)
		return _append(d, buf, nbytes);
	n = _PWRITE(d, buf, nbytes, -1LL);
	if(n < 0)
		_syserrno();
	return n;
}
