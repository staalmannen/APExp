#include	<stdio.h>
#include	<unistd.h>
#include	<limits.h>
#include	<time.h>
#include	<errno.h>
#include	<sys/limits.h>
#include	<fcntl.h>
#include	<stdlib.h>
#include	<string.h>

#define	PAGE	4096

/* /dev/sysstat has a line for each processor; termrc makes $NPROC of it */
static long
nproc(void)
{
	char buf[1024], *p;
	int fd, i, n, lines;

	lines = 0;
	fd = open("/dev/sysstat", O_RDONLY);
	if(fd >= 0){
		while((n = read(fd, buf, sizeof buf)) > 0)
			for(i = 0; i < n; i++)
				if(buf[i] == '\n')
					lines++;
		close(fd);
	}
	if(lines == 0 && (p = getenv("NPROC")) != NULL)
		lines = atoi(p);
	return lines > 0? lines: 1;
}

/* /dev/swap: "n memory", in bytes, and "used/all user", in pages */
static long
pages(int avail)
{
	char buf[1024], *p;
	int fd, n;
	long used;

	fd = open("/dev/swap", O_RDONLY);
	if(fd < 0)
		return -1;
	n = read(fd, buf, sizeof buf - 1);
	close(fd);
	if(n <= 0)
		return -1;
	buf[n] = '\0';
	if(!avail)
		return strstr(buf, " memory") != NULL? strtoull(buf, NULL, 10) / PAGE: -1;
	p = strstr(buf, " user");
	if(p == NULL)
		return -1;
	while(p > buf && p[-1] != '\n')
		p--;
	used = strtol(p, &p, 10);
	return *p == '/'? strtol(p+1, NULL, 10) - used: -1;
}

long
sysconf(int name)
{
	switch(name)
	{
	case _SC_ARG_MAX:
		return ARG_MAX;
	case _SC_CHILD_MAX:
		return CHILD_MAX;
	case _SC_CLK_TCK:
		return CLOCKS_PER_SEC;
	case _SC_NGROUPS_MAX:
		return NGROUPS_MAX;
	case _SC_OPEN_MAX:
		return OPEN_MAX;
	case _SC_JOB_CONTROL:
#ifdef	_POSIX_JOB_CONTROL
		return _POSIX_JOB_CONTROL;
#else
		return -1;
#endif
	case _SC_SAVED_IDS:
#ifdef	_POSIX_SAVED_IDS
		return _POSIX_SAVED_IDS;
#else
		return -1;
#endif
	case _SC_VERSION:
		return _POSIX_VERSION;
	case _SC_LOGIN_NAME_MAX:
		return L_cuserid;
	case _SC_PAGESIZE:
		return PAGE;
	case _SC_STREAM_MAX:
		return FOPEN_MAX;
	case _SC_TZNAME_MAX:
		return TZNAME_MAX;
	case _SC_NPROCESSORS_CONF:
	case _SC_NPROCESSORS_ONLN:
		return nproc();
	case _SC_PHYS_PAGES:
		return pages(0);
	case _SC_AVPHYS_PAGES:
		return pages(1);
	}
	errno = EINVAL;
	return -1;
}
