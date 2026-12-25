#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>

/*
 * The blocks inside the file are there, or nobody can say which are not;
 * those beyond its end are written.  It returns the error, not -1.
 */
int
posix_fallocate(int fd, off_t off, off_t len)
{
	char buf[8192];
	struct stat st;
	off_t end, pos;
	ssize_t n;
	int fl;

	if(off < 0 || len <= 0)
		return EINVAL;
	if((fl = fcntl(fd, F_GETFL)) < 0)
		return EBADF;
	if((fl & O_ACCMODE) == O_RDONLY)
		return EBADF;
	if(off > 0x7fffffffffffffffLL - len)
		return EFBIG;
	if(fstat(fd, &st) < 0)
		return errno;
	if(S_ISFIFO(st.st_mode))
		return ESPIPE;
	if(!S_ISREG(st.st_mode))
		return ENODEV;
	end = off + len;
	memset(buf, 0, sizeof buf);
	for(pos = st.st_size; pos < end; pos += n){
		n = end-pos < sizeof buf? end-pos: sizeof buf;
		n = pwrite(fd, buf, n, pos);
		if(n <= 0)
			return n < 0? errno: ENOSPC;
	}
	return 0;
}
