#include <signal.h>
#include "lib.h"
#include "sys9.h"

/*
 * Kill a helper process of ours and wait until it is gone, with the
 * files it had open.  1 if it is, 0 after a second.
 *
 * That another kill() fails does not say it is gone: a process has room
 * for a few notes only, and on a busy machine it has not looked at the
 * first when the last does not fit.  Signal 0 posts none.
 */
int
_killwait(int pid)
{
	int i;

	for(i = 0; kill(pid, 0) == 0; i++){
		if(i >= 60)
			return 0;
		if(i%10 == 0)
			kill(pid, SIGKILL);
		_SLEEP(i < 10 ? 1 : 20);
	}
	return 1;
}
