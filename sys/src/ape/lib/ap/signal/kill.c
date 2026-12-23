#include "lib.h"
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include "sys9.h"

/*
 * The raw system calls, not open(): that gives out OPEN_MAX descriptors
 * at most, and a program that has them all could signal nobody.  Our
 * callers want to know whether a process is there, so only what is not
 * there is ESRCH.
 */
static int
note(int pid, char *msg, char *fmt)
{
	int f;
	char pname[50];

	sprintf(pname, fmt, pid);
	f = _OPEN(pname, 1);
	if(f < 0){
		_syserrno();
		if(errno == ENOENT)
			errno = ESRCH;
		return -1;
	}
	if(msg != 0 && _WRITE(f, msg, strlen(msg)) < 0){
		_syserrno();
		if(errno != ESRCH)
			errno = EPERM;
		_CLOSE(f);
		return -1;
	}
	_CLOSE(f);
	return 0;
}

int
kill(pid_t pid, int sig)
{
	char *msg;
	int sid, r, mpid;

	if(sig == 0)
		msg = 0;
	else {
		msg = _sigstring(sig);
		if(msg == 0) {
			errno = EINVAL;
			return -1;
		} 
	}

	if(pid < 0) {
		sid = getpgrp();
		mpid = getpid();
		if(setpgid(mpid, -pid) == 0) {
			r = note(mpid, msg, "/proc/%d/notepg");
			setpgid(mpid, sid);
		} else {
			r = -1;
		}
	} else if(pid == 0)
		r = note(getpid(), msg, "/proc/%d/notepg");
	else
		r = note(pid, msg, "/proc/%d/note");
	return r;
}
