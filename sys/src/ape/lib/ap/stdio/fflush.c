#include "stdio_impl.h"
#include <sys/stat.h>
#include <errno.h>

/*
 * What a stream has read ahead goes back to the file, for whoever reads on
 * at its offset.  Only a file with a length: Plan 9 lets one seek on a
 * connection and on the console, where this would lose the data.
 */
void __stdio_unread(FILE *f)
{
	struct stat st;
	int e;

	if (f->rpos == f->rend || f->seek != __stdio_seek || f->fd < 0)
		return;
	e = errno;
	if (fstat(f->fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0)
		f->seek(f, f->rpos - f->rend, SEEK_CUR);
	errno = e;
}

int fflush(FILE *f){
	if(f==NULL){
		int error = 0;
		/* Flush stdout and stderr (static files, not in OFL list) */
		FILE *sfiles[] = { stdout, stderr, NULL };
		for (int i = 0; sfiles[i]; i++) {
			FILE *sf = sfiles[i];
			if (sf->wpos > sf->wbase) {
				sf->write(sf, 0, 0);
				if (sf->flags & F_ERR) error = EOF;
			}
		}
		/* Flush all dynamically opened files via OFL list */
		FILE **flp = __ofl_lock();
		for (FILE *g = *flp; g; g = g->next) {
			if (g->wpos > g->wbase) {
				g->write(g, 0, 0);
				if (g->flags & F_ERR) error = EOF;
			}
		}
		__ofl_unlock();
		return error;
	}

	_FLOCK(f);

	if (f->wpos > f->wbase) {
		/* Flush-signal: write function flushes pending wbase..wpos internally */
		f->write(f, 0, 0);
		if (f->flags & F_ERR) {
			_FUNLOCK(f);
			return EOF;
		}
	}

	__stdio_unread(f);

	_FUNLOCK(f);
	return 0;
}

