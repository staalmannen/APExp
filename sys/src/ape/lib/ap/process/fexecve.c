#include "lib.h"
#include <unistd.h>
#include <errno.h>
#include "sys9.h"

/* by the name the file was opened with, which is what the kernel knows */
int
fexecve(int fd, char *const argv[], char *const envp[])
{
	char buf[PATH_MAX];

	if(argv == NULL || envp == NULL){
		errno = EINVAL;
		return -1;
	}
	if(fd < 0 || fd >= OPEN_MAX || !(_fdinfo[fd].flags & FD_ISOPEN)){
		errno = EBADF;
		return -1;
	}
	if(_FD2PATH(fd, buf, sizeof buf) < 0){
		_syserrno();
		return -1;
	}
	return execve(buf, (const char**)argv, (const char**)envp);
}
