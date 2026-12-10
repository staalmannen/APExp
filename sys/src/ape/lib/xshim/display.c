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
	einit(Ekeyboard|Emouse);
	xs_dpy = display;
	xs_xdpy = xs_newxdisplay(Dx(screen->r), Dy(screen->r));
	xs_defaultgc(xs_xdpy);
	nopen = 1;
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
		closedisplay(xs_dpy);
		xs_dpy = nil;
		xs_xdpy = nil;
	}
	return 1;
}

/* libdraw calls this when rio resizes the window; the application owns it */
void
eresized(int new)
{
	if(new && getwindow(xs_dpy, Refnone) < 0)
		sysfatal("xshim: getwindow: %r");
	xs_win_setroot(screen->r.min.x, screen->r.min.y, Dx(screen->r), Dy(screen->r));
	if(xs_xdpy != nil)
		xs_resizexdisplay(xs_xdpy, Dx(screen->r), Dy(screen->r));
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
