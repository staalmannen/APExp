#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * More drawing: points, polylines, segments, polygons, plane copies and
 * bitmaps from data -- the calls Xaw and Xmu make beyond those in draw.c.
 * Each works as draw.c's do: offset into the drawable, clipped to what of it
 * is visible, in the GC's foreground.
 */

/* Xlib.h is not included here (libdraw owns Display), so the Xlib calls this
 * file makes are declared for it */
Pixmap	XCreatePixmap(Display*, Drawable, unsigned int, unsigned int, unsigned int);
int	XFreePixmap(Display*, Pixmap);
int	XDrawLine(Display*, Drawable, GC, int, int, int, int);

#define CoordModeOrigin		0
#define CoordModePrevious	1
#define EvenOddRule		0

/* the points, absolute on dst, with CoordModePrevious resolved */
static Point*
abspoints(XPoint *pts, int n, int mode, Point org)
{
	Point *p;
	int i;

	p = malloc(n * sizeof *p);
	if(p == nil)
		return nil;
	for(i = 0; i < n; i++){
		p[i] = Pt(pts[i].x, pts[i].y);
		if(mode == CoordModePrevious && i > 0)
			p[i] = addpt(p[i], p[i - 1]);
	}
	for(i = 0; i < n; i++)
		p[i] = addpt(p[i], org);
	return p;
}

int
XDrawPoints(Display *dpy, Drawable d, GC gc, XPoint *pts, int n, int mode)
{
	xs_cliplist cl;
	Point org, torg, *p;
	Image *dst, *c;
	Rectangle clip;
	int i, how;

	USED(dpy);
	if(n <= 0)
		return 1;
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	if((c = xs_gcsrc(dst, gc, org, &torg, &how)) == nil)
		return 0;
	if((p = abspoints(pts, n, mode, org)) == nil){
		xs_gcdone(c, how);
		return 0;
	}
	xs_clipset(&cl, dst, d, gc, org, clip);
	while(xs_clipnext(&cl)){
		for(i = 0; i < n; i++)
			draw(dst, Rect(p[i].x, p[i].y, p[i].x + 1, p[i].y + 1), c, nil,
				xs_gcsp(c, p[i], torg));
	}
	free(p);
	xs_gcdone(c, how);
	return 1;
}

int
XDrawPoint(Display *dpy, Drawable d, GC gc, int x, int y)
{
	XPoint pt;

	pt.x = x;
	pt.y = y;
	return XDrawPoints(dpy, d, gc, &pt, 1, CoordModeOrigin);
}

/* X's width 0 and 1 are both a one-pixel line, libdraw's radius 0 */
static int
radius(GC gc)
{
	return gc->line_width > 1 ? gc->line_width - 1 : 0;
}

int
XDrawLines(Display *dpy, Drawable d, GC gc, XPoint *pts, int n, int mode)
{
	xs_cliplist cl;
	Point org, torg, *p;
	Image *dst, *c;
	Rectangle clip;
	int how;

	USED(dpy);
	if(n <= 0)
		return 1;
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	if((c = xs_gcsrc(dst, gc, org, &torg, &how)) == nil)
		return 0;
	if((p = abspoints(pts, n, mode, org)) == nil){
		xs_gcdone(c, how);
		return 0;
	}
	xs_clipset(&cl, dst, d, gc, org, clip);
	while(xs_clipnext(&cl)){
		if(n == 1)
			draw(dst, Rect(p[0].x, p[0].y, p[0].x + 1, p[0].y + 1), c, nil,
				xs_gcsp(c, p[0], torg));
		else
			poly(dst, p, n, Endsquare, Endsquare, radius(gc), c,
				xs_gcsp(c, p[0], torg));
	}
	free(p);
	xs_gcdone(c, how);
	return 1;
}

int
XDrawSegments(Display *dpy, Drawable d, GC gc, XSegment *segs, int n)
{
	int i;

	for(i = 0; i < n; i++)
		if(!XDrawLine(dpy, d, gc, segs[i].x1, segs[i].y1, segs[i].x2, segs[i].y2))
			return 0;
	return 1;
}

/* the shape hint only lets a server go faster; libdraw fills any polygon */
int
XFillPolygon(Display *dpy, Drawable d, GC gc, XPoint *pts, int n, int shape,
	int mode)
{
	xs_cliplist cl;
	Point org, torg, *p;
	Image *dst, *c;
	Rectangle clip;
	int how;

	USED(dpy);
	USED(shape);
	if(n < 3)
		return 1;
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	if((c = xs_gcsrc(dst, gc, org, &torg, &how)) == nil)
		return 0;
	if((p = abspoints(pts, n, mode, org)) == nil){
		xs_gcdone(c, how);
		return 0;
	}
	xs_clipset(&cl, dst, d, gc, org, clip);
	while(xs_clipnext(&cl)){
		/* libdraw's wind: 1 is even-odd, ~0 non-zero winding */
		fillpoly(dst, p, n, gc->fill_rule == EvenOddRule ? 1 : ~0, c,
			xs_gcsp(c, p[0], torg));
	}
	free(p);
	xs_gcdone(c, how);
	return 1;
}

/*
 * A depth-1 mask of one plane of a rectangle of src: set where the pixel has
 * the plane's bit.  A bitmap's one plane is itself and is used as it is;
 * a depth-24 source is read back and tested pixel by pixel.  The mask's
 * (0,0) is the rectangle's corner.
 */
static Image*
planemask(Image *si, Rectangle r, unsigned long plane, int *own)
{
	Image *m;
	uchar *in, *out;
	int w, h, x, y, ibpl, obpl;
	ulong pix;

	*own = 0;
	if(si->depth == 1)
		return si;
	if(si->depth != 24)
		return nil;
	w = Dx(r);
	h = Dy(r);
	ibpl = 3 * w;
	obpl = (w + 7) / 8;
	in = malloc(ibpl * h);
	out = malloc(obpl * h);
	m = allocimage(xs_dpy, Rect(0, 0, w, h), GREY1, 0, DBlack);
	if(in == nil || out == nil || m == nil
	|| unloadimage(si, r, in, ibpl * h) < 0){
		free(in);
		free(out);
		if(m != nil)
			freeimage(m);
		return nil;
	}
	memset(out, 0, obpl * h);
	for(y = 0; y < h; y++)
		for(x = 0; x < w; x++){
			/* RGB24 is stored blue, green, red */
			pix = in[y*ibpl + 3*x] | in[y*ibpl + 3*x + 1] << 8
				| in[y*ibpl + 3*x + 2] << 16;
			if(pix & plane)
				out[y*obpl + x/8] |= 0x80 >> (x % 8);
		}
	loadimage(m, m->r, out, obpl * h);
	free(in);
	free(out);
	*own = 1;
	return m;
}

/*
 * XCopyPlane: where the source's plane is set the destination gets the GC's
 * foreground, elsewhere its background -- which is how a bitmap becomes
 * a picture in two colours (Xaw's Label, Toggle and menu marks).
 */
int
XCopyPlane(Display *dpy, Drawable src, Drawable dst, GC gc, int sx, int sy,
	unsigned int width, unsigned int height, int dx, int dy,
	unsigned long plane)
{
	xs_cliplist cl;
	Image *si, *di, *m, *fg, *bg;
	Point so, dorg, mp;
	Rectangle sclip, dclip, r, sr;
	int own;

	USED(dpy);
	si = xs_target(src, &so, &sclip);
	di = xs_target(dst, &dorg, &dclip);
	if(si == nil || di == nil || width == 0 || height == 0)
		return 0;
	sr = Rect(so.x + sx, so.y + sy, so.x + sx + width, so.y + sy + height);
	if(gc->graphics_exposures)	/* as XCopyArea, xs_pixmap.c */
		xs_event_copyexpose(dst, sr, sclip, Pt(dx, dy), 63);	/* X_CopyPlane */
	if(!rectclip(&sr, si->r))
		return 1;
	m = planemask(si, sr, plane, &own);
	if(m == nil)
		return 0;
	mp = own ? ZP : sr.min;
	r = Rect(dorg.x + dx, dorg.y + dy, dorg.x + dx + Dx(sr), dorg.y + dy + Dy(sr));
	fg = xs_ink(di, gc->foreground);
	bg = xs_ink(di, gc->background);
	if(fg != nil && bg != nil){
		xs_clipset(&cl, di, dst, gc, dorg, dclip);
		while(xs_clipnext(&cl)){
			draw(di, r, bg, nil, ZP);
			draw(di, r, fg, m, mp);
		}
	}
	if(fg != nil)
		freeimage(fg);
	if(bg != nil)
		freeimage(bg);
	if(own)
		freeimage(m);
	return 1;
}

/* X bitmap data is least significant bit first; libdraw's GREY1 is most */
static uchar
revbits(uchar b)
{
	b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
	b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
	b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
	return b;
}

/*
 * A depth-1 pixmap from X bitmap data (rows padded to a byte, least
 * significant bit first), a set bit becoming 'on' and a clear one 'off'.
 */
static Pixmap
bitmap(Display *dpy, Drawable d, char *data, unsigned int width,
	unsigned int height, int on, int off)
{
	Pixmap p;
	Image *im;
	uchar *buf, b;
	int i, n;

	p = XCreatePixmap(dpy, d, width, height, 1);
	if(p == None)
		return None;
	im = xs_pixmap_image(p);
	n = (width + 7) / 8 * height;
	buf = malloc(n);
	if(buf == nil){
		XFreePixmap(dpy, p);
		return None;
	}
	for(i = 0; i < n; i++){
		b = revbits(data[i]);
		buf[i] = (on ? b : 0) | (off ? ~b & 0xFF : 0);
	}
	loadimage(im, im->r, buf, n);
	free(buf);
	return p;
}

Pixmap
XCreateBitmapFromData(Display *dpy, Drawable d, char *data, unsigned int width,
	unsigned int height)
{
	return bitmap(dpy, d, data, width, height, 1, 0);
}

/* bitmap data drawn in two colours on a pixmap of the given depth; at depth 1
 * the colours are bits, so fg 0 and bg 1 give the inverse */
Pixmap
XCreatePixmapFromBitmapData(Display *dpy, Drawable d, char *data,
	unsigned int width, unsigned int height, unsigned long fg,
	unsigned long bg, unsigned int depth)
{
	Pixmap bm, p;
	Image *bi, *pi, *f, *b;

	if(depth == 1)
		return bitmap(dpy, d, data, width, height, fg & 1, bg & 1);
	bm = bitmap(dpy, d, data, width, height, 1, 0);
	if(bm == None)
		return None;
	p = XCreatePixmap(dpy, d, width, height, depth);
	bi = xs_pixmap_image(bm);
	pi = xs_pixmap_image(p);
	if(p == None || pi == nil){
		XFreePixmap(dpy, bm);
		return None;
	}
	f = xs_ink(pi, fg);
	b = xs_ink(pi, bg);
	if(f != nil && b != nil){
		draw(pi, pi->r, b, nil, ZP);
		draw(pi, pi->r, f, bi, ZP);
	}
	if(f != nil)
		freeimage(f);
	if(b != nil)
		freeimage(b);
	XFreePixmap(dpy, bm);
	return p;
}
