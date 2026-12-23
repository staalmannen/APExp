#include "stdio_impl.h"

int fputc(int c, FILE *f)
{
	unsigned char ch = (unsigned char)c;
	_FLOCK(f);

	if (f->wpos != f->wend && ch != f->lbf) {
		*f->wpos++ = ch;
		_FUNLOCK(f);
		return ch;
	}

	c = __overflow(f, ch);
	_FUNLOCK(f);
	return c;
}
