#include <sys/types.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/*
 * The groups of /adm/users that this user is in; the user's own is one of
 * them. Not with getgrent(), which the caller may be using.
 */
int
getgroups(int size, gid_t *list)
{
	FILE *f;
	char *user, *line, *name, *p, *e;
	size_t cap;
	int n, in;

	if(size < 0){
		errno = EINVAL;
		return -1;
	}
	user = getlogin();
	f = fopen("/adm/users", "r");
	n = 0;
	line = NULL;
	cap = 0;
	while(f != NULL && user != NULL && getline(&line, &cap, f) > 0){
		line[strcspn(line, "\r\n")] = 0;
		if((name = strchr(line, ':')) == NULL)
			continue;
		*name++ = 0;
		if((p = strchr(name, ':')) == NULL)
			continue;
		*p++ = 0;
		in = strcmp(name, user) == 0;
		p = strchr(p, ':');	/* after the leader */
		while(!in && p != NULL){
			e = strpbrk(++p, ",:");
			if(e == NULL)
				e = p + strlen(p);
			in = e - p == strlen(user) && strncmp(p, user, e - p) == 0;
			p = *e == ','? e: NULL;
		}
		if(!in)
			continue;
		if(size > 0){
			if(n >= size){
				n = -1;
				break;
			}
			list[n] = atoi(line);
		}
		n++;
	}
	free(line);
	if(f != NULL)
		fclose(f);
	if(n < 0){
		errno = EINVAL;
		return -1;
	}
	if(n == 0){
		if(size > 0)
			list[0] = getgid();
		n = 1;
	}
	return n;
}
