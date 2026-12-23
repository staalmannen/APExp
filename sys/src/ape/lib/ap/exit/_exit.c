#include "lib.h"
#include "sys9.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

int _finishing = 0;
int _sessleader = 0;

/*
 * Ends the processes that select() and listen() started, once there are
 * any; see plan9/_buf.c.  The last thing a process does, whether it
 * exits or is killed, so it is no atexit() function: those are not run
 * for _exit() or a signal.
 */
void (*_killhelpers)(void);

/*
 * _endthreads(0) ends the other threads of this process, main too: they
 * share _finishing and exitstatus with us, so any note makes them leave with
 * that status (see _notehandler).  _endthreads(1) forgets them, in the child
 * of a fork().  Set by the first pthread_create().
 */
void (*_endthreads)(int forked);

static char exitstatus[ERRMAX];

/* this process is one of the helpers itself: it has nothing to clean up */
void
_ishelper(void)
{
	_killhelpers = 0;
	_endthreads = 0;
	_sigforked(0);
}

/* we are going to die of this note */
void
_noteexit(char *msg)
{
	if(_killhelpers)
		(*_killhelpers)();
	if(_endthreads){
		strncpy(exitstatus, msg, ERRMAX);
		exitstatus[ERRMAX-1] = '\0';
		_finishing = 1;
		(*_endthreads)(0);
	}
}

_Noreturn void
_exit(int status)
{
	_finish(status, 0);
}

void
_finish(int status, char *term)
{
	char *cp;

	if(_finishing)
		_EXITS(exitstatus);
	_finishing = 1;
	if(status){
		cp = _ultoa(exitstatus, status & 0xFF);
		*cp = 0;
	}else if(term){
		strncpy(exitstatus, term, ERRMAX);
		exitstatus[ERRMAX-1] = '\0';
	}
	if(_killhelpers)
		(*_killhelpers)();
	if(_endthreads)
		(*_endthreads)(0);
	if(_sessleader)
		kill(0, SIGTERM);
	_EXITS(exitstatus);
}

/* emulate: return p+sprintf(p, "%uld", v) */
#define IDIGIT 15
char *
_ultoa(char *p, unsigned long v)
{
	char s[IDIGIT];
	int n, i;

	s[IDIGIT-1] = 0;
	for(i = IDIGIT-2; i; i--){
		n = v % 10;
		s[i] = n + '0';
		v = v / 10;
		if(v == 0)
			break;
	}
	strcpy(p, s+i);
	return p + (IDIGIT-1-i);
}
