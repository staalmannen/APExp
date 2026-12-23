#include "lib.h"
#include <stdlib.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern void _shexec(const char *);

int
system(const char *s)
{
	int w, status;
	pid_t pid;
	if(!s)
		return 1; /* a command interpreter is available */
	pid = fork();
	if(pid == 0) {
		_shexec(s);	/* returns only if no sh exists */
		_exit(127);	/* POSIX: the shell could not be run */
	}
	if(pid < 0){
		_syserrno();
		return -1;
	}
	for(;;) {
		w = wait(&status);
		if(w == -1 || w == pid)
			break;
	}

	if(w == -1){
		_syserrno();
		return w;
	}
	return status;
}
