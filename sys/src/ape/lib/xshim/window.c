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
int	XChangeWindowAttributes(Display*, Window, unsigned long, XSetWindowAttributes*);

/*
 * A background pixmap: None and ParentRelative (1) both mean "no pixmap"
 * here, the pixel then being used; a real pixmap is tiled by xs_cleararea.
 */
static void
setbgpixmap(xs_win *c, Pixmap p)
{
	if(p == None){
		c->bgmode = XS_BGNONE;
		c->bgpix = None;
	}else if(p == ParentRelative){
		c->bgmode = XS_BGPARENT;
		c->bgpix = None;
	}else{
		c->bgmode = XS_BGPIXEL;
		c->bgpix = p;
	}
}

static void
setbgpixel(xs_win *c, unsigned long pixel)
{
	c->bgmode = XS_BGPIXEL;
	c->bg = pixel;
	c->bgpix = None;
}

/* expose what of c's parent c covered (r) after c moved, shrank, went away
 * or was lowered: the server's job, done when the parent is showing */
static void
uncover(xs_win *c, Rectangle r)
{
	if(c->parent != nil)
		xs_exposerect(c->parent, r);
}

/*
 * THE WINDOW-MANAGER POLICY.  xshim has no window manager and the rio window
 * is the screen, so a top-level used to get exactly the size it asked for --
 * xfile's 480x320 in the corner of a rio window, not following a resize.
 * Now xshim answers as a one-window tiling manager would: a MANAGED window
 * (a child of the root, not override-redirect, with no WM_TRANSIENT_FOR) is
 * placed at 0,0 and sized to the root, outer edge to outer edge, when it is
 * mapped, whenever the client configures it while mapped, and when rio
 * resizes the window.  Each time the client gets the ConfigureNotify a
 * manager's change produces, which is how Xt's shell (Shell.c's
 * ConfigureNotify arm takes width and height from any such event) and Tk
 * learn their size.  Override-redirect windows (popup menus, tooltips) and
 * transients (dialogs) keep their own geometry.  XS_NOFILL=1 in the
 * environment turns all of it off: Tk's test suite sets sizes and reads them.
 */
static int
managed(xs_win *c)
{
	return !xs_nofill() && c->parent == xs_win_root() && !c->override
		&& !xs_prop_has(c, XA_WM_TRANSIENT_FOR);
}

/*
 * XS_WMTRACE=1 in the environment prints the policy's decisions to fd 2:
 * every map and configure of a top-level and of a top-level's child (Xt's
 * shell resizing its one child is the second), with what was asked and
 * what the window has afterwards.  The flag is read in display.c.
 */
static void
trace(char *op, xs_win *c, unsigned int mask, XWindowChanges *wc)
{
	xs_win *r;

	if(!xs_wmtrace())
		return;
	r = xs_win_root();
	if(c->parent != r && (c->parent == nil || c->parent->parent != r))
		return;
	fprint(2, "xshim-wm: %s 0x%lux %s", op, (ulong)c->id,
		c->parent == r ? "top" : "child-of-top");
	if(c->parent == r)
		fprint(2, " override=%d transient=%d managed=%d", c->override,
			xs_prop_has(c, XA_WM_TRANSIENT_FOR), managed(c));
	if(wc != nil)
		fprint(2, " asked%s%s%s%s %d,%d %dx%d",
			mask & CWX ? " x" : "", mask & CWY ? " y" : "",
			mask & CWWidth ? " w" : "", mask & CWHeight ? " h" : "",
			wc->x, wc->y, wc->width, wc->height);
	fprint(2, " -> mapped=%d %d,%d %udx%ud root %udx%ud\n", c->mapped,
		c->x, c->y, c->w, c->h, r->w, r->h);
}

/* set c's geometry to the root's; 1 if anything changed */
static int
fill(xs_win *c)
{
	xs_win *r;
	unsigned int w, h;

	r = xs_win_root();
	w = r->w > 2*c->bw ? r->w - 2*c->bw : 1;
	h = r->h > 2*c->bw ? r->h - 2*c->bw : 1;
	if(c->x == 0 && c->y == 0 && c->w == w && c->h == h)
		return 0;
	c->x = 0;
	c->y = 0;
	c->w = w;
	c->h = h;
	return 1;
}

/* after rio resized the root: refill every mapped managed window.  The
 * whole tree is exposed by the resize itself (event.c), so no exposure here */
void
xs_wm_refill(void)
{
	xs_win *c;

	for(c = xs_win_root()->first; c != nil; c = c->next){
		if(c->mapped && managed(c) && fill(c))
			xs_event_struct(c, ConfigureNotify);
		trace("rio-resize", c, 0, nil);
	}
}

Window
XCreateSimpleWindow(Display *dpy, Window parent, int x, int y,
	unsigned int width, unsigned int height, unsigned int border_width,
	unsigned long border, unsigned long background)
{
	xs_win *p, *c;

	USED(dpy);
	p = xs_win_find(parent);
	if(p == nil)
		return None;
	c = xs_win_create(p, x, y, width, height, background, 0);
	if(c == nil)
		return None;
	c->bw = border_width;
	c->bdpixel = border;
	xs_event_create(c);
	return c->id;
}

Window
XCreateWindow(Display *dpy, Window parent, int x, int y, unsigned int width,
	unsigned int height, unsigned int border_width, int depth,
	unsigned int c_class, void *visual, unsigned long valuemask,
	XSetWindowAttributes *attributes)
{
	xs_win *p, *c;

	USED(dpy);
	USED(depth);
	USED(c_class);
	USED(visual);
	p = xs_win_find(parent);
	if(p == nil)
		return None;
	c = xs_win_create(p, x, y, width, height, 0xFFFFFF, 0);
	if(c == nil)
		return None;
	/* X's defaults: background None, border pixel copied from the parent
	 * (black here, since there is one visual) */
	c->bgmode = XS_BGNONE;
	c->bw = border_width;
	c->bdpixel = p->bdpixel;
	if(attributes != nil)
		XChangeWindowAttributes(dpy, c->id, valuemask & ~CWCursor, attributes);
	if(attributes != nil && (valuemask & CWCursor))
		c->cursor = attributes->cursor;
	xs_event_create(c);
	return c->id;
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
		/* the manager's placement comes before the map, as after a
		 * MapRequest; the expose below covers the new rectangle */
		if(managed(c) && fill(c))
			xs_event_struct(c, ConfigureNotify);
		c->mapped = 1;
		trace("map", c, 0, nil);
		xs_event_struct(c, MapNotify);
		xs_event_visibility(c);
		xs_exposetree(c);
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
		Rectangle r;

		r = xs_win_cover(c);
		c->mapped = 0;
		xs_event_struct(c, UnmapNotify);
		xs_event_vanish(c);	/* after the UnmapNotify, as X orders them */
		uncover(c, r);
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
	xs_win *c, *p;
	Rectangle r;
	int was;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil || c == xs_win_root())
		return 0;
	was = c->mapped;
	r = xs_win_cover(c);
	p = c->parent;
	if(c->mapped){
		c->mapped = 0;
		xs_event_struct(c, UnmapNotify);
		xs_event_vanish(c);	/* after the UnmapNotify, as X orders them */
	}
	destroynotify(c);
	xs_win_destroy(c);
	if(was)
		xs_exposerect(p, r);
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
	XWindowChanges wc;

	wc.x = x;
	wc.y = y;
	return XConfigureWindow(dpy, w, CWX|CWY, &wc);
}

int
XResizeWindow(Display *dpy, Window w, unsigned int width, unsigned int height)
{
	XWindowChanges wc;

	wc.width = width;
	wc.height = height;
	return XConfigureWindow(dpy, w, CWWidth|CWHeight, &wc);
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
 * One ConfigureNotify for the whole change, as a server sends.  A stacking
 * change relative to a sibling becomes top or bottom.  When the window is
 * showing, everything it covered before or covers now is exposed -- the
 * parent where it was, and the window where it is -- which is more than a
 * server with backing store would send and never less.
 */
int
XConfigureWindow(Display *dpy, Window w, unsigned int mask, XWindowChanges *wc)
{
	xs_win *c;
	Rectangle before, after;
	int changed;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil || c == xs_win_root())
		return 0;
	before = xs_win_cover(c);
	changed = 0;
	if((mask & CWX) && wc->x != c->x){
		c->x = wc->x;
		changed = 1;
	}
	if((mask & CWY) && wc->y != c->y){
		c->y = wc->y;
		changed = 1;
	}
	if((mask & CWWidth) && wc->width > 0 && (unsigned)wc->width != c->w){
		c->w = wc->width;
		changed = 1;
	}
	if((mask & CWHeight) && wc->height > 0 && (unsigned)wc->height != c->h){
		c->h = wc->height;
		changed = 1;
	}
	if((mask & CWBorderWidth) && wc->border_width >= 0
	&& (unsigned)wc->border_width != c->bw){
		c->bw = wc->border_width;
		changed = 1;
	}
	if(mask & CWStackMode){
		xs_win_raise(c, wc->stack_mode != Below);
		changed = 1;
	}
	/* a mapped managed window keeps the root's geometry whatever was
	 * asked: the notify reports what it has, as a manager's refusal does */
	if(c->mapped && managed(c) && fill(c))
		changed = 1;
	trace("configure", c, mask, wc);
	if(mask & (CWX|CWY|CWWidth|CWHeight|CWBorderWidth|CWStackMode))
		xs_event_struct(c, ConfigureNotify);
	if(changed && xs_win_viewable(c)){
		after = xs_win_cover(c);
		uncover(c, before);
		if(!eqrect(before, after))
			uncover(c, after);
	}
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
	if(xs_win_viewable(c))
		xs_exposetree(c);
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
	if(xs_win_viewable(c))
		uncover(c, xs_win_cover(c));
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
	setbgpixel(c, pixel);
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
	setbgpixmap(c, p);
	return 1;
}

/* a border's colour or pattern is the server's to draw, so a change shows at
 * once, with no Expose */
int
XSetWindowBorder(Display *dpy, Window w, unsigned long pixel)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	c->bdpixel = pixel;
	c->bdpix = None;
	xs_paintborder(c);
	return 1;
}

/* CopyFromParent (0) and a pixmap both make it a pattern; None is not legal */
int
XSetWindowBorderPixmap(Display *dpy, Window w, Pixmap p)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	if(p == CopyFromParent && c->parent != nil){
		c->bdpixel = c->parent->bdpixel;
		c->bdpix = c->parent->bdpix;
	}else
		c->bdpix = p;
	xs_paintborder(c);
	return 1;
}

int
XSetWindowBorderWidth(Display *dpy, Window w, unsigned int width)
{
	XWindowChanges wc;

	wc.border_width = width;
	return XConfigureWindow(dpy, w, CWBorderWidth, &wc);
}

/* a window keeps its mapped state across a reparent, as X does; it is
 * redrawn where it now is */
int
XReparentWindow(Display *dpy, Window w, Window parent, int x, int y)
{
	xs_win *c, *p, *old;
	Rectangle r;

	USED(dpy);
	c = xs_win_find(w);
	p = xs_win_find(parent);
	if(c == nil || p == nil)
		return 0;
	old = c->parent;
	r = xs_win_cover(c);
	xs_win_reparent(c, p, x, y);
	if(c->parent != p)
		return 0;	/* p was c or inside it: BadMatch */
	if(c->mapped && xs_win_viewable(old))
		xs_exposerect(old, r);
	xs_exposetree(c);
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
	unsigned int *bw, int *mapped, int *viewable, long *mask, Window *parent)
{
	xs_win *c, *a;

	c = xs_win_find(w);
	if(c == nil)
		return 0;
	*x = c->x;
	*y = c->y;
	*width = c->w;
	*height = c->h;
	*bw = c->bw;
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
	Image *im;
	xs_win *c;

	USED(dpy);
	if(root != nil)
		*root = XSHIM_ROOT;
	c = xs_win_find(d);
	if(c == nil){
		/* a drawable is a window OR a pixmap.  This used to answer 0 for a
		 * pixmap and write nothing, and a caller that does not check --
		 * xfile, sizing its icons -- laid its list out from stack garbage */
		im = xs_pixmap_image(d);
		if(im == nil)
			return 0;
		if(x != nil)
			*x = 0;
		if(y != nil)
			*y = 0;
		if(width != nil)
			*width = Dx(im->r);
		if(height != nil)
			*height = Dy(im->r);
		if(border_width != nil)
			*border_width = 0;
		if(depth != nil)
			*depth = im->depth == 1 ? 1 : 24;
		return 1;
	}
	if(x != nil)
		*x = c->x;
	if(y != nil)
		*y = c->y;
	if(width != nil)
		*width = c->w;
	if(height != nil)
		*height = c->h;
	if(border_width != nil)
		*border_width = c->bw;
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

/* the attributes the tree keeps: background, border, event mask and cursor;
 * override-redirect is kept for the window-manager policy above; the rest
 * (colormap, gravity, backing store) has no effect here and is accepted.  A pixmap and a pixel in one call: the pixel
 * wins, as X applies them in bit order. */
int
XChangeWindowAttributes(Display *dpy, Window w, unsigned long valuemask,
	XSetWindowAttributes *a)
{
	xs_win *c;

	USED(dpy);
	c = xs_win_find(w);
	if(c == nil)
		return 0;
	if(valuemask & CWBackPixmap)
		setbgpixmap(c, a->background_pixmap);
	if(valuemask & CWBackPixel)
		setbgpixel(c, a->background_pixel);
	if(valuemask & CWBorderPixmap){
		if(a->border_pixmap == CopyFromParent && c->parent != nil){
			c->bdpixel = c->parent->bdpixel;
			c->bdpix = c->parent->bdpix;
		}else
			c->bdpix = a->border_pixmap;
	}
	if(valuemask & CWBorderPixel){
		c->bdpixel = a->border_pixel;
		c->bdpix = None;
	}
	if(valuemask & CWEventMask)
		c->mask = a->event_mask;
	if(valuemask & CWOverrideRedirect)
		c->override = a->override_redirect;
	if(valuemask & CWCursor)
		xs_setcursor(c, a->cursor);
	if(valuemask & (CWBorderPixmap|CWBorderPixel))
		xs_paintborder(c);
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
