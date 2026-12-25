#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int
usable(const char *d)
{
	struct stat st;

	return d != NULL && *d && stat(d, &st) == 0 && S_ISDIR(st.st_mode)
		&& access(d, W_OK) == 0;
}

/* $TMPDIR, dir or /tmp, the first of them that is there; 5 bytes of pfx */
char *
tempnam(const char *dir, const char *pfx)
{
	char *s;
	const char *d;
	size_t n;

	d = getenv("TMPDIR");
	if(!usable(d))
		d = usable(dir)? dir: P_tmpdir;
	if(pfx == NULL)
		pfx = "file";
	n = strlen(d) + 1 + 5 + 6 + 1;
	s = malloc(n);
	if(s == NULL)
		return NULL;
	snprintf(s, n, "%s/%.5sXXXXXX", d, pfx);
	if(*mktemp(s) == 0){
		free(s);
		return NULL;
	}
	return s;
}
