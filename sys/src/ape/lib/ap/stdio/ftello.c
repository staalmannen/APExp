#include "stdio_impl.h"
#include <errno.h>
#include <unistd.h>

off_t ftello(FILE *f){
	off_t pos;

	_FLOCK(f);

	if (!f->seek) {
		errno = ESPIPE;
		pos = -1;
	} else if (f->seek == __stdio_seek)
		pos = lseek(f->fd, 0, SEEK_CUR);	/* keeps the buffers */
	else
		pos = f->seek(f, 0, SEEK_CUR);
	if (pos >= 0) {
		/* Adjust for buffered data */
		pos -= f->rend - f->rpos;
		pos += f->wpos - f->wbase;
	}

	_FUNLOCK(f);
	return pos;
}
