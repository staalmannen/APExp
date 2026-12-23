#define _REENTRANT_SOURCE
#include <time.h>
#include <errno.h>

/*
 * mktime.  The fields may be out of range; the time zone's own rules
 * come from localtime_r, which also writes the whole struct back, as
 * POSIX asks for tm_wday and tm_yday and everybody does for tm_isdst,
 * tm_gmtoff and tm_zone.
 *
 * It used to give those three back untouched, and answered -1 for every
 * time before 1970.  mktime-xcheck.sh compares this file with glibc.
 */

/* days from 1970-01-01 to the first of month m (0-11) of year y */
static long long
daysto(long long y, int m)
{
	static short before[12] =
		{ 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	long long n, era;

	/* move the year into 0 .. 399, where dividing is simple */
	era = y/400;
	if(y%400 < 0)
		era--;
	y -= era*400;
	n = 365*y + (y+3)/4 - (y+99)/100 + (y+399)/400;
	n += before[m];
	if(m > 1 && y%4 == 0 && (y%100 != 0 || y == 0))
		n++;
	return era*146097 + n - 719528;
}

time_t
mktime(struct tm *t)
{
	long long y, a, off;
	time_t b;
	struct tm tt;
	int m, i, isdst;

	y = (long long)t->tm_year + 1900 + t->tm_mon/12;
	m = t->tm_mon%12;
	if(m < 0){
		m += 12;
		y--;
	}
	/* as if it were UTC */
	a = (daysto(y, m) + t->tm_mday - 1)*86400
		+ (long long)t->tm_hour*3600 + (long long)t->tm_min*60
		+ t->tm_sec;

	/*
	 * Which offset holds at the time we look for?  Start with the one
	 * at a.  If the answer has another, that is the one to use; in the
	 * hour that a change skips no offset fits, and we stay with the
	 * second.
	 */
	isdst = t->tm_isdst;
	b = a;
	if(localtime_r(&b, &tt) == NULL)
		goto bad;
	for(i = 0; i < 2; i++){
		off = tt.tm_gmtoff;
		b = a - off;
		if(localtime_r(&b, &tt) == NULL)
			goto bad;
		if(tt.tm_gmtoff == off)
			break;
	}
	/* the caller says which clock was meant, and it was the other one */
	if(isdst >= 0 && (isdst != 0) != (tt.tm_isdst != 0)){
		b += isdst ? -3600 : 3600;
		if(localtime_r(&b, &tt) == NULL)
			goto bad;
	}
	*t = tt;
	return b;
bad:
	errno = EOVERFLOW;
	return -1;
}
