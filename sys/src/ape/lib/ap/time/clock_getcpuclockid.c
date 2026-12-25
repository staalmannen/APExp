#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>

/* only our own can be read; it returns the error, not -1 */
int
clock_getcpuclockid(pid_t pid, clockid_t *clock)
{
	if(pid == 0 || pid == getpid()){
		*clock = CLOCK_PROCESS_CPUTIME_ID;
		return 0;
	}
	return pid < 0 || kill(pid, 0) < 0? ESRCH: EPERM;
}
