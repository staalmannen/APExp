#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * Drawing.  A GC holds a TrueColor pixel (0xRRGGBB).  libdraw draws from an
 * image, so each call makes a 1x1 replicated image of the foreground and frees
 * it afterwards.  Each drawing is offset into its window and clipped to the
 * window's visible rectangle.  The GC's own clip mask is not applied yet.
 * The fill style picks the source: see xs_gcsrc.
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

/*
 * The source a GC draws with, by its fill style.  FillSolid is the
 * foreground.  FillTiled is the tile pixmap itself, replicated for the
 * call.  FillStippled is the foreground where the stipple is 1 and
 * transparent where it is 0, built as an RGBA32 image so that every
 * primitive -- draw, line, poly, fillpoly, string -- takes it as an ordinary
 * source and the alpha does the masking.  FillOpaqueStippled is the same
 * with the background where it is 0.  A style whose pixmap is missing draws
 * solid, as X's default tile is a pixmap of the foreground.
 *
 * *torg is the absolute point the pattern's (0,0) sits on: the drawable's
 * origin plus the GC's tile-stipple origin.  xs_gcsp gives the source point
 * to pass with an absolute anchor -- r.min for draw, p0 for line and poly,
 * the first point for fillpoly, the text's point for string -- since
 * libdraw aligns the source with that.  xs_gcdone releases what xs_gcsrc
 * gave.
 */
enum { Own = XS_GCOWN, Unrepl = XS_GCUNREPL };

static uchar*
bitsof(Image *i, int *bpl)
{
	uchar *b;
	int n;

	*bpl = (Dx(i->r) + 7) / 8;
	n = *bpl * Dy(i->r);
	b = malloc(n);
	if(b == nil)
		return nil;
	if(unloadimage(i, i->r, b, n) < 0){
		free(b);
		return nil;
	}
	return b;
}

/* a pixel as an RGBA32 value for dst: a depth-1 drawable's pixel is a bit */
static ulong
rgba(Image *dst, unsigned long pixel)
{
	if(dst->depth == 1)
		return (pixel & 1) ? 0xFFFFFFFF : 0x000000FF;
	return ((pixel & 0xFFFFFF) << 8) | 0xFF;
}

static Image*
stippled(Image *dst, Image *st, unsigned long fg, unsigned long bg, int opaque)
{
	Image *i;
	uchar *b, *d, *q;
	ulong f, k, v;
	int bpl, w, h, x, y;

	if((b = bitsof(st, &bpl)) == nil)
		return nil;
	w = Dx(st->r);
	h = Dy(st->r);
	d = malloc(4 * w * h);
	if(d == nil){
		free(b);
		return nil;
	}
	f = rgba(dst, fg);
	k = opaque ? rgba(dst, bg) : 0;	/* 0: transparent, premultiplied */
	q = d;
	for(y = 0; y < h; y++)
		for(x = 0; x < w; x++){
			v = (b[y*bpl + x/8] & (0x80 >> (x%8))) ? f : k;
			/* r8g8b8a8, stored little-endian: a, b, g, r */
			*q++ = v;
			*q++ = v >> 8;
			*q++ = v >> 16;
			*q++ = v >> 24;
		}
	free(b);
	i = allocimage(xs_dpy, Rect(0, 0, w, h), RGBA32, 1, DTransparent);
	if(i != nil)
		loadimage(i, i->r, d, 4 * w * h);
	free(d);
	return i;
}

Image*
xs_gcsrc(Image *dst, GC gc, Point org, Point *torg, int *how)
{
	Image *pm, *i;

	*torg = Pt(org.x + gc->ts_x_origin, org.y + gc->ts_y_origin);
	*how = Own;
	switch(gc->fill_style){
	case FillTiled:
		if(gc->tile != None && (pm = xs_pixmap_image(gc->tile)) != nil){
			replclipr(pm, 1, pm->r);
			*how = Unrepl;
			return pm;
		}
		break;
	case FillStippled:
	case FillOpaqueStippled:
		if(gc->stipple != None && (pm = xs_pixmap_image(gc->stipple)) != nil
		&& pm->depth == 1){
			i = stippled(dst, pm, gc->foreground, gc->background,
				gc->fill_style == FillOpaqueStippled);
			if(i != nil)
				return i;
		}
		break;
	}
	return xs_ink(dst, gc->foreground);
}

Point
xs_gcsp(Image *src, Point at, Point torg)
{
	return addpt(src->r.min, subpt(at, torg));
}

void
xs_gcdone(Image *src, int how)
{
	if(src == nil)
		return;
	if(how == Unrepl)
		replclipr(src, 0, src->r);
	else
		freeimage(src);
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
	Point org, torg;
	Image *dst;
	Rectangle clip, r;
	Image *c;
	int how;

	USED(dpy);
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	c = xs_gcsrc(dst, gc, org, &torg, &how);
	if(c == nil)
		return 0;
	r = Rect(org.x + x, org.y + y, org.x + x + width, org.y + y + height);
	xs_clipbegin(dst, clip);
	draw(dst, r, c, nil, xs_gcsp(c, r.min, torg));
	xs_clipend(dst);
	xs_gcdone(c, how);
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
	Point org, torg, p0, p1;
	Image *dst;
	Rectangle clip;
	Image *c;
	int radius, how;

	USED(dpy);
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	c = xs_gcsrc(dst, gc, org, &torg, &how);
	if(c == nil)
		return 0;
	/* X's width 1 is a one-pixel line: radius 0 */
	radius = gc->line_width > 0 ? gc->line_width - 1 : 0;
	p0 = Pt(org.x + x1, org.y + y1);
	p1 = Pt(org.x + x2, org.y + y2);
	xs_clipbegin(dst, clip);
	line(dst, p0, p1, 0, 0, radius, c, xs_gcsp(c, p0, torg));
	xs_clipend(dst);
	xs_gcdone(c, how);
	return 1;
}
