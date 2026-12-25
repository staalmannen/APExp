#include <stdio.h>
#include <stdarg.h>

int
vscanf(const char *fmt, va_list args)
{
	return vfscanf(stdin, fmt, args);
}
