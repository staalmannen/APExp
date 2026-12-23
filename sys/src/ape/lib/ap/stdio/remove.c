/*
 * pANS stdio -- remove
 *
 * POSIX: unlink() for a file, rmdir() for a directory.
 */
#include "iolib.h"
#include <errno.h>

int remove(const char *f){
	if(unlink((char *)f) == 0)
		return 0;
	if(errno == EISDIR)
		return rmdir(f);
	return -1;
}
