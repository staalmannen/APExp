/*
 * strptime-test: dates read back, as glibc reads them.
 *
 *	pcc -o strptime-test strptime-test.c && ./strptime-test
 *	gcc -w -o strptime-test strptime-test.c && ./strptime-test
 *
 * strptime let %Y take every digit there was, so "%Y%m%d" never matched, passed
 * over the formats it did not know, and left the day of the week 0. From php's
 * strptime_basic. nl_langinfo gave the first string of its table for every item.
 */
#define _GNU_SOURCE
#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <langinfo.h>

int nfail;

void
t(char *s, char *f, char *want)
{
	struct tm tm;
	char got[200], *e;

	memset(&tm, 0, sizeof tm);
	e = strptime(s, f, &tm);
	if(e == NULL)
		strcpy(got, "no");
	else
		sprintf(got, "%d-%d-%d %d:%d:%d w%d y%d z%d [%s]", tm.tm_year+1900,
			tm.tm_mon+1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec,
			tm.tm_wday, tm.tm_yday, (int)tm.tm_gmtoff, e);
	if(strcmp(got, want) == 0)
		printf("PASS \"%s\" as %s\n", s, f);
	else{
		printf("FAIL \"%s\" as %s: %s, not %s\n", s, f, got, want);
		nfail++;
	}
}

void
li(char *name, nl_item i, char *want)
{
	char *g = nl_langinfo(i);

	printf("%s nl_langinfo(%s) is \"%s\"\n", strcmp(g, want) == 0? "PASS": "FAIL", name, g);
	nfail += strcmp(g, want) != 0;
}

int
main(void)
{
	struct tm tm, *g;
	char buf[100];
	time_t c;
	int i, bad;

	t("20240115", "%Y%m%d", "2024-1-15 0:0:0 w1 y14 z0 []");
	t("20240229T235960", "%Y%m%dT%H%M%S", "2024-2-29 23:59:60 w4 y59 z0 []");
	t("2024-12-31 rest", "%Y-%m-%d", "2024-12-31 0:0:0 w2 y365 z0 [ rest]");
	t("2024-07-04", "%F", "2024-7-4 0:0:0 w4 y185 z0 []");
	t("10:00:00 AM July 2 1963 GMT", "%H:%M:%S %p %B %d %Y", "1963-7-2 10:0:0 w2 y182 z0 [ GMT]");
	t("10:00:00 07/02/63", "%H:%M:%S %m/%d/%y", "2063-7-2 10:0:0 w1 y182 z0 []");
	t("Tuesday July  2 10:00", "%A %B %e %R", "1900-7-2 10:0:0 w2 y182 z0 []");
	t("12:30:01 am", "%I:%M:%S %p", "1900-1-0 0:30:1 w0 y0 z0 []");
	t("12:30:01 PM", "%r", "1900-1-0 12:30:1 w0 y0 z0 []");
	t("Thu Jan  1 00:00:00 1970", "%c", "1970-1-1 0:0:0 w4 y0 z0 []");
	t("Sun, 06 Nov 1994 08:49:37 GMT", "%a, %d %b %Y %H:%M:%S GMT", "1994-11-6 8:49:37 w0 y309 z0 []");
	t("2000-03-01T01:02:03+0530", "%Y-%m-%dT%H:%M:%S%z", "2000-3-1 1:2:3 w3 y60 z19800 []");
	t("2000-03-01T01:02:03-08:00", "%Y-%m-%dT%H:%M:%S%z", "2000-3-1 1:2:3 w3 y60 z-28800 []");
	t("2000-03-01T01:02:03Z", "%Y-%m-%dT%H:%M:%S%z", "2000-3-1 1:2:3 w3 y60 z0 []");
	t("7", "%u", "1900-1-0 0:0:0 w0 y0 z0 []");
	t("20 24-1-15", "%C%y-%m-%d", "2024-1-15 0:0:0 w1 y14 z0 []");
	t("100%", "%j%%", "1900-1-0 0:0:0 w0 y99 z0 []");
	t("13", "%m", "no");
	t("x", "%d", "no");
	t("5", "%Q", "no");
	t("24:00", "%H:%M", "no");

	li("ABDAY_1", ABDAY_1, "Sun");
	li("DAY_7", DAY_7, "Saturday");
	li("ABMON_12", ABMON_12, "Dec");
	li("MON_1", MON_1, "January");
	li("AM_STR", AM_STR, "AM");
	li("PM_STR", PM_STR, "PM");
	li("RADIXCHAR", RADIXCHAR, ".");
	li("THOUSEP", THOUSEP, "");
	li("NOEXPR", NOEXPR, "^[nN]");
	li("T_FMT", T_FMT, "%H:%M:%S");

	/* every date, there and back */
	bad = 0;
	for(i = -20000; i < 40000; i += 7){
		c = (time_t)i*86400 + 12345;
		g = gmtime(&c);
		strftime(buf, sizeof buf, "%Y %b %e %T", g);
		memset(&tm, 0, sizeof tm);
		if(strptime(buf, "%Y %b %e %T", &tm) == NULL || tm.tm_wday != g->tm_wday
		|| tm.tm_yday != g->tm_yday || tm.tm_mday != g->tm_mday)
			bad++;
	}
	printf("%s 8571 dates there and back, %d wrong\n", bad? "FAIL": "PASS", bad);
	nfail += bad != 0;
	printf("%d failures\n", nfail);
	return nfail;
}
