/*
 * escape-test.c: '\e' is ESC, as gcc, clang and tcc have it.
 *
 *	pcc -o escape-test escape-test.c && ./escape-test
 *
 * kencc took it for the letter e and said nothing.  php measures a string with
 * c == '\e' and fills it with another test, so every e in an argument of a stack
 * trace made the string one byte too long: 'Undefined varia<junk>...'.
 */
#include <stdio.h>
#include <string.h>

static int fails;
static void check(const char *w, int ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", w); if (!ok) fails++; }

int main(void)
{
	static const char s[] = "\e[0m";
	int c = 'e', n = 0;

	check("'\\e' is 27", '\e' == 27);
	check("\"\\e[0m\" has 4 characters", sizeof s == 5 && s[0] == 27 && s[1] == '[');
	switch (c) {
	case '\e': n = 1; break;
	case 'e': n = 2; break;
	}
	check("a switch with '\\e' and 'e'", n == 2);
	check("the others", '\a' == 7 && '\b' == 8 && '\t' == 9 && '\n' == 10 &&
		'\v' == 11 && '\f' == 12 && '\r' == 13 && '\x1b' == 27 && '\033' == 27);
#if '\e' == 27
	check("in #if", 1);
#else
	check("in #if", 0);
#endif
	printf("escape-test: %d failure(s)\n", fails);
	return fails;
}
