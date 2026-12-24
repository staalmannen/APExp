#include <stdlib.h>
#include <string.h>

extern	char **environ;

/*
 * `environ' may be realloc()ed only if it is an array made here. POSIX
 * lets a program assign it, and `env -i' points it at a static array of
 * one NULL: realloc() of that aborted in malloc, on every
 * `env -i NAME=value command'. clearenv() leaves it NULL.
 */
int
putenv(const char *str)
{
	static char **ours;
	char *s1, *s2, **e;
	int n;

	n = 0;
	if(environ != 0)
	for(; s2 = environ[n]; n++)
		for(s1 = (char *)str; *s1 == *s2; s1++, s2++)
			if(*s1 == '\0' || *s1 == '='){
				environ[n] = (char*)str;
				return 0;
			}
	if(ours != 0 && environ == ours)
		e = realloc(ours, (n+2) * sizeof(char*));
	else {
		e = malloc((n+2) * sizeof(char*));
		if(e != 0 && n > 0)
			memcpy(e, environ, n * sizeof(char*));
	}
	if(e == 0)
		return -1;
	environ = ours = e;
	e[n++] = (char*)str;
	e[n] = 0;
	return 0;
}
