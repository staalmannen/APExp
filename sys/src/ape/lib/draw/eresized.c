#include <u.h>
#include <libc.h>
#include <draw.h>
#include <event.h>

/*
 * The default eresized, for a program that does not define its own.  It is
 * alone in this file so that the archive member is left out when one does.
 * A library that draws (xshim, PDCurses) sets _eresizedhook instead.
 */
void
eresized(int new)
{
	if(_eresizedhook != nil)
		(*_eresizedhook)(new);
	else if(new && getwindow(display, Refnone) < 0)
		sysfatal("can't reattach to window: %r");
}
