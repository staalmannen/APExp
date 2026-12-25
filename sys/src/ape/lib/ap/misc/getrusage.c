#include <sys/types.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/resource.h>
#include <string.h>
#include <errno.h>

/* the times, in milliseconds as times() has them; Plan 9 counts nothing else */
int
getrusage(int who, struct rusage *usage)
{
	struct tms t;
	clock_t u, s;

	if(who != RUSAGE_SELF && who != RUSAGE_CHILDREN){
		errno = EINVAL;
		return -1;
	}
	memset(usage, 0, sizeof *usage);
	times(&t);
	u = who == RUSAGE_SELF? t.tms_utime: t.tms_cutime;
	s = who == RUSAGE_SELF? t.tms_stime: t.tms_cstime;
	usage->ru_utime.tv_sec = u/1000;
	usage->ru_utime.tv_usec = u%1000*1000;
	usage->ru_stime.tv_sec = s/1000;
	usage->ru_stime.tv_usec = s%1000*1000;
	return 0;
}
