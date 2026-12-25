#include <u.h>
#include <libc.h>
#include <draw.h>
#include <event.h>
#include "xshim_p.h"

Display	*xs_dpy;
static void	*xs_xdpy;	/* the standard display the macros read */

int	xs_expose;

/*
 * There is one window and so one display, but X lets a program open as many
 * connections as it likes, and Motif does: DragBS.c opens a second to make
 * its drag window and closes it again.  Each XOpenDisplay is counted, and only
 * the last XCloseDisplay closes anything; closing on the first left every
 * event made afterwards with a nil display, which Xt cannot dispatch.
 */
static int	nopen;

/* the X display clients hold: events carry it, and callbacks get it */
void*
xs_xdisplay(void)
{
	return xs_xdpy;
}

/* xs_newxdisplay and xs_resizexdisplay, xs_xdisplay.c */
extern void	*xs_newxdisplay(int width, int height);
extern void	xs_resizexdisplay(void *dpy, int width, int height);
extern void	xs_defaultgc(void *dpy);

/* the extension close hooks, xs_xlib.c */
extern void	xs_closehooks(void *dpy);
extern void	xs_closefonts(void);

/*
 * Whether name is this display.  X's syntax is [host]:display[.screen], and
 * there is one display, number 0, with one screen, on this machine; nil or
 * "" means the default, as with $DISPLAY unset.  Anything else is refused,
 * as a real Xlib refuses a display it cannot reach: Tk's `toplevel -screen
 * bogus` must fail (frame-2.17), and when it succeeded Tk built a second
 * TkDisplay over the same Display and the next toplevel on it crashed.
 */
static int
ourname(char *name)
{
	char *c, *e;
	long n;

	if(name == nil || *name == '\0')
		return 1;
	c = strrchr(name, ':');
	if(c == nil)
		return 0;
	if(c != name && strncmp(name, "unix:", 5) != 0 && strncmp(name, "localhost:", 10) != 0)
		return 0;
	n = strtol(c+1, &e, 10);
	if(e == c+1 || n != 0)
		return 0;
	if(*e == '.'){
		c = e;
		n = strtol(c+1, &e, 10);
		if(e == c+1 || n != 0)
			return 0;
	}
	return *e == '\0';
}

/*
 * The events this process reads.  rio gives a window's /dev/mouse to ONE
 * process at a time, and libdraw's einit treats a mouse it cannot open as
 * fatal -- so a second X client in the same window (Tk's test suite runs
 * one as `childTkProcess') exited before it could answer, and every later
 * test file that wanted a child then failed with it.  The retired Tk
 * backend opened /dev/mouse itself and only warned.  So: ask first.
 *
 * And a process that cannot have the mouse reads NOTHING, not the keyboard:
 * /dev/consctl is rio's one-per-window too, held by whoever put the window
 * in raw mode, so the keyboard-only answer this first gave died one line
 * later in einit with `can't open consctl: file in use' (Tk run 8).  The
 * window is the other process's; this one draws and answers its own
 * requests, and gets no input events, which is what `send' and the
 * suite's child processes need.  einit opens the mouse only for Emouse
 * (lib/draw/event.c), and event.c never blocks on an empty mask.
 */
int xs_emask;

static int
inputmask(void)
{
	int fd;

	fd = open("/dev/mouse", OREAD);
	if(fd < 0){
		/* only on request: Tcl's exec reads any stderr as failure, and
		 * Tk's suite runs exactly such a child (XS_QUIET is no longer
		 * read; the default is quiet) */
		if(getenv("XS_VERBOSE") != nil)
			fprint(2, "xshim: no mouse for this process (%r); no input events\n");
		return 0;
	}
	close(fd);
	return Ekeyboard|Emouse;
}

/*
 * The two traces, read once each: XS_WMTRACE (window.c, the window-manager
 * policy) and XS_DRAWTRACE (text drawn and backgrounds painted).  Both print
 * to fd 2 and are off by default, as XS_VERBOSE is, since Tcl's exec reads
 * any stderr as failure.  Set and not "0" means on.
 */
int
xs_traceflag(char *name, int *cache)
{
	char *e;

	if(*cache < 0){
		e = getenv(name);
		/* APE's getenv returns a pointer into environ, not a copy, so
		 * it is NOT freed here (xs_prop.c and xs_xdisplay.c agree) */
		*cache = e != nil && *e != 0 && strcmp(e, "0") != 0;
	}
	return *cache;
}

static int wmcache = -1, drawcache = -1, nofillcache = -1;

int
xs_wmtrace(void)
{
	return xs_traceflag("XS_WMTRACE", &wmcache);
}

int
xs_drawtrace(void)
{
	return xs_traceflag("XS_DRAWTRACE", &drawcache);
}

int
xs_nofill(void)
{
	return xs_traceflag("XS_NOFILL", &nofillcache);
}

static void	xs_eresized(int new);

Display*
XOpenDisplay(char *name)
{
	if(!ourname(name))
		return nil;
	if(xs_xdpy != nil){
		nopen++;
		return (Display*)xs_xdpy;
	}
	if(initdraw(nil, nil, "xshim") < 0)
		return nil;
	xs_win_setroot(screen->r.min.x, screen->r.min.y, Dx(screen->r), Dy(screen->r));
	_eresizedhook = xs_eresized;
	einit(xs_emask = inputmask());
	xs_dpy = display;
	xs_xdpy = xs_newxdisplay(Dx(screen->r), Dy(screen->r));
	xs_defaultgc(xs_xdpy);
	nopen = 1;
	/* so an empty trace can only mean the variable did not arrive or the
	 * binary predates the trace, never that the policy saw no window */
	if(xs_wmtrace() || xs_drawtrace())
		fprint(2, "xshim: display open, root %dx%d, wmtrace=%d drawtrace=%d\n",
			Dx(screen->r), Dy(screen->r), xs_wmtrace(), xs_drawtrace());
	return (Display*)xs_xdpy;
}

int
XCloseDisplay(Display *dpy)
{
	USED(dpy);
	if(nopen > 1){
		nopen--;
		return 1;
	}
	nopen = 0;
	if(xs_dpy != nil){
		/* the hooks see the display still open, as libX11's do */
		xs_closehooks(xs_xdpy);
		xs_closefonts();
		closedisplay(xs_dpy);
		xs_dpy = nil;
		xs_xdpy = nil;
	}
	return 1;
}

/* libdraw's eresized calls this, through _eresizedhook, when rio resizes the
 * window.  Not named eresized: PDCurses handles resizes too, and a program with
 * both (NetHack) then had two definitions and did not link. */
static void
xs_eresized(int new)
{
	if(new && getwindow(xs_dpy, Refnone) < 0)
		sysfatal("xshim: getwindow: %r");
	xs_win_setroot(screen->r.min.x, screen->r.min.y, Dx(screen->r), Dy(screen->r));
	if(xs_xdpy != nil)
		xs_resizexdisplay(xs_xdpy, Dx(screen->r), Dy(screen->r));
	xs_wm_refill();
	xs_expose = 1;
}

int
XFlush(Display *dpy)
{
	USED(dpy);
	flushimage(xs_dpy, 1);
	return 1;
}

int
XSync(Display *dpy, Bool discard)
{
	USED(dpy); USED(discard);
	flushimage(xs_dpy, 1);
	return 1;
}
