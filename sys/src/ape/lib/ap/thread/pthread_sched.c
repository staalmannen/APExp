#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <signal.h>
#include <errno.h>

/* as sched/: SCHED_OTHER with priority 0, and nothing else */
static int
there(pthread_t t)
{
	return t > 0 && kill(t, 0) == 0;
}

int
pthread_getschedparam(pthread_t t, int *policy, struct sched_param *p)
{
	if(!there(t))
		return ESRCH;
	*policy = SCHED_OTHER;
	p->sched_priority = 0;
	return 0;
}

int
pthread_setschedparam(pthread_t t, int policy, const struct sched_param *p)
{
	if(!there(t))
		return ESRCH;
	if(policy == SCHED_FIFO || policy == SCHED_RR)
		return ENOTSUP;
	if(policy != SCHED_OTHER || p->sched_priority != 0)
		return EINVAL;
	return 0;
}

int
pthread_setschedprio(pthread_t t, int prio)
{
	if(!there(t))
		return ESRCH;
	return prio == 0? 0: EINVAL;
}

static int level;

/* a hint, and it reads back */
int
pthread_setconcurrency(int n)
{
	if(n < 0)
		return EINVAL;
	level = n;
	return 0;
}

int
pthread_getconcurrency(void)
{
	return level;
}

/* a thread is a process, and only our own clock can be read */
int
pthread_getcpuclockid(pthread_t t, clockid_t *clock)
{
	if(!there(t))
		return ESRCH;
	if(t != pthread_self())
		return ENOTSUP;
	*clock = CLOCK_THREAD_CPUTIME_ID;
	return 0;
}
