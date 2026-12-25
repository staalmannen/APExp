#include <stdlib.h>
#include <langinfo.h>
#include <time.h>
#include <ctype.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

/*
 * musl's, with what glibc does more: the day of the week and of the year follow
 * from the date, a number may have spaces before it (strftime's %e writes one),
 * %z takes +hh:mm and Z, and %u gives 0 for Sunday.
 */

enum {
	Fmon	= 1,
	Fmday	= 2,
	Fwday	= 4,
	Fyday	= 8
};

static const short mdays[] = {0,31,59,90,120,151,181,212,243,273,304,334};

static int
leap(int y)
{
	return y%4 == 0 && (y%100 != 0 || y%400 == 0);
}

static void
complete(struct tm *tm, int have)
{
	int y, yd;

	if((have & (Fmon|Fmday)) == (Fmon|Fmday)){
		y = tm->tm_year + 1900;
		yd = mdays[tm->tm_mon] + tm->tm_mday - 1 + (tm->tm_mon > 1 && leap(y));
		if((have & Fyday) == 0)
			tm->tm_yday = yd;
		if((have & Fwday) == 0){
			y = (y%400 + 400)%400 + 399;	/* same day, and y-1 positive */
			tm->tm_wday = (1 + y + y/4 - y/100 + y/400 + yd)%7;
		}
	}
}

static char*
parse(const char *s, const char *f, struct tm *tm, int *have)
{
	int i, w, neg, sunday = 0, adj, min, range, *dest, dummy;
	const char *ex;
	char tmp[20], *p;
	size_t len;
	int want_century = 0, century = 0, relyear = 0;
	while (*f) {
		if (*f != '%') {
			if (isspace((unsigned char)*f)) for (; *s && isspace((unsigned char)*s); s++);
			else if (*s != *f) return 0;
			else s++;
			f++;
			continue;
		}
		f++;
		if (*f == '+') f++;
		if (isdigit((unsigned char)*f)) {
			char *new_f;
			w=strtoul(f, &new_f, 10);
			f = new_f;
		} else {
			w=-1;
		}
		adj=0;
		while ((*f == 'E' || *f == 'O') && isalpha((unsigned char)f[1])) f++;
		switch (*f++) {
		case 'a': case 'A':
			dest = &tm->tm_wday;
			min = ABDAY_1;
			range = 7;
			goto symbolic_range;
		case 'b': case 'B': case 'h':
			dest = &tm->tm_mon;
			min = ABMON_1;
			range = 12;
			goto symbolic_range;
		case 'c':
			s = parse(s, nl_langinfo(D_T_FMT), tm, have);
			if (!s) return 0;
			break;
		case 'C':
			dest = &century;
			if (w<0) w=2;
			want_century |= 2;
			goto numeric_digits;
		case 'd': case 'e':
			dest = &tm->tm_mday;
			min = 1;
			range = 31;
			goto numeric_range;
		case 'D':
			s = parse(s, "%m/%d/%y", tm, have);
			if (!s) return 0;
			break;
		case 'F':
			/* Use temp buffer to implement the odd requirement
			 * that entire field be width-limited but the year
			 * subfield not itself be limited. */
			i = 0;
			if (*s == '-' || *s == '+') tmp[i++] = *s++;
			while (*s=='0' && isdigit((unsigned char)s[1])) s++;
			for (; *s && i<(size_t)w && i+1<sizeof tmp; i++) {
				tmp[i] = *s++;
			}
			tmp[i] = 0;
			p = parse(tmp, "%12Y-%m-%d", tm, have);
			if (!p) return 0;
			s -= tmp+i-p;
			break;
		case 'H':
			dest = &tm->tm_hour;
			min = 0;
			range = 24;
			goto numeric_range;
		case 'I':
			dest = &tm->tm_hour;
			min = 1;
			range = 12;
			goto numeric_range;
		case 'j':
			dest = &tm->tm_yday;
			min = 1;
			range = 366;
			adj = 1;
			goto numeric_range;
		case 'm':
			dest = &tm->tm_mon;
			min = 1;
			range = 12;
			adj = 1;
			goto numeric_range;
		case 'M':
			dest = &tm->tm_min;
			min = 0;
			range = 60;
			goto numeric_range;
		case 'n': case 't':
			for (; *s && isspace((unsigned char)*s); s++);
			break;
		case 'p':
			ex = nl_langinfo(AM_STR);
			len = strlen(ex);
			if (!strncasecmp(s, ex, len)) {
				tm->tm_hour %= 12;
				s += len;
				break;
			}
			ex = nl_langinfo(PM_STR);
			len = strlen(ex);
			if (!strncasecmp(s, ex, len)) {
				tm->tm_hour %= 12;
				tm->tm_hour += 12;
				s += len;
				break;
			}
			return 0;
		case 'r':
			s = parse(s, nl_langinfo(T_FMT_AMPM), tm, have);
			if (!s) return 0;
			break;
		case 'R':
			s = parse(s, "%H:%M", tm, have);
			if (!s) return 0;
			break;
		case 's':
			/* Parse only. Effect on tm is unspecified
			 * and presently no effect is implemented.. */
			if (*s == '-') s++;
			if (!isdigit((unsigned char)*s)) return 0;
			while (isdigit((unsigned char)*s)) s++;
			break;
		case 'S':
			dest = &tm->tm_sec;
			min = 0;
			range = 61;
			goto numeric_range;
		case 'T':
			s = parse(s, "%H:%M:%S", tm, have);
			if (!s) return 0;
			break;
		case 'U':
		case 'W':
			/* Throw away result of %U, %V, %W, %g, and %G. Effect
			 * is unspecified and there is no clear right choice. */
			dest = &dummy;
			min = 0;
			range = 54;
			goto numeric_range;
		case 'V':
			dest = &dummy;
			min = 1;
			range = 53;
			goto numeric_range;
		case 'g':
			dest = &dummy;
			w = 2;
			goto numeric_digits;
		case 'G':
			dest = &dummy;
			if (w<0) w=4;
			goto numeric_digits;
		case 'u':
			dest = &tm->tm_wday;
			min = 1;
			range = 7;
			sunday = 1;
			goto numeric_range;
		case 'w':
			dest = &tm->tm_wday;
			min = 0;
			range = 7;
			goto numeric_range;
		case 'x':
			s = parse(s, nl_langinfo(D_FMT), tm, have);
			if (!s) return 0;
			break;
		case 'X':
			s = parse(s, nl_langinfo(T_FMT), tm, have);
			if (!s) return 0;
			break;
		case 'y':
			dest = &relyear;
			w = 2;
			want_century |= 1;
			goto numeric_digits;
		case 'Y':
			dest = &tm->tm_year;
			if (w<0) w=4;
			adj = 1900;
			want_century = 0;
			goto numeric_digits;
		case 'z':
			while (isspace((unsigned char)*s)) s++;
			if (*s == 'Z') {
				tm->tm_gmtoff = 0;
				s++;
				break;
			}
			if (*s == '+') neg = 0;
			else if (*s == '-') neg = 1;
			else return 0;
			s++;
			if (!isdigit((unsigned char)s[0]) || !isdigit((unsigned char)s[1])) return 0;
			i = (s[0]-'0')*36000 + (s[1]-'0')*3600;
			s += 2;
			ex = s + (*s == ':');
			if (isdigit((unsigned char)ex[0]) && isdigit((unsigned char)ex[1])) {
				i += (ex[0]-'0')*600 + (ex[1]-'0')*60;
				s = ex + 2;
			}
			tm->tm_gmtoff = neg ? -i : i;
			break;
		case 'Z':
			while (isspace((unsigned char)*s)) s++;
			for (i=1; i>=0; i--) {
				len = strlen(tzname[i]);
				if (len && !strncmp(s, tzname[i], len) && !isalnum((unsigned char)s[len])) {
					tm->tm_isdst = i;
					break;
				}
			}
			while (*s && !isspace((unsigned char)*s)) s++;
			break;
		case '%':
			if (*s++ != '%') return 0;
			break;
		default:
			return 0;
		numeric_range:
			while (isspace((unsigned char)*s)) s++;
			if (!isdigit((unsigned char)*s)) return 0;
			*dest = 0;
			for (i=1; i<=min+range && isdigit((unsigned char)*s); i*=10)
				*dest = *dest * 10 + *s++ - '0';
			if (*dest - min >= (unsigned)range) return 0;
			*dest -= adj;
			if (sunday) *dest %= 7, sunday = 0;
			goto update;
		numeric_digits:
			while (isspace((unsigned char)*s)) s++;
			neg = 0;
			if (*s == '+') s++;
			else if (*s == '-') neg=1, s++;
			if (!isdigit((unsigned char)*s)) return 0;
			for (*dest=i=0; i<w && isdigit((unsigned char)*s); i++)
				*dest = *dest * 10 + *s++ - '0';
			if (neg) *dest = -*dest;
			*dest -= adj;
			goto update;
		symbolic_range:
			for (i=2*range-1; i>=0; i--) {
				ex = nl_langinfo(min+i);
				len = strlen(ex);
				if (strncasecmp(s, ex, len)) continue;
				s += len;
				*dest = i % range;
				break;
			}
			if (i<0) return 0;
			goto update;
		update:
			if (dest == &tm->tm_mon) *have |= Fmon;
			else if (dest == &tm->tm_mday) *have |= Fmday;
			else if (dest == &tm->tm_wday) *have |= Fwday;
			else if (dest == &tm->tm_yday) *have |= Fyday;
		}
	}
	if (want_century) {
		tm->tm_year = relyear;
		if (want_century & 2) tm->tm_year += century * 100 - 1900;
		else if (tm->tm_year <= 68) tm->tm_year += 100;
	}
	return (char *)s;
}

char *
strptime(const char *restrict s, const char *restrict f, struct tm *restrict tm)
{
	int have = 0;
	char *e;

	e = parse(s, f, tm, &have);
	if (e != NULL) complete(tm, have);
	return e;
}
