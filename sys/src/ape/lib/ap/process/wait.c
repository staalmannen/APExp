#include "lib.h"
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include "sys9.h"
#include "dir.h"
#include <dirent.h>

/*
 * status not yet collected for processes that have exited
 */
typedef struct Waited Waited;
struct Waited {
	Waitmsg*	msg;
	Waited*	next;
	ulong	seq;
};
static Waited *wd;
ulong	_waitseq;	/* messages kept so far */

static Waitmsg *
lookpid(int pid)
{
	Waited **wl, *w;
	Waitmsg *msg;

	for(wl = &wd; (w = *wl) != nil; wl = &w->next)
		if(pid <= 0 || w->msg->pid == pid){
			msg = w->msg;
			*wl = w->next;
			free(w);
			return msg;
		}
	return 0;
}

/* keep a message for a later wait; pthread_join finds these as well */
void
_waitsave(Waitmsg *msg)
{
	Waited *w;

	w = malloc(sizeof(*w));
	if(w == nil){
		/* lost it; what can we do? */
		free(msg);
		return;
	}
	w->msg = msg;
	w->next = wd;
	w->seq = ++_waitseq;
	wd = w;
}

/*
 * After fork: a message kept for this pid BEFORE the fork (seq says which)
 * is an earlier process's, one that nobody waited for, such as a killed
 * select() helper.  Left there, it became the new child's exit status as
 * soon as the pids had come round: php's test driver saw its tests "killed".
 */
void
_waitforget(int pid, ulong seq)
{
	Waited **wl, *w;

	for(wl = &wd; (w = *wl) != nil; )
		if(w->msg->pid == pid && w->seq <= seq){
			*wl = w->next;
			free(w->msg);
			free(w);
		}else
			wl = &w->next;
}

/*
 * Forked and not yet waited for, as far as this image knows.  Only a
 * hint: a thread's children count here too, and a process that was
 * exec'd does not know of children it had before.
 */
int	_nkids;
extern int _nokids;	/* rfork.c: this pid has no others, for certain */

/* what /proc/n/wait holds: 1 a message, 0 none, -1 cannot tell */
static int
pending(void)
{
	char pname[50];
	Dir *d;
	int r;

	snprintf(pname, sizeof(pname), "/proc/%d/wait", getpid());
	d = _dirstat(pname);
	if(d == nil)
		return -1;
	r = d->length != 0;
	free(d);
	return r;
}

/* is the process with this /proc entry our child?  -1: it is gone */
static int
ischild(const char *pid)
{
	char b[50];
	int fd, n;

	snprintf(b, sizeof b, "/proc/%s/ppid", pid);
	fd = _OPEN(b, 0);
	if(fd < 0)
		return -1;
	n = _READ(fd, b, sizeof b-1);
	_CLOSE(fd);
	if(n <= 0)
		return -1;
	b[n] = 0;
	return atoi(b) == getpid();
}

/*
 * bash asks after every command, so this must not need a system call:
 * with a stat each time, that was most of the time of a loop, and looking
 * through /proc each time made one of 5000 commands take minutes.
 */
static int
nokids(void)
{
	return _nkids <= 0 && _nokids == getpid();
}

/*
 * Can wait4(wpid) still get something, now or later?  await() knows,
 * but it says so only by blocking or not.
 */
static int
haskids(pid_t wpid)
{
	char pid[20];
	DIR *dp;
	struct dirent *e;
	int r;

	if(wpid > 0){
		snprintf(pid, sizeof pid, "%d", wpid);
		return ischild(pid) == 1;
	}
	if(_nkids > 0)
		return 1;
	if((dp = opendir("/proc")) == NULL)
		return 1;
	r = 0;
	while(r == 0 && (e = readdir(dp)) != NULL)
		if(e->d_name[0] >= '0' && e->d_name[0] <= '9')
			r = ischild(e->d_name) == 1;
	closedir(dp);
	if(r == 0)
		_nokids = getpid();
	return r;
}

static int
waitstatus(Waitmsg *w)
{
	int r, t;
	char *bp, *ep, b[20];

	r = 0;
	t = 0;
	if(w->msg[0]){
		/*
		 * The message is "prog pid: string", and both prog and the
		 * string can have a colon ("sys: trap: fault ...").
		 */
		snprintf(b, sizeof b, " %d:", w->pid);
		bp = strstr(w->msg, b);
		bp = bp != nil? bp+strlen(b): w->msg;
		while(*bp == ' ')
			bp++;
		r = strtol(bp, &ep, 10);
		if(*ep == 0){
			if(r < 0 || r >= 256)
				r = 1;
		}else{
			t = _stringsig(bp);
			if(t == 0)
				r = 1;
		}
	}
	return (r<<8) | t;
}

static void
waitresource(struct rusage *ru, Waitmsg *w)
{
	memset(ru, 0, sizeof(*ru));
	ru->ru_utime.tv_sec = w->time[0]/1000;
	ru->ru_utime.tv_usec = (w->time[0]%1000)*1000;
	ru->ru_stime.tv_sec = w->time[1]/1000;
	ru->ru_stime.tv_usec = (w->time[1]%1000)*1000;
}

pid_t
wait(int *status)
{
	return wait4(-1, status, 0, nil);
}

pid_t
waitpid(pid_t wpid, int *status, int options)
{
	return wait4(wpid, status, options, nil);
}

pid_t
wait3(int *status, int options, struct rusage *res)
{
	return wait4(-1, status, options, res);
}

pid_t
wait4(pid_t wpid, int *status, int options, struct rusage *res)
{
	Waitmsg *w;

	w = lookpid(wpid);
	if(w == nil){
		for(;;){
			/*
			 * WNOHANG must look before EVERY _WAIT, not only
			 * the first: the message that is there may be
			 * another child's, and then this one would block.
			 * And a pid that is not our child is ECHILD, which
			 * await() would only say once we have no children
			 * at all.  pending() again after haskids(): a
			 * child leaves its message before it disappears.
			 */
			if((options & WNOHANG) || wpid > 0)
			if(nokids() || pending() == 0){
				if(nokids() || !haskids(wpid) && pending() == 0){
					errno = ECHILD;
					return -1;
				}
				if(options & WNOHANG)
					return 0;
			}
			w = _WAIT();
			if(w == nil){
				_syserrno();
				return -1;
			}
			if(_nkids > 0)
				_nkids--;
			if(wpid <= 0 || w->pid == wpid)
				break;
			_waitsave(w);
		}
	}
	if(res != nil)
		waitresource(res, w);
	if(status != nil)
		*status = waitstatus(w);
	wpid = w->pid;
	free(w);
	return wpid;
}
