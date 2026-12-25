#ifndef __TIME_H
#define __TIME_H
#pragma lib "/$M/lib/ape/libap.a"

#include <stddef.h>

#ifndef _TIME_T
#define _TIME_T
typedef long long time_t;
#endif

#ifndef _CLOCK_T
#define _CLOCK_T
typedef long clock_t;
#endif

#ifndef _CLOCKID_T
#define _CLOCKID_T
typedef int clockid_t;
#endif

struct timespec {
	time_t tv_sec;
	long tv_nsec;
};

#define CLOCKS_PER_SEC 1000

/* obsolsecent, but required */
#define CLK_TCK CLOCKS_PER_SEC

#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1

#define TIMER_ABSTIME 1

/* C11 7.27.1: the time base for timespec_get. TIME_UTC is the only one
   the standard defines, and the only one implemented here. */
#define TIME_UTC 1

#ifndef _TIMER_T
#define _TIMER_T
typedef void* timer_t;
#endif

struct itimerspec {
	struct timespec it_interval;  /* reload interval (0 = one-shot) */
	struct timespec it_value;     /* time until first expiry (0 = disarmed) */
};
#ifndef CLOCK_PROCESS_CPUTIME_ID
#define CLOCK_PROCESS_CPUTIME_ID 2
#endif
#ifndef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID  3
#endif

/* musl */
struct tm {
	int tm_sec;
	int tm_min;
	int tm_hour;
	int tm_mday;
	int tm_mon;
	int tm_year;
	int tm_wday;
	int tm_yday;
	int tm_isdst;
	long tm_gmtoff;
	const char *tm_zone;
};

#ifdef __cplusplus
extern "C" {
#endif

extern clock_t clock(void);
extern double difftime(time_t, time_t);
extern time_t mktime(struct tm *);
extern time_t time(time_t *);
extern char *asctime(const struct tm *);
extern char *ctime(const time_t *);
extern struct tm *gmtime(const time_t *);
extern struct tm *localtime(const time_t *);
extern size_t strftime(char *, size_t, const char *, const struct tm *);
extern int clock_gettime(clockid_t, struct timespec *);
extern int clock_settime(clockid_t, struct timespec *);
extern int clock_getres(clockid_t, struct timespec *);
extern int clock_getcpuclockid(int, clockid_t *);
extern int timespec_get(struct timespec *, int);

extern struct tm *gmtime_r(const time_t *, struct tm *);
extern struct tm *localtime_r(const time_t *, struct tm *);
extern char *ctime_r(const time_t *, char *);
/*
 * `asctime_r' has been DEFINED in `time/ctime.c' and declared by no
 * header, which is the invariant this tree has about implicit `int':
 * a caller without a prototype gets the pointer TRUNCATED, with no
 * diagnostic.  It was found by calling it from `ctime_r' one screen
 * away in its own file -- `ctime.c:80 incompatible types: "IND CHAR"
 * and "INT" for op "RETURN"', and the `redeclaration of: asctime_r'
 * warning beside it was kencc complaining about its OWN implicit
 * declaration, 120 lines later, against the real definition.
 */
extern char *asctime_r(const struct tm *, char *);

extern char *strptime(const char *, const char *, struct tm *);
extern time_t timegm(struct tm *);

extern void tzset(void);

extern int nanosleep(const struct timespec *req, struct timespec *rem);
extern int clock_nanosleep(clockid_t, int, const struct timespec *, struct timespec *);

struct sigevent;	/* avoid pulling in signal.h */
extern int timer_create(clockid_t, struct sigevent *, timer_t *);
extern int timer_delete(timer_t);
extern int timer_settime(timer_t, int, const struct itimerspec *, struct itimerspec *);
extern int timer_gettime(timer_t, struct itimerspec *);
extern int timer_getoverrun(timer_t);

#ifdef __cplusplus
}
#endif

extern char *tzname[2];
extern long timezone;
extern long altzone;
extern int daylight;

/* POSIX.1-2024: opaque timezone handle used by tzalloc/tzfree/localtime_rz */
#ifndef __timezone_t_defined
struct tm_zone;
typedef struct tm_zone *timezone_t;
#define __timezone_t_defined 1
#endif

/*
 * Reentrant timezone conversions, POSIX.1-2024. The implementation is
 * gnulib's time_rz.c, built into libgnu.a rather than libap, so these
 * only resolve for programs that link it.
 *
 * They are declared here because gnulib normally declares them in its
 * own generated <time.h>, and APExp deletes that wrapper for shadowing
 * this header. Without a declaration a caller such as parse-datetime.c
 * gets the implicit int return, and assigning that to a timezone_t is
 * an error rather than a warning:
 *
 *   incompatible types: "IND STRUCT tm_zone" and "INT" for op "AS"
 */
extern timezone_t tzalloc(char const *);
extern void tzfree(timezone_t);
extern struct tm *localtime_rz(timezone_t, time_t const *, struct tm *);
extern time_t mktime_z(timezone_t, struct tm *);

#include <sys/times.h> /* times */
#include <sys/time.h> /* gettimeofday */

#endif /* __TIME_H */
