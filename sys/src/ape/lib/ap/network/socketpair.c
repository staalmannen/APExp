/* posix */
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>

/* bsd extensions */
#include <sys/uio.h>
#include <sys/socket.h>

extern int _sock_typeflags(int, int);

int
socketpair(int domain, int type, int protocol, int *sv)
{
	int tflags;

	/* SOCK_NONBLOCK/SOCK_CLOEXEC: see socket.c */
	tflags = type & (SOCK_NONBLOCK|SOCK_CLOEXEC);
	switch(domain){
	case PF_UNIX:
		if(pipe(sv) < 0)
			return -1;
		if(_sock_typeflags(sv[0], tflags) < 0){
			close(sv[1]);
			return -1;
		}
		if(_sock_typeflags(sv[1], tflags) < 0){
			close(sv[0]);
			return -1;
		}
		return 0;
	default:
		errno = EOPNOTSUPP;
		return -1;
	}
}
