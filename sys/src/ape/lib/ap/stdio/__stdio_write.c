#include "stdio_impl.h"
#include <unistd.h>
#include <errno.h>

static int writeall(FILE *f, const unsigned char *p, size_t n)
{
	ssize_t m;

	for (; n > 0; p += m, n -= m)
		if ((m = write(f->fd, p, n)) <= 0) {
			f->flags |= F_ERR;
			return -1;
		}
	return 0;
}

/* what is in the buffer, and then buf */
size_t __stdio_write(FILE *f, const unsigned char *buf, size_t len)
{
	size_t n = f->wpos - f->wbase;

	if ((n > 0 && writeall(f, f->wbase, n) < 0) ||
	    (len > 0 && writeall(f, buf, len) < 0)) {
		f->wpos = f->wbase = f->wend = f->buf;
		return 0;
	}
	f->wpos = f->wbase = f->buf;
	f->wend = f->buf + f->buf_size;
	return len;
}
