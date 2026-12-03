#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * Drawing.  A GC holds a TrueColor pixel (0xRRGGBB).  libdraw draws from an
 * image, so each call makes a 1x1 replicated image of the foreground and frees
 * it afterwards.  Each drawing is offset into its window and clipped to the
 * window's visible rectangle.  The GC's own clip mask is not applied yet.
 *
 * A drawable is a window, drawn on the rio window's image (libdraw's screen),
 * or a pixmap, which is its own image (xs_pixmap.c).  xs_target says which
 * image, where the drawable's (0,0) is on it, and what may be touched.
 */

Image*
xs_target(Drawable d, Point *org, Rectangle *clip)
{
	xs_win *w;
	Image *pm;
	int ax, ay, x0, y0, x1, y1;

	pm = xs_pixmap_image(d);
	if(pm != nil){
		*org = pm->r.min;
		*clip = pm->r;
		return pm;
	}
	w = xs_win_find(d);
	if(w == nil)
		return nil;
	xs_win_abs(w, &ax, &ay);
	org->x = ax;
	org->y = ay;
	if(!w->mapped){
		*clip = Rect(0, 0, 0, 0);
		return screen;
	}
	xs_win_visible(w, &x0, &y0, &x1, &y1);
	*clip = Rect(x0, y0, x1, y1);
	return screen;
}

void
xs_clipbegin(Image *dst, Rectangle c)
{
	replclipr(dst, 0, c);
}

void
xs_clipend(Image *dst)
{
	replclipr(dst, 0, dst->r);
}

/*
 * The source image for a pixel on dst.  On a depth-1 pixmap a pixel is a bit,
 * set or clear, so 1 paints white (set) and 0 black, whatever TrueColor
 * would make of them.
 */
Image*
xs_ink(Image *dst, unsigned long pixel)
{
	if(dst->depth == 1)
		return allocimage(xs_dpy, Rect(0, 0, 1, 1), GREY1, 1,
			(pixel & 1) ? DWhite : DBlack);
	return xs_colour(pixel);
}

/* a 1x1 replicated image of a TrueColor pixel */
Image*
xs_colour(unsigned long pixel)
{
	return allocimage(xs_dpy, Rect(0, 0, 1, 1), RGBA32, 1, (pixel << 8) | 0xFF);
}

/*
 * The background a window shows: its own, or for ParentRelative the first
 * ancestor's that is not, which is tiled from that ancestor's origin.  nil
 * for None, which X never paints.
 */
static xs_win*
bgowner(xs_win *w)
{
	while(w != nil && w->bgmode == XS_BGPARENT)
		w = w->parent;
	if(w == nil || w->bgmode == XS_BGNONE)
		return nil;
	return w;
}

/* paint r (absolute, already clipped) of dst with a pixel, or a pixmap tiled
 * from the absolute point org */
static void
paint(Image *dst, Rectangle r, unsigned long pixel, Pixmap pix, Point org)
{
	Image *pm, *c;

	if(Dx(r) <= 0 || Dy(r) <= 0)
		return;
	if(pix != None && (pm = xs_pixmap_image(pix)) != nil){
		replclipr(pm, 1, pm->r);
		xs_clipbegin(dst, r);
		draw(dst, r, pm, nil, addpt(pm->r.min, subpt(r.min, org)));
		xs_clipend(dst);
		replclipr(pm, 0, pm->r);
		return;
	}
	c = xs_ink(dst, pixel);
	if(c == nil)
		return;
	xs_clipbegin(dst, r);
	draw(dst, r, c, nil, ZP);
	xs_clipend(dst);
	freeimage(c);
}

/* the background over r, a rectangle in absolute coordinates; clipped to what
 * of w can be seen */
static void
paintbg(xs_win *w, Rectangle r)
{
	xs_win *o;
	Rectangle v;
	int x0, y0, x1, y1, ox, oy;

	if(!w->mapped || (o = bgowner(w)) == nil)
		return;
	xs_win_visible(w, &x0, &y0, &x1, &y1);
	v = Rect(x0, y0, x1, y1);
	if(!rectclip(&r, v))
		return;
	xs_win_abs(o, &ox, &oy);
	paint(screen, r, o->bg, o->bgpix, Pt(ox, oy));
}

/* fill part of a window with its background */
void
xs_cleararea(xs_win *w, int x, int y, unsigned int width, unsigned int height)
{
	int ax, ay;

	xs_win_abs(w, &ax, &ay);
	paintbg(w, Rect(ax + x, ay + y, ax + x + width, ay + y + height));
}

void
xs_clearwin(xs_win *w)
{
	xs_cleararea(w, 0, 0, w->w, w->h);
}

/*
 * The border: the ring between the outer rectangle and the inside, in the
 * border pixel or the border pixmap tiled from the window's origin as X tiles
 * it.  Only the part over r (absolute) that the parent shows is touched.
 */
static void
paintborder(xs_win *w, Rectangle r)
{
	Rectangle o, in, s[4];
	int ax, ay, x0, y0, x1, y1, i;

	if(w->bw == 0 || !w->mapped)
		return;
	xs_win_outer(w, &x0, &y0, &x1, &y1);
	o = Rect(x0, y0, x1, y1);
	if(!rectclip(&o, r))
		return;
	xs_win_abs(w, &ax, &ay);
	in = Rect(ax, ay, ax + w->w, ay + w->h);
	s[0] = Rect(o.min.x, o.min.y, o.max.x, in.min.y);	/* top */
	s[1] = Rect(o.min.x, in.max.y, o.max.x, o.max.y);	/* bottom */
	s[2] = Rect(o.min.x, in.min.y, in.min.x, in.max.y);	/* left */
	s[3] = Rect(in.max.x, in.min.y, o.max.x, in.max.y);	/* right */
	for(i = 0; i < 4; i++)
		if(rectclip(&s[i], o))
			paint(screen, s[i], w->bdpixel, w->bdpix, Pt(ax, ay));
}

void
xs_paintborder(xs_win *w)
{
	if(xs_win_viewable(w))
		paintborder(w, screen->r);
}

/*
 * What an X server does when part of the screen is uncovered, here done for
 * the absolute rectangle r below w: paint each viewable window's border and
 * background there, parents before children and children bottom first, and
 * queue an Expose for the part of each that r covers.  The windows' own
 * drawing then comes from their clients, in the order the events are read.
 */
void
xs_exposerect(xs_win *w, Rectangle r)
{
	xs_win *c;
	Rectangle in;
	int x0, y0, x1, y1, ax, ay;

	if(w == nil || !xs_win_viewable(w))
		return;
	xs_win_outer(w, &x0, &y0, &x1, &y1);
	if(!rectclip(&r, Rect(x0, y0, x1, y1)))
		return;
	paintborder(w, r);
	paintbg(w, r);
	xs_win_visible(w, &x0, &y0, &x1, &y1);
	in = r;
	if(rectclip(&in, Rect(x0, y0, x1, y1))){
		xs_win_abs(w, &ax, &ay);
		xs_event_exposerect(w, in.min.x - ax, in.min.y - ay, Dx(in), Dy(in));
	}
	for(c = w->first; c != nil; c = c->next)
		if(c->mapped)
			xs_exposerect(c, r);
}

/* all of w, its border included */
void
xs_exposetree(xs_win *w)
{
	int x0, y0, x1, y1;

	if(w == nil)
		return;
	xs_win_outer(w, &x0, &y0, &x1, &y1);
	xs_exposerect(w, Rect(x0, y0, x1, y1));
}

/* what w covered, outer rectangle, absolute: for exposing its parent after w
 * moves, shrinks, goes or is lowered */
Rectangle
xs_win_cover(xs_win *w)
{
	int x0, y0, x1, y1;

	xs_win_outer(w, &x0, &y0, &x1, &y1);
	return Rect(x0, y0, x1, y1);
}

int
XFillRectangle(Display *dpy, Drawable d, GC gc, int x, int y,
	unsigned int width, unsigned int height)
{
	Point org;
	Image *dst;
	Rectangle clip;
	Image *c;

	USED(dpy);
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	c = xs_ink(dst, gc->foreground);
	if(c == nil)
		return 0;
	xs_clipbegin(dst, clip);
	draw(dst, Rect(org.x + x, org.y + y, org.x + x + width, org.y + y + height),
		c, nil, ZP);
	xs_clipend(dst);
	freeimage(c);
	return 1;
}

int
XFillRectangles(Display *dpy, Drawable d, GC gc, XRectangle *rects, int n)
{
	int i;

	for(i = 0; i < n; i++)
		if(!XFillRectangle(dpy, d, gc, rects[i].x, rects[i].y,
		    rects[i].width, rects[i].height))
			return 0;
	return 1;
}

/* the outline is four one-pixel strips, so it works at any size */
int
XDrawRectangle(Display *dpy, Drawable d, GC gc, int x, int y,
	unsigned int width, unsigned int height)
{
	if(width == 0 || height == 0)
		return 1;
	if(!XFillRectangle(dpy, d, gc, x, y, width, 1)
	|| !XFillRectangle(dpy, d, gc, x, y + height - 1, width, 1)
	|| !XFillRectangle(dpy, d, gc, x, y, 1, height)
	|| !XFillRectangle(dpy, d, gc, x + width - 1, y, 1, height))
		return 0;
	return 1;
}

int
XDrawLine(Display *dpy, Drawable d, GC gc, int x1, int y1, int x2, int y2)
{
	Point org, p0, p1;
	Image *dst;
	Rectangle clip;
	Image *c;
	int radius;

	USED(dpy);
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	c = xs_ink(dst, gc->foreground);
	if(c == nil)
		return 0;
	/* X's width 1 is a one-pixel line: radius 0 */
	radius = gc->line_width > 0 ? gc->line_width - 1 : 0;
	p0 = Pt(org.x + x1, org.y + y1);
	p1 = Pt(org.x + x2, org.y + y2);
	xs_clipbegin(dst, clip);
	line(dst, p0, p1, 0, 0, radius, c, ZP);
	xs_clipend(dst);
	freeimage(c);
	return 1;
}
