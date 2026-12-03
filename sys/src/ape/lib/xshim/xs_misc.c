#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

/* kencc warns about a parameter a cast does not use; a test does use it */
#define UNUSED(x)	if(x){}else{}

/*
 * The parts of Xlib that have nothing to act on in one process with no
 * server: errors, synchronisation, internal connections, grabs, cursors,
 * locales and font sets.  Each answers what a server with nothing else
 * connected would answer, and none answers failure for a request that,
 * here, has nothing to do.  Only the standard headers are included, so the
 * names never meet libdraw's.
 */

static XErrorHandler	errorhandler;

/* nothing raises protocol errors, but the handler is kept and returned as X
 * does, so a client that installs and restores one sees its own */
XErrorHandler
XSetErrorHandler(XErrorHandler h)
{
	XErrorHandler old;

	old = errorhandler;
	errorhandler = h;
	return old;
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
	UNUSED(kmode); UNUSED(confine); UNUSED(cursor); UNUSED(time);
	return GrabSuccess;
}

int
XUngrabPointer(Display *dpy, Time time)
{
	UNUSED(dpy);
	UNUSED(time);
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

/*
 * Cursors are named and kept, not drawn: rio owns the cursor.  The id keeps
 * the shape, so a later change can map it to a libdraw Cursor.
 */
#define XS_CURSOR	0x30000000UL

Cursor
XCreateFontCursor(Display *dpy, unsigned int shape)
{
	UNUSED(dpy);
	return XS_CURSOR | shape;
}

int
XFreeCursor(Display *dpy, Cursor c)
{
	UNUSED(dpy);
	UNUSED(c);
	return 1;
}

/* the C locale, whose text is Latin-1 strings, as XStringListToTextProperty
 * makes them */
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

/*
 * Font sets are not implemented: none is ever returned, and the missing
 * list says nothing is missing.  Xt and Xaw use font sets only for the
 * international resource, which is off by default.
 */
XFontSet
XCreateFontSet(Display *dpy, _Xconst char *base, char ***missing,
	int *nmissing, char **def)
{
	UNUSED(dpy);
	UNUSED(base);
	*missing = NULL;
	*nmissing = 0;
	if(def != NULL)
		*def = "";
	return NULL;
}

void
XFreeFontSet(Display *dpy, XFontSet fs)
{
	UNUSED(dpy);
	UNUSED(fs);
}

/* in the C locale a multibyte list is a string list */
int
XmbTextListToTextProperty(Display *dpy, char **list, int count,
	XICCEncodingStyle style, XTextProperty *tp)
{
	UNUSED(dpy);
	UNUSED(style);
	if(!XStringListToTextProperty(list, count, tp))
		return XNoMemory;
	return Success;
}
