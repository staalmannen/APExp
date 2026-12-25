#include "lib.h"
#include "sys9.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include "dir.h"

/*
 * For chown and fchown; not in chown.c, for a program may have its own chown.
 * Leave in d only what has to change, and say whether anything does. -1 means
 * "as it is", though Plan 9 has a user -1, adm: chgrp gave files away to it.
 */
int
_chowndir(Dir *d, Dir *old, uid_t owner, gid_t group)
{
	int num, n;
	char *name;

	_nulldir(d);
	n = 0;
	if(owner != (uid_t)-1){
		num = owner;
		name = nil;
		if(!_getpw(&num, &name, 0)){
			errno = EINVAL;
			return -1;
		}
		if(strcmp(name, old->uid) != 0){
			d->uid = name;
			n++;
		}
	}
	if(group != (gid_t)-1){
		num = group;
		name = nil;
		if(!_getpw(&num, &name, 0)){
			errno = EINVAL;
			return -1;
		}
		if(strcmp(name, old->gid) != 0){
			d->gid = name;
			n++;
		}
	}
	return n;
}
