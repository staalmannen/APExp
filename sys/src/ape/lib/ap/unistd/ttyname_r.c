#include <unistd.h>
#include <string.h>
#include <errno.h>

int
ttyname_r(int fd, char *buf, size_t n)
{
	char *s;

	s = ttyname(fd);
	if(s == NULL)
		return errno;
	if(strlen(s) >= n)
		return ERANGE;
	strcpy(buf, s);
	return 0;
}
