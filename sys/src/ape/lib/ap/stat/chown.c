#include "lib.h"
#include "sys9.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include "dir.h"

extern int _chowndir(Dir*, Dir*, uid_t, gid_t);

int
chown(const char *path, uid_t owner, gid_t group)
{
	Dir d, *old;
	int n;

	if((old = _dirstat(path)) == nil){
		_syserrno();
		return -1;
	}
	n = _chowndir(&d, old, owner, group);
	free(old);
	if(n > 0 && _dirwstat(path, &d) < 0){
		_syserrno();
		return -1;
	}
	return n < 0? -1: 0;
}
