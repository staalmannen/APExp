#include <sys/types.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <errno.h>
#include "priv.h"

/* Plan 9 has no urgent data, so never at the mark */
int
sockatmark(int fd)
{
	if(fcntl(fd, F_GETFD) < 0)
		return -1;
	if(_sock_findrock(fd, 0) == 0){
		errno = ENOTTY;
		return -1;
	}
	return 0;
}
