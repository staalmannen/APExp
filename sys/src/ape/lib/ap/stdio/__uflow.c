#include "stdio_impl.h"

/* This function assumes it will never be called if there is already
 * data buffered for reading. */

int __uflow(FILE *f)
{
	unsigned char c;
	size_t n;

	if (__toread(f)) return EOF;
	if (f->buf_size == 0)
		return f->read(f, &c, 1)==1 ? c : EOF;
	/* on failure rpos == rend == the end of buf, where ungetc has room */
	n = f->read(f, f->buf, f->buf_size);
	if (n == 0) return EOF;
	f->rpos = f->buf;
	f->rend = f->buf + n;
	return *f->rpos++;
}
