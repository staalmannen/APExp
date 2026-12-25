#include <unistd.h>
#include <errno.h>

/* isatty() knows no terminal but the console */
char *
ttyname(int fd)
{
	if(!isatty(fd))
		return 0;	/* and errno is set */
	return "/dev/cons";
}
