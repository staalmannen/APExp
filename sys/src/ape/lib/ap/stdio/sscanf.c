#include <stdio.h>
#include <stdarg.h>

int
sscanf(const char *s, const char *fmt, ...)
{
	int n;
	va_list args;

	va_start(args, fmt);
	n = vsscanf(s, fmt, args);
	va_end(args);
	return n;
}
