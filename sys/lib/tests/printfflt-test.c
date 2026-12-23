/*
 * printfflt-test.c -- %a, and infinity and NaN.
 *
 * WHERE IT CAME FROM.  printf had no %a, so it printed "a" and left its
 * argument for the next conversion to trip over, and infinity came out
 * as "Infinity", which strtod() reads but no program that compares with
 * "inf" expects.
 *
 * %a was compared with glibc over 3 million random values and formats;
 * these are the shapes that can go wrong.
 *
 *	pcc -o printfflt-test printfflt-test.c && ./printfflt-test
 *	gcc -DHOST -o t printfflt-test.c && ./t
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <wchar.h>

#ifndef HOST
extern int _printfmark(void);
#endif

static int fail;

static void
is(const char *want, const char *fmt, double d)
{
	char buf[100];
	int n;

	n = snprintf(buf, sizeof buf, fmt, d);
	if(strcmp(buf, want) != 0 || n != (int)strlen(want)) {
		printf("FAIL  %s: \"%s\", not \"%s\"\n", fmt, buf, want);
		fail++;
	} else
		printf("PASS  %s: \"%s\"\n", fmt, buf);
}

int
main(void)
{
	static const double back[] = { 0.1, 1e300, 1e-300, 4.9e-324, 3.14159, -7 };
	double inf = HUGE_VAL, nan = strtod("nan", NULL), d;
	char buf[100];
	wchar_t w[40];
	int i, n = 0;

#ifndef HOST
	printf("_printfmark %d\n", _printfmark());
	if(_printfmark() < 3)
		return 99;
#endif
	is("0x1p+0", "%a", 1);
	is("0x1.8p+1", "%a", 3);
	is("0X1.999999999999AP-4", "%A", 0.1);
	is("0x0p+0", "%a", 0);
	is("-0x0p+0", "%a", -0.0);
	is("0x1.00p+0", "%.2a", 1);
	is("0x2p+0", "%.0a", 1.99);
	is("0x1.ap-4", "%.1a", 0.1);
	is("0x1.8000000000000000p+0", "%.16a", 1.5);
	is("0x0.0000000000001p-1022", "%a", 4.9406564584124654e-324);
	is("0x1.fffffffffffffp+1023", "%a", 1.7976931348623157e308);
	is("0x00001p+0", "%010a", 1);
	is("    0x1p+0", "%10a", 1);
	is("0x1p+0    ", "%-10a", 1);
	is("+0x1.p+0", "%+#a", 1);
	is("inf", "%f", inf);
	is("-inf", "%g", -inf);
	is("INF", "%F", inf);
	is("INF", "%E", inf);
	is("INF", "%G", inf);
	is("inf", "%a", inf);
	is("INF", "%A", inf);
	is("     inf", "%08f", inf);
	is("inf     ", "%-8.3e", inf);
	is("+inf", "%+#g", inf);

	sprintf(buf, "%f %F", fabs(nan), fabs(nan));
	if(strcmp(buf, "nan NAN") != 0) {
		printf("FAIL  a NaN: \"%s\"\n", buf);
		fail++;
	}
	/* the argument is taken */
	sprintf(buf, "%a %d", 2.0, 42);
	if(strcmp(buf, "0x1p+1 42") != 0) {
		printf("FAIL  what follows %%a: \"%s\"\n", buf);
		fail++;
	}
	for(i = 0; i < (int)(sizeof back/sizeof back[0]); i++) {
		sprintf(buf, "%a", back[i]);
		d = strtod(buf, NULL);
		if(d != back[i]) {
			printf("FAIL  strtod(\"%s\")\n", buf);
			fail++;
		}
	}
	/* and scanf reads them */
	{
		float f = 0;
		double g = 0, h = 0;

		i = sscanf("0x1.8p+1 -inf nan 7", "%lf %f %la %d", &g, &f, &h, &n);
		if(i != 4 || g != 3 || f != -HUGE_VAL || h == h || n != 7) {
			printf("FAIL  sscanf: %d, %g %g %g %d\n", i, g, f, h, n);
			fail++;
		}
		i = sscanf("infin 1", "%lf", &g);
		if(i != 0) {
			printf("FAIL  sscanf(\"infin\"): %d\n", i);
			fail++;
		}
	}
	if(strtod(" \n-Infinity", NULL) != -HUGE_VAL || strtod("nan", NULL) == strtod("nan", NULL)) {
		printf("FAIL  strtod of an infinity or a NaN\n");
		fail++;
	}
	swprintf(w, 40, L"%a %f", 0.5, inf);
	if(wcscmp(w, L"0x1p-1 inf") != 0) {
		printf("FAIL  swprintf: \"%ls\"\n", w);
		fail++;
	}
	printf("%d failure(s)\n", fail);
	return fail;
}
