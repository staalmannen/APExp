#include "stdio_impl.h"
#include <wchar.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <stdlib.h>
#include "libc.h"

struct cookie {
	wchar_t **bufp;
	size_t *sizep;
	size_t pos;
	wchar_t *buf;
	size_t len;
	size_t space;
	mbstate_t mbs;
};

struct wms_FILE {
	FILE f;
	struct cookie c;
	unsigned char buf[BUFSIZ];
};

static off_t wms_seek(FILE *f, off_t off, int whence)
{
	ssize_t base;
	struct cookie *c = f->cookie;
	switch (whence) {
	case SEEK_SET: base = 0;       break;
	case SEEK_CUR: base = c->pos;  break;
	case SEEK_END: base = c->len;  break;
	default:
		errno = EINVAL;
		return -1;
	}
	if (off < -base || off > SSIZE_MAX/(ssize_t)sizeof(wchar_t)-base) {
		errno = EINVAL;
		return -1;
	}
	memset(&c->mbs, 0, sizeof c->mbs);
	return c->pos = base+off;
}

/*
 * What comes here is UTF-8, from fputwc() and the wprintf() family, and
 * the buffer can end in the middle of a character: mbs keeps that.
 */
static size_t wms_write(FILE *f, const unsigned char *buf, size_t len)
{
	struct cookie *c = f->cookie;
	size_t len2 = f->wpos - f->wbase;
	size_t i, n;
	wchar_t *newbuf, wc;
	if (len2) {
		f->wpos = f->wbase;
		if (wms_write(f, f->wbase, len2) < len2) return 0;
	}
	if (len + c->pos >= c->space) {
		len2 = 2*c->space+1 | c->pos+len+1;
		if (len2 > SSIZE_MAX/sizeof(wchar_t)) return 0;
		newbuf = realloc(c->buf, len2*sizeof(wchar_t));
		if (!newbuf) return 0;
		*c->bufp = c->buf = newbuf;
		memset(c->buf + c->space, 0, (len2 - c->space)*sizeof(wchar_t));
		c->space = len2;
	}
	for (i = 0; i < len; i += n) {
		n = mbrtowc(&wc, (const char *)buf+i, len-i, &c->mbs);
		if (n == (size_t)-2) break;	/* the rest comes next time */
		if (n == (size_t)-1) return 0;
		if (n == 0) n = 1;		/* L'\0' */
		c->buf[c->pos++] = wc;
	}
	if (c->pos >= c->len) c->len = c->pos;
	*c->sizep = c->pos;
	return len;
}

static int wms_close(FILE *f)
{
	return 0;
}

FILE *open_wmemstream(wchar_t **bufp, size_t *sizep)
{
	struct wms_FILE *f;
	wchar_t *buf;

	if (!(f=malloc(sizeof *f))) return 0;
	if (!(buf=malloc(sizeof *buf))) {
		free(f);
		return 0;
	}
	memset(&f->f, 0, sizeof f->f);
	memset(&f->c, 0, sizeof f->c);
	f->f.cookie = &f->c;

	f->c.bufp = bufp;
	f->c.sizep = sizep;
	f->c.pos = f->c.len = f->c.space = *sizep = 0;
	f->c.buf = *bufp = buf;
	*buf = 0;

	f->f.flags = F_NORD;
	f->f.fd = -1;
	f->f.buf = f->buf;
	f->f.buf_size = sizeof f->buf;
	f->f.lbf = EOF;
	f->f.write = wms_write;
	f->f.seek = wms_seek;
	f->f.close = wms_close;
	f->f.mode = -1;

	return &f->f;
}
