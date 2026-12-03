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

/* fill part of a window with its background */
void
xs_cleararea(xs_win *w, int x, int y, unsigned int width, unsigned int height)
{
	Point org;
	Image *dst;
	Rectangle clip;
	Image *c;

	Image *pm;
	Rectangle r;

	if((dst = xs_target(w->id, &org, &clip)) == nil)
		return;
	r = Rect(org.x + x, org.y + y, org.x + x + width, org.y + y + height);
	/* a background pixmap is tiled from the window's origin, as X tiles it */
	if(w->bgpix != None && (pm = xs_pixmap_image(w->bgpix)) != nil){
		replclipr(pm, 1, pm->r);
		xs_clipbegin(dst, clip);
		draw(dst, r, pm, nil, Pt(pm->r.min.x + x, pm->r.min.y + y));
		xs_clipend(dst);
		replclipr(pm, 0, pm->r);
		return;
	}
	c = xs_ink(dst, w->bg);
	if(c == nil)
		return;
	xs_clipbegin(dst, clip);
	draw(dst, r, c, nil, ZP);
	xs_clipend(dst);
	freeimage(c);
}

void
xs_clearwin(xs_win *w)
{
	xs_cleararea(w, 0, 0, w->w, w->h);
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
