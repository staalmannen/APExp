#include "lib.h"
#include "sys9.h"
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include "dir.h"

extern int _chowndir(Dir*, Dir*, uid_t, gid_t);

/* a stub no more; the name stays, or libap.a would keep the old object */
int
fchown(int fd, uid_t uid, gid_t gid)
{
	Dir d, *old;
	int n;

	if((old = _dirfstat(fd)) == nil){
		_syserrno();
		return -1;
	}
	n = _chowndir(&d, old, uid, gid);
	free(old);
	if(n > 0 && _dirfwstat(fd, &d) < 0){
		_syserrno();
		return -1;
	}
	return n < 0? -1: 0;
}
