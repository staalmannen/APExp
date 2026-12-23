#include "stdio_impl.h"
#include <stdlib.h>

/*
 * f->buf always has UNGET bytes before it, for ungetc.  They come out of a
 * buffer of the caller's, as in musl; one too small for that is not used.
 */
int setvbuf(FILE *f, char *buf, int mode, size_t size){
	_FLOCK(f);

	fflush(f);
	f->rpos = f->rend = 0;
	f->wpos = f->wbase = f->wend = 0;

	if (mode == _IONBF) {
		f->buf_size = 0;
		f->lbf = EOF;
		_FUNLOCK(f);
		return 0;
	}

	if (size == 0 && f->buf_size == 0) {
		buf = NULL;
		size = BUFSIZ;
	}
	if (size != 0) {
		int mine = buf == NULL || size <= UNGET;

		if (mine) {
			buf = malloc(size + UNGET);
			if (!buf) {
				_FUNLOCK(f);
				return -1;
			}
		} else
			size -= UNGET;
		if (f->flags & F_SVB) free(f->buf - UNGET);
		f->flags = mine ? f->flags | F_SVB : f->flags & ~F_SVB;
		f->buf = (unsigned char *)buf + UNGET;
		f->buf_size = size;
	}
	f->lbf = mode == _IOLBF ? '\n' : EOF;

	_FUNLOCK(f);
	return 0;
}
