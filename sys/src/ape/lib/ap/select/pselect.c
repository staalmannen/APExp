#include <sys/types.h>
#include <sys/time.h>
#include <sys/select.h>
#include <signal.h>
#include <time.h>
#include <errno.h>

extern volatile int _sigcaught;		/* handlers run; signal/sigprocmask.c */

static long long
now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec*1000000LL + t.tv_nsec/1000;
}

/*
 * The mask and the wait are not one step here.  So a signal can still come
 * between the look at _sigcaught and the select(), and then nothing
 * interrupts it: with a mask, no single select() lasts for more than a
 * second, and most are shorter.
 */
int
pselect(int n, fd_set *r, fd_set *w, fd_set *e, const struct timespec *t, const sigset_t *mask)
{
	fd_set r0, w0, e0;
	struct timeval tv;
	sigset_t old;
	long long end, left, piece;
	int c, ret;

	if(t != NULL && (t->tv_sec < 0 || t->tv_nsec < 0 || t->tv_nsec >= 1000000000L)){
		errno = EINVAL;
		return -1;
	}
	if(mask == NULL){
		if(t == NULL)
			return select(n, r, w, e, NULL);
		tv.tv_sec = t->tv_sec;
		tv.tv_usec = (t->tv_nsec+999)/1000;
		if(tv.tv_usec == 1000000){
			tv.tv_sec++;
			tv.tv_usec = 0;
		}
		return select(n, r, w, e, &tv);
	}

	if(r) r0 = *r;
	if(w) w0 = *w;
	if(e) e0 = *e;
	end = 0;
	if(t != NULL)
		end = now() + t->tv_sec*1000000LL + (t->tv_nsec+999)/1000;
	c = _sigcaught;
	sigprocmask(SIG_SETMASK, mask, &old);
	for(piece = 20000;; piece = piece < 500000? piece*2: 1000000){
		if(c != _sigcaught){
			errno = EINTR;
			ret = -1;
			break;
		}
		left = piece;
		if(t != NULL){
			left = end - now();
			if(left < 0)
				left = 0;
			if(left > piece)
				left = piece;
		}
		tv.tv_sec = left/1000000;
		tv.tv_usec = left%1000000;
		ret = select(n, r, w, e, &tv);
		if(ret != 0 || t != NULL && now() >= end)
			break;
		if(r) *r = r0;
		if(w) *w = w0;
		if(e) *e = e0;
	}
	c = errno;
	sigprocmask(SIG_SETMASK, &old, NULL);
	errno = c;
	return ret;
}
