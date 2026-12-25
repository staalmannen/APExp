#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

/* kencc warns about a parameter a cast does not use; a test does use it */
#define UNUSED(x)	if(x){}else{}

/*
 * The parts of Xlib that have nothing to act on in one process with no
 * server: errors, synchronisation, internal connections, grabs,
 * locales and font sets.  Each answers what a server with nothing else
 * connected would answer, and none answers failure for a request that,
 * here, has nothing to do.  Only the standard headers are included, so the
 * names never meet libdraw's.
 */

/* a pointer grab's cursor shows until the grab ends (xs_cursor.c) */
extern void	xs_cursor_grab(XID c);

static XErrorHandler	errorhandler;

extern void	*xs_xdisplay(void);

/* the handler is kept and returned as X does, so a client that installs and
 * restores one sees its own -- and xs_xerror calls it */
XErrorHandler
XSetErrorHandler(XErrorHandler h)
{
	XErrorHandler old;

	old = errorhandler;
	errorhandler = h;
	return old;
}

/* kept and returned like the one above, and never called: there is no
 * connection to a server here that could be lost */
static XIOErrorHandler	ioerrorhandler;

XIOErrorHandler
XSetIOErrorHandler(XIOErrorHandler h)
{
	XIOErrorHandler old;

	old = ioerrorhandler;
	ioerrorhandler = h;
	return old;
}

/*
 * A protocol error, reported as X reports one: to the installed handler, with
 * the serial of the request that failed -- counted, as xs_serial counts, so a
 * handler set up just before the request (Tk_CreateErrorHandler's range opens
 * at NextRequest) finds the error inside it.  With no handler installed it is
 * dropped: X's default handler would print it and EXIT, which no request
 * here is worth.  Few requests raise one yet (see their callers); the first
 * was a property change on a window that does not exist, which is how Tk's
 * send learns that an application in its registry is gone -- it writes to
 * the comm window it has on record and waits for the BadWindow.  Answering
 * nothing, it waited out the timeout instead and said `target application
 * died' for an application that was never there.
 */
void
xs_xerror(int code, int major, unsigned long resource)
{
	Display *d;
	XErrorEvent e;

	d = xs_xdisplay();
	if(errorhandler == NULL || d == NULL)
		return;
	memset(&e, 0, sizeof e);
	e.type = 0;
	e.display = d;
	e.resourceid = resource;
	e.serial = ++((struct _XDisplay*)d)->request;
	e.error_code = code;
	e.request_code = major;
	(*errorhandler)(d, &e);
}

/* every request is already synchronous */
int
(*XSynchronize(Display *dpy, Bool onoff))(Display*)
{
	UNUSED(dpy);
	UNUSED(onoff);
	return NULL;
}

/* there are no internal connections to watch */
Status
XAddConnectionWatch(Display *dpy, XConnectionWatchProc proc, XPointer data)
{
	UNUSED(dpy);
	UNUSED(proc);
	UNUSED(data);
	return 1;
}

void
XProcessInternalConnection(Display *dpy, int fd)
{
	UNUSED(dpy);
	UNUSED(fd);
}

/*
 * Grabs: this process has the only windows in its rio window, and rio
 * already delivers all its input to it, so every grab succeeds at once.
 */
int
XGrabPointer(Display *dpy, Window w, Bool owner, unsigned int mask, int pmode,
	int kmode, Window confine, Cursor cursor, Time time)
{
	UNUSED(dpy); UNUSED(w); UNUSED(owner); UNUSED(mask); UNUSED(pmode);
	UNUSED(kmode); UNUSED(confine); UNUSED(time);
	xs_cursor_grab(cursor);
	return GrabSuccess;
}

int
XUngrabPointer(Display *dpy, Time time)
{
	UNUSED(dpy);
	UNUSED(time);
	xs_cursor_grab(None);
	return 1;
}

int
XGrabKeyboard(Display *dpy, Window w, Bool owner, int pmode, int kmode,
	Time time)
{
	UNUSED(dpy); UNUSED(w); UNUSED(owner); UNUSED(pmode); UNUSED(kmode); UNUSED(time);
	return GrabSuccess;
}

int
XUngrabKeyboard(Display *dpy, Time time)
{
	UNUSED(dpy);
	UNUSED(time);
	return 1;
}

int
XGrabButton(Display *dpy, unsigned int button, unsigned int modifiers,
	Window w, Bool owner, unsigned int mask, int pmode, int kmode,
	Window confine, Cursor cursor)
{
	UNUSED(dpy); UNUSED(button); UNUSED(modifiers); UNUSED(w); UNUSED(owner);
	UNUSED(mask); UNUSED(pmode); UNUSED(kmode); UNUSED(confine); UNUSED(cursor);
	return 1;
}

int
XUngrabButton(Display *dpy, unsigned int button, unsigned int modifiers,
	Window w)
{
	UNUSED(dpy); UNUSED(button); UNUSED(modifiers); UNUSED(w);
	return 1;
}

int
XGrabKey(Display *dpy, int keycode, unsigned int modifiers, Window w,
	Bool owner, int pmode, int kmode)
{
	UNUSED(dpy); UNUSED(keycode); UNUSED(modifiers); UNUSED(w); UNUSED(owner);
	UNUSED(pmode); UNUSED(kmode);
	return 1;
}

int
XUngrabKey(Display *dpy, int keycode, unsigned int modifiers, Window w)
{
	UNUSED(dpy); UNUSED(keycode); UNUSED(modifiers); UNUSED(w);
	return 1;
}

/* cursors are in xs_cursor.c */

/* the locale is UTF-8, Plan 9's, for every multibyte call here */
Bool
XSupportsLocale(void)
{
	return True;
}

char*
XSetLocaleModifiers(const char *mods)
{
	UNUSED(mods);
	return "";
}

/* font sets are in xs_fontset.c */

/* multibyte text is UTF-8: Xutf8TextListToTextProperty (xs_xlib.c) does it */
int
XmbTextListToTextProperty(Display *dpy, char **list, int count,
	XICCEncodingStyle style, XTextProperty *tp)
{
	return Xutf8TextListToTextProperty(dpy, list, count, style, tp);
}
