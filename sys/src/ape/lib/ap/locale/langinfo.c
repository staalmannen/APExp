#include <locale.h>
#include <string.h>
#include <nl_types.h>
#include <langinfo.h>
#include "../include/locale_impl.h"

static const char c_time[] =
	"Sun\0" "Mon\0" "Tue\0" "Wed\0" "Thu\0" "Fri\0" "Sat\0"
	"Sunday\0" "Monday\0" "Tuesday\0" "Wednesday\0"
	"Thursday\0" "Friday\0" "Saturday\0"
	"Jan\0" "Feb\0" "Mar\0" "Apr\0" "May\0" "Jun\0"
	"Jul\0" "Aug\0" "Sep\0" "Oct\0" "Nov\0" "Dec\0"
	"January\0"   "February\0" "March\0"    "April\0"
	"May\0"       "June\0"     "July\0"     "August\0"
	"September\0" "October\0"  "November\0" "December\0"
	"AM\0" "PM\0"
	"%a %b %e %T %Y\0"
	"%m/%d/%y\0"
	"%H:%M:%S\0"
	"%I:%M:%S %p\0"
	"\0"
	"\0"
	"%m/%d/%y\0"
	"0123456789\0"
	"%a %b %e %T %Y\0"
	"%H:%M:%S";

static const char c_messages[] = "^[yY]\0" "^[nN]\0" "yes\0" "no";
static const char c_numeric[] = ".\0" "";

/*
 * The high 16 bits of nl_item encode the locale category, but the
 * encoding used by the macros in langinfo.h is musl's category
 * numbering (NUMERIC=1, TIME=2, COLLATE=3, MONETARY=4, MESSAGES=5),
 * NOT the LC_* values from our locale.h (where LC_ALL=0, LC_COLLATE=1,
 * LC_CTYPE=2, LC_MONETARY=3, LC_NUMERIC=4, LC_TIME=5, LC_MESSAGES=1729).
 * The switch below must use the musl encoding, since that's what the
 * langinfo.h macro values were derived from.
 */
#define MUSL_CAT_NUMERIC  1
#define MUSL_CAT_TIME     2
#define MUSL_CAT_MONETARY 4
#define MUSL_CAT_MESSAGES 5

char *nl_langinfo_l(nl_item item, locale_t loc)
{
	int cat = item >> 16;
	int idx = item & 65535;
	const char *str;

	if (item == CODESET) return loc->cat[LC_CTYPE] ? "UTF-8" : "ASCII";

	/* _NL_LOCALE_NAME extension */
	if (idx == 65535 && cat < LC_ALL)
		return loc->cat[cat] ? (char *)loc->cat[cat]->name : "C";

	switch (cat) {
	case MUSL_CAT_NUMERIC:
		if (idx > 1) return "";
		str = c_numeric;
		break;
	case MUSL_CAT_TIME:
		if (idx > 0x31) return "";
		str = c_time;
		break;
	case MUSL_CAT_MONETARY:
		if (idx > 0) return "";
		str = "";
		break;
	case MUSL_CAT_MESSAGES:
		if (idx > 3) return "";
		str = c_messages;
		break;
	default:
		return "";
	}

	/* the idx-th string of the list */
	for (; idx > 0; idx--) str += strlen(str) + 1;
	return (char *)str;
}

char *nl_langinfo(nl_item item)
{
	int cat = item >> 16;
	int idx = item & 65535;
	const char *str = "UTF-8";

	if (item == CODESET) return  "UTF-8";

	/* _NL_LOCALE_NAME extension */
	if (idx == 65535 && cat < LC_ALL)
		return "C";

	switch (cat) {
	case MUSL_CAT_NUMERIC:
		if (idx > 1) return "";
		str = c_numeric;
		break;
	case MUSL_CAT_TIME:
		if (idx > 0x31) return "";
		str = c_time;
		break;
	case MUSL_CAT_MONETARY:
		if (idx > 0) return "";
		str = "";
		break;
	case MUSL_CAT_MESSAGES:
		if (idx > 3) return "";
		str = c_messages;
		break;
	default:
		return "";
	}

	/* the idx-th string of the list */
	for (; idx > 0; idx--) str += strlen(str) + 1;
	return (char *)str;
}


