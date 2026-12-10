#include <stdlib.h>
#include <wchar.h>

/*
 * wcsrtombs takes the ADDRESS of the source pointer, which it advances
 * (and sets to NULL at the terminator).  This used to pass `ws` itself
 * cast to `const wchar_t **`, so the first eight bytes of the string --
 * two wide characters -- were dereferenced as a pointer: every call with
 * a non-NULL destination faulted.  Motif's XmTextField takes this path
 * under a UTF-8 locale: `fault read addr=0x7900000000` in xmdemo.
 */
int _wcstombsmark;	/* sys/lib/tests/wcstombs-test.c links against this */

size_t wcstombs(char *restrict s, const wchar_t *restrict ws, size_t n)
{
	const wchar_t *p = ws;

	return wcsrtombs(s, &p, n, 0);
}
