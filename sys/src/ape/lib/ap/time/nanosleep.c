#include "../include/lib.h"
#include <sys/types.h>
#include <time.h>
#include <errno.h>
#include "../include/sys9.h"

int
nanosleep(struct timespec *req, struct timespec *rem)
{
	long long ms, left;
	struct timespec a, b;

	if(req->tv_sec < 0 || req->tv_nsec < 0 || req->tv_nsec >= 1000000000){
		errno = EINVAL;
		return -1;
	}
	ms = (long long)req->tv_sec * 1000 + (req->tv_nsec + 999999) / 1000000;
	if(rem)
		clock_gettime(CLOCK_MONOTONIC, &a);
	if(_SLEEP(ms) < 0) {
		if(rem) {
			clock_gettime(CLOCK_MONOTONIC, &b);
			left = ((long long)req->tv_sec - (b.tv_sec - a.tv_sec)) * 1000000000
				+ req->tv_nsec - (b.tv_nsec - a.tv_nsec);
			if(left < 0)
				left = 0;
			rem->tv_sec = left / 1000000000;
			rem->tv_nsec = left % 1000000000;
		}
		errno = EINTR;
		return -1;
	}
	return 0;
}
