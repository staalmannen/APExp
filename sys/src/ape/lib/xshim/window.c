#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * The window functions, over the window tree in xs_win.c.  Only the rio window
 * exists as a real window; everything else is a rectangle inside it.
 */

/* Xlib.h is not included here (libdraw owns Display), so the one forward use
 * needs its own declaration */
int	XConfigureWindow(Display*, Window, unsigned int, XWindowChanges*);

/*
 * A background pixmap: None and ParentRelative (1) both mean "no pixmap"
 * here, the pixel then being used; a real pixmap is tiled by xs_cleararea.
 */
static Pixmap
bgpixmap(Pixmap p)
{
	return p == ParentRelative ? None : p;
}

Window
XCreateSimpleWindow(Display *dpy, Window parent, int x, int y,
	unsigned int width, unsigned int height, unsigned int border_width,
	unsigned long border, unsigned long background)
{
	xs_win *p, *c;

	USED(dpy);
	USED(border_width);
	USED(border);
	p = xs_win_find(parent);
	if(p == nil)
		return None;
	c = xs_win_create(p, x, y, width, height, background, 0);
	return c != nil ? c->id : None;
}

Window
XCreateWindow(Display *dpy, Window parent, int x, int y, unsigned int width,
	unsigned int height, unsigned int border_width, int depth,
	unsigned int c_class, void *visual, unsigned long valuemask,
	XSetWindowAttributes *attributes)
{
	xs_win *p, *c;
	unsigned long bg;
	long mask;

	USED(dpy);
	USED(border_width);
	USED(depth);
	USED(c_class);
	USED(visual);
	bg = 0xFFFFFF;
	mask = 0;
	if(attributes != nil){
		if(valuemask & CWBackPixel)
			bg = attributes->background_pixel;
		if(valuemask & CWEventMask)
			mask = attributes->event_mask;
	}
	p = xs_win_find(parent);
	if(p == nil)
		return None;
	c = xs_win_create(p, x, y, width, height, bg, mask);
	if(c != nil && attributes != nil && (valuemask & CWBackPixmap))
		c->bgpix = bgpixmap(attributes->background_pixmap);
	return c != nil ? c->id : None;
}

int
XMapWindow(Display *dpy, Window w)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	if(!c->mapped){
		c->mapped = 1;
		xs_event_struct(c, MapNotify);
		xs_event_expose(c);
	}
	return 1;
}

int
XUnmapWindow(Display *dpy, Window w)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	if(c->mapped){
		c->mapped = 0;
		xs_event_struct(c, UnmapNotify);
	}
	return 1;
}

/* DestroyNotify for every window in the subtree, children first, as X does */
static void
destroynotify(xs_win *w)
{
	xs_win *c;

	for(c = w->first; c != nil; c = c->next)
		destroynotify(c);
	xs_event_struct(w, DestroyNotify);
}

int
XDestroyWindow(Display *dpy, Window w)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil || c == xs_win_root())
		return 0;
	if(c->mapped){
		c->mapped = 0;
		xs_event_struct(c, UnmapNotify);
	}
	destroynotify(c);
	xs_win_destroy(c);
	return 1;
}

int
XClearWindow(Display *dpy, Window w)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	xs_clearwin(c);
	return 1;
}

int
XSelectInput(Display *dpy, Window w, long mask)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	c->mask = mask;
	return 1;
}

int
XMoveWindow(Display *dpy, Window w, int x, int y)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil || c == xs_win_root())
		return 0;
	c->x = x;
	c->y = y;
	xs_event_struct(c, ConfigureNotify);
	return 1;
}

int
XResizeWindow(Display *dpy, Window w, unsigned int width, unsigned int height)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil || c == xs_win_root())
		return 0;
	c->w = width;
	c->h = height;
	xs_event_struct(c, ConfigureNotify);
	if(c->mapped)
		xs_event_expose(c);
	return 1;
}

int
XMoveResizeWindow(Display *dpy, Window w, int x, int y, unsigned int width,
	unsigned int height)
{
	XWindowChanges wc;

	wc.x = x;
	wc.y = y;
	wc.width = width;
	wc.height = height;
	return XConfigureWindow(dpy, w, CWX|CWY|CWWidth|CWHeight, &wc);
}

/*
 * One ConfigureNotify for the whole change, as a server sends.  Borders are
 * not drawn, so a border width is accepted and kept at 0; a stacking change
 * relative to a sibling becomes top or bottom.
 */
int
XConfigureWindow(Display *dpy, Window w, unsigned int mask, XWindowChanges *wc)
{
	xs_win *c;
	int resized;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil || c == xs_win_root())
		return 0;
	resized = 0;
	if(mask & CWX)
		c->x = wc->x;
	if(mask & CWY)
		c->y = wc->y;
	if((mask & CWWidth) && wc->width > 0 && (unsigned)wc->width != c->w){
		c->w = wc->width;
		resized = 1;
	}
	if((mask & CWHeight) && wc->height > 0 && (unsigned)wc->height != c->h){
		c->h = wc->height;
		resized = 1;
	}
	if(mask & CWStackMode)
		xs_win_raise(c, wc->stack_mode != Below);
	if(mask & (CWX|CWY|CWWidth|CWHeight|CWBorderWidth|CWStackMode))
		xs_event_struct(c, ConfigureNotify);
	if(resized && c->mapped)
		xs_event_expose(c);
	return 1;
}

int
XRaiseWindow(Display *dpy, Window w)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	xs_win_raise(c, 1);
	return 1;
}

int
XLowerWindow(Display *dpy, Window w)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	xs_win_raise(c, 0);
	return 1;
}

int
XSetWindowBackground(Display *dpy, Window w, unsigned long pixel)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	c->bg = pixel;
	c->bgpix = None;
	return 1;
}

int
XSetWindowBackgroundPixmap(Display *dpy, Window w, Pixmap p)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	c->bgpix = bgpixmap(p);
	return 1;
}

/*
 * Borders: every window here has border width 0 (XGetGeometry says so), so a
 * border's colour or pixmap has nothing to be drawn on.  Accepted, not stored.
 */
int
XSetWindowBorder(Display *dpy, Window w, unsigned long pixel)
{
	USED(dpy);
	USED(pixel);
	return xs_win_find(w) != nil;
}

int
XSetWindowBorderPixmap(Display *dpy, Window w, Pixmap p)
{
	USED(dpy);
	USED(p);
	return xs_win_find(w) != nil;
}

/* a window keeps its mapped state across a reparent, as X does; it is
 * redrawn where it now is */
int
XReparentWindow(Display *dpy, Window w, Window parent, int x, int y)
{
	xs_win *c, *p;

	USED(dpy);
	c = xs_win_find(w);
	p = xs_win_find(parent);
	if(c == nil || p == nil)
		return 0;
	xs_win_reparent(c, p, x, y);
	if(c->parent != p)
		return 0;	/* p was c or inside it: BadMatch */
	xs_event_expose(c);
	return 1;
}

/* the root, the parent, and the children bottom first, as X lists them */
Status
XQueryTree(Display *dpy, Window w, Window *root, Window *parent,
	Window **children, unsigned int *nchildren)
{
	xs_win *c, *k;
	Window *v;
	unsigned int n;

	USED(dpy);
	*children = nil;
	*nchildren = 0;
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	*root = XSHIM_ROOT;
	*parent = c->parent != nil ? c->parent->id : None;
	n = 0;
	for(k = c->first; k != nil; k = k->next)
		n++;
	if(n == 0)
		return 1;
	v = malloc(n * sizeof *v);
	if(v == nil)
		return 0;
	n = 0;
	for(k = c->first; k != nil; k = k->next)
		v[n++] = k->id;
	*children = v;
	*nchildren = n;
	return 1;
}

/* the focus is a window (the root when none was set); it reverts to the root */
int
XGetInputFocus(Display *dpy, Window *focus, int *revert_to)
{
	xs_win *f;

	USED(dpy);
	f = xs_win_focus();
	*focus = f != nil ? f->id : XSHIM_ROOT;
	*revert_to = RevertToPointerRoot;
	return 1;
}

/*
 * What XGetWindowAttributes (xs_xlib.c, which has Xlib.h's structure) needs
 * from the tree: 0 if w is not a window.
 */
int
xs_winattrs(Window w, int *x, int *y, unsigned int *width, unsigned int *height,
	int *mapped, int *viewable, long *mask, Window *parent)
{
	xs_win *c, *a;

	c = xs_win_find(w);
	if(c == nil)
		return 0;
	*x = c->x;
	*y = c->y;
	*width = c->w;
	*height = c->h;
	*mask = c->mask;
	*parent = c->parent != nil ? c->parent->id : None;
	*mapped = c->mapped;
	/* viewable: mapped, and so is every ancestor */
	*viewable = 1;
	for(a = c; a != nil; a = a->parent)
		if(!a->mapped)
			*viewable = 0;
	return 1;
}

int
XSetInputFocus(Display *dpy, Window w, int revert_to, Time time)
{
	xs_win *c;

	USED(dpy);
	USED(revert_to);
	USED(time);
	c = xs_win_find(w);
	xs_win_setfocus(c);
	return 1;
}

int
XGetGeometry(Display *dpy, Drawable d, Window *root, int *x, int *y,
	unsigned int *width, unsigned int *height, unsigned int *border_width,
	unsigned int *depth)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(d);
	if(c == nil)
		return 0;
	if(root != nil)
		*root = XSHIM_ROOT;
	if(x != nil)
		*x = c->x;
	if(y != nil)
		*y = c->y;
	if(width != nil)
		*width = c->w;
	if(height != nil)
		*height = c->h;
	if(border_width != nil)
		*border_width = 0;
	if(depth != nil)
		*depth = 24;
	return 1;
}

int
XMapRaised(Display *dpy, Window w)
{
	XRaiseWindow(dpy, w);
	return XMapWindow(dpy, w);
}

int
XMapSubwindows(Display *dpy, Window w)
{
	xs_win *p, *c;

	p = xs_win_find(w);
	if(p == nil)
		return 0;
	for(c = p->last; c != nil; c = c->prev)	/* top of the stack first */
		XMapWindow(dpy, c->id);
	return 1;
}

/* with no window manager, withdrawing and iconifying a top-level window both
 * just unmap it */
Status
XWithdrawWindow(Display *dpy, Window w, int screen)
{
	USED(screen);
	return XUnmapWindow(dpy, w);
}

Status
XIconifyWindow(Display *dpy, Window w, int screen)
{
	USED(screen);
	return XUnmapWindow(dpy, w);
}

/* the attributes the tree keeps: background and event mask; the rest
 * (cursor, colormap, gravity, backing store, override-redirect) has no effect
 * here and is accepted */
int
XChangeWindowAttributes(Display *dpy, Window w, unsigned long valuemask,
	XSetWindowAttributes *a)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	if(valuemask & CWBackPixel){
		c->bg = a->background_pixel;
		c->bgpix = None;	/* the later of the two wins, as in X */
	}
	if(valuemask & CWBackPixmap)
		c->bgpix = bgpixmap(a->background_pixmap);
	if(valuemask & CWEventMask)
		c->mask = a->event_mask;
	return 1;
}

/* a width or height of 0 means up to the edge; exposures is only meaningful
 * with an Expose, which a cleared area then gets */
int
XClearArea(Display *dpy, Window w, int x, int y, unsigned int width,
	unsigned int height, Bool exposures)
{
	xs_win *c;
	XEvent xe;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	if(width == 0)
		width = x < (int)c->w ? c->w - x : 0;
	if(height == 0)
		height = y < (int)c->h ? c->h - y : 0;
	xs_cleararea(c, x, y, width, height);
	if(exposures && (c->mask & ExposureMask)){
		memset(&xe, 0, sizeof xe);
		xe.xexpose.type = Expose;
		xe.xexpose.display = xs_xdisplay();
		xe.xexpose.window = c->id;
		xe.xexpose.x = x;
		xe.xexpose.y = y;
		xe.xexpose.width = width;
		xe.xexpose.height = height;
		xs_event_queue(&xe);
	}
	return 1;
}

/* coordinates in src to coordinates in dst, and the child of dst holding them */
Bool
XTranslateCoordinates(Display *dpy, Window src, Window dst, int sx, int sy,
	int *dx, int *dy, Window *child)
{
	xs_win *s, *d, *t, *c;
	int ax, ay;

	USED(dpy);
	s = xs_win_find(src);
	d = xs_win_find(dst);
	if(s == nil || d == nil)
		return False;
	xs_win_abs(s, &ax, &ay);
	ax += sx;
	ay += sy;
	xs_win_rel(d, ax, ay, dx, dy);
	if(child != nil){
		*child = None;
		t = xs_win_at(ax, ay);
		for(c = t; c != nil && c->parent != d; c = c->parent)
			;
		if(c != nil)
			*child = c->id;
	}
	return True;
}
