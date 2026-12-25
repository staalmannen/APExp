#include "stdio_impl.h"
#include <string.h>

int
vsscanf(const char *s, const char *fmt, va_list args)
{
	int n;
	FILE *f;

	f = fmemopen((char *)s, strlen(s), "r");
	if(!f)
		return EOF;
	n = vfscanf(f, fmt, args);
	fclose(f);
	return n;
}
