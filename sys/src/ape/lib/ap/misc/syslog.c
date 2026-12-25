#include <stdio.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include <syslog.h>
#include <errno.h>

static struct {
	const char *ident;
	char hostname[128];
	int option;
	int facility;
	int fd;
	int consfd;
} flags = {
	.fd = -1,
	.consfd = -1,
};

void
openlog(const char *ident, int option, int facility)
{
	char buf[1024];
	int fd;

	closelog();
	if(gethostname(flags.hostname, sizeof(flags.hostname)) < 0)
		return;
	flags.ident = ident;
	flags.option = option;
	flags.facility = facility;
	if(ident){
		snprintf(buf, sizeof(buf), "/sys/log/%s", ident);
		fd = open(buf, O_WRONLY);
		if(fd >= 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) < 0){
			close(fd);
			fd = -1;
		}
		flags.fd = fd;	/* without a file of that name there is stderr yet */
	}
	if(option&LOG_CONS){
		fd = open("/dev/cons", O_WRONLY);
		if(fd < 0){
			return;
		}
		if(fcntl(fd, F_SETFD, FD_CLOEXEC) < 0){
			close(fd);
			return;
		}
		flags.consfd = fd;
	}
}

static int logmask = 0xff;

/* 0 asks and changes nothing */
int
setlogmask(int mask)
{
	int old;

	old = logmask;
	if(mask != 0)
		logmask = mask;
	return old;
}

void
syslog(int priority, const char *format, ...)
{
	char buf[2048], *s, *p, *m, *e;
	time_t t;
	int n, err;
	va_list arg;

	/* syslog => Mar 10 01:45:50 $hostname $prog[$pid]: $msg */
	/* plan9  => $hostname Mar 10 01:45:50 $msg */

	if(!(logmask & LOG_MASK(priority&7)))
		return;

	err = errno;	/* %m, and a caller that looks at it later */
	e = buf + sizeof buf - 1;	/* the newline goes there at the latest */
	/* TODO: lock */
	t = time(NULL);
	s = ctime(&t);
	p = buf + snprintf(buf, sizeof(buf)-1, "%s ", flags.hostname);
	strncpy(p, s+4, 15);
	p += 15;
	*p++ = ' ';
	m = p;
	if(flags.ident)
		p += snprintf(p, e-p, "%.100s", flags.ident);
	if(flags.option&LOG_PID)
		p += snprintf(p, e-p, "[%d]", (int)getpid());
	if(p != m)
		p += snprintf(p, e-p, ": ");
	errno = err;
	va_start(arg, format);
	n = vsnprintf(p, e-p, format, arg);
	va_end(arg);
	if(n > 0)
		p += n < e-p ? n : e-p-1;
	if(p > m && p[-1] == '\n')
		p--;
	*p++ = '\n';
	n = p - buf;
	if(flags.fd >= 0){
		lseek(flags.fd, 0, 2);
		write(flags.fd, buf, n);
	}
	if(flags.consfd >= 0)
		write(flags.consfd, buf, n);
	if(flags.option&LOG_PERROR)
		write(2, m, p-m);
	errno = err;
}

void
closelog(void)
{
	flags.ident = NULL;
	flags.hostname[0] = '\0';
	flags.option = 0;
	flags.facility = 0;
	if(flags.fd >= 0)
		close(flags.fd);
	flags.fd = -1;
	if(flags.consfd >= 0)
		close(flags.consfd);
	flags.consfd = -1;
}
