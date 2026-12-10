/*
 * wcstombs-test: wcstombs() with a destination buffer.
 *
 * libap's wcstombs passed the wide string ITSELF where wcsrtombs wants
 * the address of a pointer to it, so the first two wide characters were
 * dereferenced as a pointer and every call with a non-NULL destination
 * faulted.  Nothing in the tree called it until Motif's XmTextField did,
 * under apexp-sh's UTF-8 locale: xmdemo died with
 * `fault read addr=0x7900000000` in wcsrtombs.c:19.
 * The length query (NULL destination) faulted too, since wcsrtombs reads
 * `*ws` on that path as well -- so against the old library this prints
 * `starting` and dies, which is why `starting` is printed first.
 * Control, on the host: the pre-fix wcstombs.c compiled with gcc beside
 * glibc's wcsrtombs SEGFAULTS in section 0; the current one gives 0.
 * Checked against glibc first:
 *	gcc -DHOSTCHECK -o w wcstombs-test.c && ./w
 * On APExp:
 *	pcc -o wcstombs-test wcstombs-test.c && ./wcstombs-test
 * Prints PASS/FAIL per case; exit status is the failure count.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <wchar.h>

#ifndef HOSTCHECK
extern int _wcstombsmark;	/* link fails against a libap predating the fix */
#endif

static int fails;

static void
check(const char *name, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	if(!ok)
		fails++;
}

int
main(void)
{
	/* "xy" + U+00E9 + U+20AC: 2 + 2 + 3 = 7 bytes in UTF-8 */
	static const wchar_t w[] = { 'x', 'y', 0xE9, 0x20AC, 0 };
	static const wchar_t ascii[] = { 'h', 'e', 'l', 'l', 'o', 0 };
	char buf[32];
	size_t r;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("wcstombs-test: starting\n");
#ifndef HOSTCHECK
	_wcstombsmark = 1;
#endif
	if(setlocale(LC_ALL, "C.UTF-8") == NULL)
		setlocale(LC_ALL, "en_US.UTF-8");

	/* 0: the length query */
	check("0 length query, NULL destination", wcstombs(NULL, w, 0) == 7);

	/* 1: plain ASCII into a big buffer */
	memset(buf, 'Z', sizeof buf);
	r = wcstombs(buf, ascii, sizeof buf);
	check("1 ascii returns 5", r == 5);
	check("1 ascii bytes and terminator", memcmp(buf, "hello", 6) == 0);

	/* 2: multibyte into a big buffer */
	memset(buf, 'Z', sizeof buf);
	r = wcstombs(buf, w, sizeof buf);
	check("2 utf-8 returns 7", r == 7);
	check("2 utf-8 bytes", memcmp(buf, "xy\xc3\xa9\xe2\x82\xac", 8) == 0);

	/* 3: exactly-sized buffer: no terminator written, count returned */
	memset(buf, 'Z', sizeof buf);
	r = wcstombs(buf, w, 7);
	check("3 n == length returns 7", r == 7);
	check("3 no terminator past n", buf[7] == 'Z');

	/* 4: a character that does not fit is not split */
	memset(buf, 'Z', sizeof buf);
	r = wcstombs(buf, w, 6);
	check("4 partial stops before the euro", r == 4);
	check("4 byte after stop untouched", buf[4] == 'Z');

	/* 5: the source must not be modified (it is const) */
	check("5 source intact", w[0] == 'x' && w[1] == 'y' && w[4] == 0);

	printf("wcstombs-test: %d failure(s)\n", fails);
	return fails;
}
