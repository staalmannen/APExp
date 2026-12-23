#include "stdio_impl.h"
#include <string.h>

/* as musl's: into the buffer if it fits, and out as far as the last newline
 * of a line buffered stream */
size_t __fwritex(const unsigned char *restrict s, size_t l, FILE *restrict f)
{
	size_t i = 0, n;

	if (!f->wend && __towrite(f)) return 0;

	if (l > (size_t)(f->wend - f->wpos)) return f->write(f, s, l);

	if (f->lbf >= 0) {
		for (i = l; i && s[i-1] != f->lbf; i--);
		if (i) {
			n = f->write(f, s, i);
			if (n < i) return n;
			s += i;
			l -= i;
		}
	}

	memcpy(f->wpos, s, l);
	f->wpos += l;
	return l+i;
}
