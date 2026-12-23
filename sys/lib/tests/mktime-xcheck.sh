#!/bin/sh
# mktime-xcheck.sh -- libap's mktime.c beside glibc's, on the build host.
#
# Both run on glibc's localtime_r, so what is compared is mktime and not
# the time zone rules (tz-xcheck.c does those).  Every half hour of 40
# years, in zones with and without summer time and on both hemispheres,
# with tm_isdst right and with -1; then fields out of range (not tm_sec:
# glibc adds that as elapsed time, across a change of the clock, where
# this file puts it on the wall clock like the others).
#
# Not counted: with -1, a time that a change of the clock skips (no answer
# reads as asked) or repeats (both do).  POSIX leaves the choice open
# there.  The count is printed.
#
#	sh mktime-xcheck.sh
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d) || exit 1
trap 'rm -rf "$t"' EXIT
sed 's/^mktime(/ap_mktime(/' "$here/../../src/ape/lib/ap/time/mktime.c" >"$t/m.c"
grep -q '^ap_mktime(' "$t/m.c" || { echo "mktime.c has changed shape"; exit 1; }
cat >"$t/x.c" <<'X'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
extern time_t ap_mktime(struct tm*);
static long n, bad, open_;
static int same(struct tm *a, struct tm *b)
{
	return a->tm_sec==b->tm_sec && a->tm_min==b->tm_min && a->tm_hour==b->tm_hour
	&& a->tm_mday==b->tm_mday && a->tm_mon==b->tm_mon && a->tm_year==b->tm_year
	&& a->tm_wday==b->tm_wday && a->tm_yday==b->tm_yday && a->tm_isdst==b->tm_isdst
	&& a->tm_gmtoff==b->tm_gmtoff && strcmp(a->tm_zone,b->tm_zone)==0;
}
/* does the clock on the wall at x read what was asked for? */
static int asked(time_t x, struct tm in)
{
	struct tm l;
	localtime_r(&x,&l);
	return x + l.tm_gmtoff == timegm(&in);
}
static void one(const char *z, struct tm in, int mayskip)
{
	struct tm a=in, b=in; time_t x, y;
	x = ap_mktime(&a); y = mktime(&b); n++;
	if(x==y && same(&a,&b)) return;
	if(mayskip && asked(x,in)==asked(y,in)){ open_++; return; }
	if(bad++ < 10) printf("%s %04d-%02d-%02d %02d:%02d:%02d dst %d: ours %lld glibc %lld\n", z,
		in.tm_year+1900, in.tm_mon+1, in.tm_mday, in.tm_hour, in.tm_min, in.tm_sec,
		in.tm_isdst, (long long)x, (long long)y);
}
int main(int c, char **v)
{
	static const char *zs[]={"UTC","Europe/Stockholm","America/New_York","Australia/Sydney","Asia/Kolkata"};
	struct tm tm; time_t t; int i,k;
	for(i=0;i<5;i++){
		setenv("TZ",zs[i],1); tzset();
		for(t=-400000000;t<900000000;t+=1800){
			localtime_r(&t,&tm); one(zs[i],tm,0);
			tm.tm_isdst=-1; tm.tm_zone="x"; tm.tm_gmtoff=1; one(zs[i],tm,1);
		}
		srand(1);
		for(k=0;k<200000;k++){
			memset(&tm,0,sizeof tm);
			tm.tm_year=rand()%800-300; tm.tm_mon=rand()%200-100; tm.tm_mday=rand()%2000-1000;
			tm.tm_hour=rand()%2000-1000; tm.tm_min=rand()%200000-100000; tm.tm_sec=rand()%60;
			tm.tm_isdst=-1; one(zs[i],tm,1);
		}
	}
	printf("%ld cases, %ld in a skipped or repeated hour, %ld failure(s)\n",n,open_,bad);
	return bad!=0;
}
X
${CC:-cc} -D_GNU_SOURCE -O1 -Wall -o "$t/x" "$t/x.c" "$t/m.c" && "$t/x"
