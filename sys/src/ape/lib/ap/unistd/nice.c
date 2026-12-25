#include "lib.h"
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/resource.h>

/*
 * nice -- Plan 9 HAS process priorities, so this is not a stub.
 *
 * A process's base priority is the second-to-last number in
 * /proc/n/status (then the current priority, which the scheduler moves),
 * and `pri N' written to /proc/n/ctl sets it.  Normal is 10 (PriNormal),
 * HIGHER is more urgent, and the valid range is 0..19.  So the nice value
 * is PriNormal - basepri: nice 0 is pri 10, and a positive increment, which
 * POSIX makes LESS urgent, lowers the priority.
 *
 * The devproc rule is that only eve may set a priority above PriNormal,
 * so asking for a negative nice value answers EPERM there, which is
 * POSIX's own errno for "raising priority needs privilege".
 *
 * The status line is read from the END because its first three fields are
 * a name, a user and a state, and a name can be anything.
 *
 * POSIX returns the NEW nice value, which can legitimately be -1, so a
 * caller that cares clears errno first; xfile ignores the result.
 */
enum {
	PriNormal = 10,
	PriMax = 19,
};

static int
basepri(int pid)
{
	char buf[256], *f[16], *p;
	int fd, n, nf;

	snprintf(buf, sizeof buf, "/proc/%d/status", pid);
	fd = open(buf, O_RDONLY);
	if(fd < 0)
		return -1;
	n = read(fd, buf, sizeof buf - 1);
	close(fd);
	if(n <= 0)
		return -1;
	buf[n] = 0;
	/* keep the last fields only: the numbers are space-padded */
	nf = 0;
	for(p = strtok(buf, " \t\n"); p != NULL; p = strtok(NULL, " \t\n")){
		if(nf == 16){
			memmove(f, f+1, 15*sizeof f[0]);
			nf = 15;
		}
		f[nf++] = p;
	}
	if(nf < 2)
		return -1;
	return atoi(f[nf-2]);
}

/* base priority pri for the process, within what there is */
static int
setpri(int pid, int pri)
{
	char buf[32];
	int fd, n;

	if(pri < 0)
		pri = 0;
	if(pri > PriMax)
		pri = PriMax;
	snprintf(buf, sizeof buf, "/proc/%d/ctl", pid);
	fd = open(buf, O_WRONLY);
	if(fd < 0){
		errno = EPERM;
		return -1;
	}
	n = snprintf(buf, sizeof buf, "pri %d", pri);
	n = write(fd, buf, n);
	close(fd);
	if(n < 0){
		errno = EPERM;
		return -1;
	}
	return pri;
}

int
nice(int incr)
{
	int pid, pri;

	pid = getpid();
	pri = basepri(pid);
	if(pri < 0){
		errno = ENOSYS;
		return -1;
	}
	/* setpri clamps, as POSIX says an increment beyond the limit does */
	pri = setpri(pid, pri - incr);
	if(pri < 0)
		return -1;
	return PriNormal - pri;
}

/* one process at a time: POSIX's groups and users are not here */
static int
prio(int which, id_t who)
{
	int pid;

	if(which != PRIO_PROCESS){
		errno = EINVAL;
		return -1;
	}
	pid = who == 0? getpid(): (int)who;
	if(basepri(pid) < 0){
		errno = ESRCH;
		return -1;
	}
	return pid;
}

int
getpriority(int which, id_t who)
{
	int pid;

	if((pid = prio(which, who)) < 0)
		return -1;
	return PriNormal - basepri(pid);
}

int
setpriority(int which, id_t who, int value)
{
	int pid;

	if((pid = prio(which, who)) < 0)
		return -1;
	return setpri(pid, PriNormal - value) < 0? -1: 0;
}
