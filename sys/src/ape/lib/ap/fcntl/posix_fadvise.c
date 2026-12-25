#include <fcntl.h>
#include <errno.h>

/* advice, and there is nobody here to take it; returns the error, not -1 */
int
posix_fadvise(int fd, off_t off, off_t len, int advice)
{
	(void)off;
	if(fcntl(fd, F_GETFL) < 0)
		return EBADF;
	if(len < 0 || advice < POSIX_FADV_NORMAL || advice > POSIX_FADV_NOREUSE)
		return EINVAL;
	return 0;
}
