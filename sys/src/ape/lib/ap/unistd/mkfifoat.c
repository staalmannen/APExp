#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>

/* as mkfifo(): there are none here */
int
mkfifoat(int fd, const char *path, mode_t mode)
{
	(void)fd; (void)path; (void)mode;
	errno = ENOSYS;
	return -1;
}
