#include <string.h>
#include <strings.h>

int
strcasecmp_l(const char *a, const char *b, locale_t l)
{
	(void)l;
	return strcasecmp((char*)a, (char*)b);
}

int
strncasecmp_l(const char *a, const char *b, size_t n, locale_t l)
{
	(void)l;
	if(n > 0x7fffffff)
		n = 0x7fffffff;		/* it takes an int */
	return strncasecmp((char*)a, (char*)b, n);
}

char *
strerror_l(int e, locale_t l)
{
	(void)l;
	return strerror(e);
}
