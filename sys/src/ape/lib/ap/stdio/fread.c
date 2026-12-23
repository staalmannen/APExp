#include "stdio_impl.h"
#include <string.h>

size_t fread(void *restrict p, size_t recl, size_t nrec, FILE *restrict f){
	unsigned char *s = (unsigned char *)p;
	size_t total = recl * nrec;
	size_t bytes = 0, n;

	if (total == 0) return 0;
	_FLOCK(f);

	while (bytes < total) {
		n = f->rend - f->rpos;
		if (n > 0) {
			if (n > total - bytes) n = total - bytes;
			memcpy(s + bytes, f->rpos, n);
			f->rpos += n;
			bytes += n;
			continue;
		}
		if (__toread(f)) break;
		if (total - bytes >= f->buf_size) {
			/* a buffer's worth or more, or no buffer: directly */
			n = f->read(f, s + bytes, total - bytes);
			if (n == 0) break;
			bytes += n;
		} else {
			n = f->read(f, f->buf, f->buf_size);
			if (n == 0) break;
			f->rpos = f->buf;
			f->rend = f->buf + n;
		}
	}

	_FUNLOCK(f);

	return bytes / recl;
}
