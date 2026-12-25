#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"
#include "xs_region.h"

/*
 * Drawing.  A GC holds a TrueColor pixel (0xRRGGBB).  libdraw draws from an
 * image, so each call makes a 1x1 replicated image of the foreground and frees
 * it afterwards.  Each drawing is offset into its window and clipped to what
 * of the window can be seen: its visible rectangle less its children and the
 * siblings stacked above it (xs_clipset), and the bounding box of the GC's
 * clip region.  A clip-mask PIXMAP is not applied yet.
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

extern int	XClipBox(Region, XRectangle*);

#define max(a, b)	((a) > (b) ? (a) : (b))
#define min(a, b)	((a) < (b) ? (a) : (b))

/*
 * Take s out of the list: each rectangle it overlaps becomes the up to four
 * pieces around it.  A list that would overflow keeps the rectangle whole,
 * drawing too much rather than too little -- this window's own pixels then
 * land on whatever covers it, which its next exposure repairs.
 */
static void
subtract(xs_cliplist *cl, Rectangle s)
{
	Rectangle in[XS_NCLIP], r, p[4];
	int n, i, j, k;

	if(Dx(s) <= 0 || Dy(s) <= 0)
		return;
	n = cl->n;
	memmove(in, cl->r, n * sizeof in[0]);
	cl->n = 0;
	for(i = 0; i < n; i++){
		r = in[i];
		if(!rectXrect(r, s)){
			cl->r[cl->n++] = r;
			continue;
		}
		k = 0;
		if(s.min.y > r.min.y)	/* above */
			p[k++] = Rect(r.min.x, r.min.y, r.max.x, s.min.y);
		if(s.max.y < r.max.y)	/* below */
			p[k++] = Rect(r.min.x, s.max.y, r.max.x, r.max.y);
		if(s.min.x > r.min.x)	/* left, in the band */
			p[k++] = Rect(r.min.x, max(r.min.y, s.min.y), s.min.x,
				min(r.max.y, s.max.y));
		if(s.max.x < r.max.x)	/* right, in the band */
			p[k++] = Rect(s.max.x, max(r.min.y, s.min.y), r.max.x,
				min(r.max.y, s.max.y));
		if(cl->n + k + (n - i - 1) > XS_NCLIP){
			cl->r[cl->n++] = r;	/* no room: keep it whole */
			continue;
		}
		for(j = 0; j < k; j++)
			cl->r[cl->n++] = p[j];
	}
}

static Rectangle
outerof(xs_win *c)
{
	int x0, y0, x1, y1;

	xs_win_outer(c, &x0, &y0, &x1, &y1);
	return Rect(x0, y0, x1, y1);
}

/* clip (absolute) less w's children and less what is stacked above w */
void
xs_clipwin(xs_cliplist *cl, xs_win *w, Rectangle clip, int inferiors)
{
	xs_win *a, *c;

	cl->dst = screen;
	cl->i = 0;
	cl->n = 0;
	if(Dx(clip) <= 0 || Dy(clip) <= 0)
		return;
	cl->r[cl->n++] = clip;
	if(!inferiors)
		for(c = w->first; c != nil; c = c->next)
			if(c->mapped)
				subtract(cl, outerof(c));
	for(a = w; a->parent != nil; a = a->parent)
		for(c = a->next; c != nil; c = c->next)
			if(c->mapped)
				subtract(cl, outerof(c));
}

void
xs_clipset(xs_cliplist *cl, Image *dst, Drawable d, GC gc, Point org, Rectangle clip)
{
	xs_win *w;
	xs_clip *cm;
	XRectangle b;
	Rectangle g;
	int i, n;

	w = dst == screen ? xs_win_find(d) : nil;
	if(w != nil)
		xs_clipwin(cl, w, clip, gc != nil && gc->subwindow_mode == IncludeInferiors);
	else{
		cl->i = 0;
		cl->n = 0;
		if(Dx(clip) > 0 && Dy(clip) > 0)
			cl->r[cl->n++] = clip;
	}
	cl->dst = dst;
	/* the box of the GC's clip region; xs_maskdraw does the rest */
	if(gc != nil && gc->clip_mask != None
	&& (cm = xs_clip_get(gc->clip_mask)) != nil && cm->type == XS_CLIP_REGION
	&& cm->value.region != nil){
		XClipBox(cm->value.region, &b);
		g = rectaddpt(Rect(b.x, b.y, b.x + b.width, b.y + b.height),
			Pt(org.x + gc->clip_x_origin, org.y + gc->clip_y_origin));
		n = 0;
		for(i = 0; i < cl->n; i++)
			if(rectclip(&cl->r[i], g))
				cl->r[n++] = cl->r[i];
		cl->n = n;
	}
}

int
xs_clipnext(xs_cliplist *cl)
{
	if(cl->i >= cl->n){
		if(cl->n > 0)
			replclipr(cl->dst, 0, cl->dst->r);
		return 0;
	}
	replclipr(cl->dst, 0, cl->r[cl->i++]);
	return 1;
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

/* paint r (absolute, already clipped to w) with a pixel, or a pixmap tiled
 * from the absolute point org, leaving w's children and whatever is stacked
 * above w alone, as the server paints only what of w can be seen */
static void
paint(xs_win *w, Rectangle r, unsigned long pixel, Pixmap pix, Point org)
{
	xs_cliplist cl;
	Image *pm, *c;

	if(Dx(r) <= 0 || Dy(r) <= 0)
		return;
	if(pix != None && (pm = xs_pixmap_image(pix)) != nil){
		replclipr(pm, 1, pm->r);
		xs_clipwin(&cl, w, r, 0);
		while(xs_clipnext(&cl))
			draw(screen, r, pm, nil, addpt(pm->r.min, subpt(r.min, org)));
		replclipr(pm, 0, pm->r);
		return;
	}
	c = xs_ink(screen, pixel);
	if(c == nil)
		return;
	xs_clipwin(&cl, w, r, 0);
	while(xs_clipnext(&cl))
		draw(screen, r, c, nil, ZP);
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
	if(xs_drawtrace())
		fprint(2, "xshim-draw: bg w=0x%lux abs %d,%d %dx%d pixel=%06lux\n",
			(ulong)w->id, r.min.x, r.min.y, Dx(r), Dy(r), o->bg & 0xFFFFFF);
	paint(w, r, o->bg, o->bgpix, Pt(ox, oy));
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
			paint(w, s[i], w->bdpixel, w->bdpix, Pt(ax, ay));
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

/*
 * draw() for a request that the GC's clip mask applies to: only where the
 * pixmap has a 1, or where the region is, with the GC's clip origin added.
 * org is the drawable's origin in dst, as xs_target gives it.  xs_clipset has
 * cut everything to the region's box, so only one with holes needs a mask.
 */
void
xs_maskdraw(Image *dst, Rectangle r, Image *src, Point p, GC gc, Point org)
{
	xs_clip *cm;
	Image *m, *tmp;
	Point mp;
	XRectangle b;
	uchar *bits;
	int bpl;

	m = tmp = nil;
	if(gc != nil && gc->clip_mask != None && (cm = xs_clip_get(gc->clip_mask)) != nil){
		mp = Pt(r.min.x - org.x - gc->clip_x_origin,
			r.min.y - org.y - gc->clip_y_origin);
		if(cm->type == XS_CLIP_PIXMAP)
			m = xs_pixmap_image(cm->value.pixmap);
		else if((bits = xs_region_bits(cm->value.region, &bpl)) != nil){
			XClipBox(cm->value.region, &b);
			tmp = allocimage(xs_dpy, Rect(0, 0, b.width, b.height), GREY1, 0, DBlack);
			if(tmp != nil){
				loadimage(tmp, tmp->r, bits, bpl*b.height);
				mp = subpt(mp, Pt(b.x, b.y));
				m = tmp;
			}
			free(bits);
		}
	}
	if(m == nil)
		draw(dst, r, src, nil, p);
	else
		gendraw(dst, r, src, p, m, mp);
	if(tmp != nil)
		freeimage(tmp);
}

int
XFillRectangle(Display *dpy, Drawable d, GC gc, int x, int y,
	unsigned int width, unsigned int height)
{
	xs_cliplist cl;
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
	xs_clipset(&cl, dst, d, gc, org, clip);
	while(xs_clipnext(&cl)){
		xs_maskdraw(dst, r, c, xs_gcsp(c, r.min, torg), gc, org);
	}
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

/*
 * X's outline of (x, y, w, h) runs THROUGH the corner points (x, y) and
 * (x+w, y+h), so a thin one covers w+1 by h+1 pixels, and w == 0 is a
 * vertical line, not nothing.  A wide line is centred on that path with
 * mitred corners, which for a rectangle is an outer box less an inner
 * one.  This used to draw w by h and skip a zero side, so Tk's
 * one-pixel-wide canvas rectangle (canvas-23.x) vanished.
 */
int
XDrawRectangle(Display *dpy, Drawable d, GC gc, int x, int y,
	unsigned int width, unsigned int height)
{
	int lw, half, ox0, oy0, ox1, oy1, ix0, iy0, ix1, iy1;

	lw = gc->line_width > 1 ? gc->line_width : 1;
	half = lw / 2;
	ox0 = x - half;
	oy0 = y - half;
	ox1 = x + (int)width - half + lw;
	oy1 = y + (int)height - half + lw;
	ix0 = ox0 + lw;
	iy0 = oy0 + lw;
	ix1 = x + (int)width - half;
	iy1 = y + (int)height - half;
	if(ix0 >= ix1 || iy0 >= iy1)
		return XFillRectangle(dpy, d, gc, ox0, oy0, ox1 - ox0, oy1 - oy0);
	if(!XFillRectangle(dpy, d, gc, ox0, oy0, ox1 - ox0, lw)
	|| !XFillRectangle(dpy, d, gc, ox0, iy1, ox1 - ox0, oy1 - iy1)
	|| !XFillRectangle(dpy, d, gc, ox0, iy0, lw, iy1 - iy0)
	|| !XFillRectangle(dpy, d, gc, ix1, iy0, ox1 - ix1, iy1 - iy0))
		return 0;
	return 1;
}

int
XDrawLine(Display *dpy, Drawable d, GC gc, int x1, int y1, int x2, int y2)
{
	xs_cliplist cl;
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
	xs_clipset(&cl, dst, d, gc, org, clip);
	while(xs_clipnext(&cl)){
		line(dst, p0, p1, 0, 0, radius, c, xs_gcsp(c, p0, torg));
	}
	xs_gcdone(c, how);
	return 1;
}

/*
 * The libdraw half of XGetImage and XPutImage (xs_image.c holds the XImage
 * half): pixels move as XRGB32, the bytes b,g,r,x of a 0x00RRGGBB pixel, so
 * a depth-1 drawable reads back as 0x000000 and 0xFFFFFF and takes white for
 * 1.  The rectangle is relative to the drawable and must lie inside it, as
 * X's BadMatch asks; 1 on success.
 */
int
xs_readrgb(Drawable d, int x, int y, int w, int h, uchar *buf, int *depth)
{
	Image *src, *tmp;
	Point org;
	Rectangle clip, r, all;
	xs_win *win;

	if(w <= 0 || h <= 0 || (src = xs_target(d, &org, &clip)) == nil)
		return 0;
	r = Rect(org.x + x, org.y + y, org.x + x + w, org.y + y + h);
	if(src == screen){
		if((win = xs_win_find(d)) == nil)
			return 0;
		all = Rect(org.x, org.y, org.x + win->w, org.y + win->h);
		*depth = 24;
	}else{
		all = src->r;
		*depth = src->depth == 1 ? 1 : 24;
	}
	if(r.min.x < all.min.x || r.min.y < all.min.y || r.max.x > all.max.x
	|| r.max.y > all.max.y)
		return 0;
	tmp = allocimage(xs_dpy, Rect(0, 0, w, h), XRGB32, 0, DBlack);
	if(tmp == nil)
		return 0;
	draw(tmp, tmp->r, src, nil, r.min);
	if(unloadimage(tmp, tmp->r, buf, 4*w*h) < 0){
		freeimage(tmp);
		return 0;
	}
	freeimage(tmp);
	return 1;
}

/* draw a w*h XRGB32 buffer at (x,y) on d, clipped as any drawing on d is */
int
xs_writergb(Drawable d, GC gc, int x, int y, int w, int h, uchar *buf)
{
	xs_cliplist cl;
	Image *dst, *tmp;
	Point org;
	Rectangle clip, r;

	if(w <= 0 || h <= 0)
		return 1;
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	tmp = allocimage(xs_dpy, Rect(0, 0, w, h), XRGB32, 0, DBlack);
	if(tmp == nil)
		return 0;
	if(loadimage(tmp, tmp->r, buf, 4*w*h) < 0){
		freeimage(tmp);
		return 0;
	}
	r = Rect(org.x + x, org.y + y, org.x + x + w, org.y + y + h);
	xs_clipset(&cl, dst, d, gc, org, clip);
	while(xs_clipnext(&cl))
		xs_maskdraw(dst, r, tmp, ZP, gc, org);
	freeimage(tmp);
	return 1;
}

/* the depth of a drawable: 1 for a bitmap, 24 otherwise, 0 if none */
int
xs_drawdepth(Drawable d)
{
	Image *pm;

	if((pm = xs_pixmap_image(d)) != nil)
		return pm->depth == 1 ? 1 : 24;
	return xs_win_find(d) != nil ? 24 : 0;
}
