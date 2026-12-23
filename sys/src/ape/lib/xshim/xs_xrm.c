/*
 * Glue for the resource manager imported from libX11 (sys/src/external/x11).
 *
 * Xrm.c asks the locale layer for its parsing methods through
 * _XrmInitParseInfo, and uses its own built-in single-byte methods when that
 * returns NULL.  libX11's locale layer is not imported, so the answer is always
 * NULL: resource files are parsed byte by byte, in the C locale.
 */
#include <stddef.h>

void*
_XrmInitParseInfo(void **state)
{
	(void)state;
	return NULL;
}
