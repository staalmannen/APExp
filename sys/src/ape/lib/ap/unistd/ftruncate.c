#include "lib.h"
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include "dir.h"

int
ftruncate(int fd, off_t length)
{
	Dir d;

	if(length < 0){
		errno = EINVAL;
		return -1;
	}
	/* a wstat asks about the file, not about how it was opened */
	if(fd >= 0 && fd < OPEN_MAX && (_fdinfo[fd].flags&FD_ISOPEN)
	&& (_fdinfo[fd].oflags&O_ACCMODE) == O_RDONLY){
		errno = EINVAL;
		return -1;
	}
	_nulldir(&d);
	d.length = length;
	if(_dirfwstat(fd, &d) < 0){
		_syserrno();
		return -1;
	}
	return 0;
}
