#include "stdio_impl.h"
#include <unistd.h>
#include <errno.h>
#include <string.h>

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

/*
 * What is in the buffer, and then buf.  In one write() if there is room, as
 * musl does with writev(): a line of a line-buffered FILE was its text and,
 * separately, its newline, and with O_APPEND or on a pipe another process's
 * line got in between.
 */
size_t __stdio_write(FILE *f, const unsigned char *buf, size_t len)
{
	size_t n = f->wpos - f->wbase;
	size_t rest = len;

	if (n > 0 && len > 0 && len <= f->wend - f->wpos) {
		memcpy(f->wpos, buf, len);
		n += len;
		rest = 0;
	}
	if ((n > 0 && writeall(f, f->wbase, n) < 0) ||
	    (rest > 0 && writeall(f, buf, rest) < 0)) {
		f->wpos = f->wbase = f->wend = f->buf;
		return 0;
	}
	f->wpos = f->wbase = f->buf;
	f->wend = f->buf + f->buf_size;
	return len;
}
