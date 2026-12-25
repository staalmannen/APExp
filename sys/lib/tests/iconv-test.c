/*
 * iconv-test.c -- iconv() between UTF-8 and other character sets.
 *
 * musl's iconv() switches to its UTF-8 locale through a pointer; the port kept
 * the pointer and lost what it points at, so iconv() stored through whatever
 * was on the stack.  php died of it on a windows-1251 XML document, and
 * nothing here had ever called iconv() for more than UTF-8.
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <iconv.h>

static int failures;

static void
ok(const char *what, int good)
{
	printf("%s: %s\n", good ? "PASS" : "FAIL", what);
	if(!good)
		failures++;
}

/* the converted length, or -errno; *left is what was not read */
static int
conv(const char *to, const char *from, const char *in, size_t n, char *out, size_t size, size_t *left)
{
	iconv_t cd;
	char buf[64], *i, *o;
	size_t r;
	int e;

	if((cd = iconv_open(to, from)) == (iconv_t)-1)
		return -1000;
	memcpy(buf, in, n);
	i = buf;
	o = out;
	*left = n;
	errno = 0;
	r = iconv(cd, &i, left, &o, &size);
	e = errno;
	iconv_close(cd);
	return r == (size_t)-1 ? -e : (int)(o - out);
}

static struct {
	const char *set, *text, *utf8;
} t[] = {
	{"windows-1251", "\317\360\350\342\345\362", "\320\237\321\200\320\270\320\262\320\265\321\202"},
	{"KOI8-R", "\360\322\311\327\305\324", "\320\237\321\200\320\270\320\262\320\265\321\202"},
	{"ISO-8859-1", "sm\366rg\345s", "sm\303\266rg\303\245s"},
	{"ISO-8859-15", "\244", "\342\202\254"},
	{"EUC-JP", "\306\374\313\334", "\346\227\245\346\234\254"},
	{"SHIFT_JIS", "\223\372\226\173", "\346\227\245\346\234\254"},
	{"UTF-16BE", "\330\75\336\0", "\360\237\230\200"},
	{0}
};

int
main(void)
{
	char out[64], what[80];
	size_t left, n;
	int i, r;

	for(i = 0; t[i].set; i++){
		n = strcmp(t[i].set, "UTF-16BE") == 0 ? 4 : strlen(t[i].text);
		r = conv("UTF-8", t[i].set, t[i].text, n, out, sizeof out, &left);
		sprintf(what, "from %s", t[i].set);
		ok(what, r == (int)strlen(t[i].utf8) && memcmp(out, t[i].utf8, r) == 0);
		r = conv(t[i].set, "UTF-8", t[i].utf8, strlen(t[i].utf8), out, sizeof out, &left);
		sprintf(what, "to %s", t[i].set);
		ok(what, r == (int)n && memcmp(out, t[i].text, n) == 0);
	}
	ok("\\300\\200 is not UTF-8", conv("UTF-16BE", "UTF-8", "a\300\200", 3, out, sizeof out, &left) == -EILSEQ && left == 2);
	ok("nor is a surrogate", conv("UTF-16BE", "UTF-8", "a\355\240\200", 4, out, sizeof out, &left) == -EILSEQ && left == 3);
	ok("half a character is EINVAL", conv("UTF-16BE", "UTF-8", "a\342\202", 3, out, sizeof out, &left) == -EINVAL && left == 2);
	ok("no room is E2BIG", conv("UTF-8", "windows-1251", "\317\360", 2, out, 3, &left) == -E2BIG && left == 1);
	ok("an unknown set", conv("UTF-8", "no-such-set", "a", 1, out, sizeof out, &left) == -1000);
	printf("%d failure(s)\n", failures);
	return failures;
}
