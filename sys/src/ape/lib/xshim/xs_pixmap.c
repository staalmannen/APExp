#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * Pixmaps: each is a libdraw image on the display, RGB24 for depth 24 and
 * GREY1 for depth 1 (bitmaps), so drawing into one is the same libdraw call as
 * drawing into a window, aimed at another image (xs_target in draw.c).  An id
 * is XS_PIXMAP plus a table index, outside the range window ids use.
 */
#define XS_PIXMAP	0x40000000UL

static Image	**pixmaps;
static ulong	npixmaps;

Image*
xs_pixmap_image(Drawable d)
{
	ulong i;

	if(d < XS_PIXMAP)
		return nil;
	i = d - XS_PIXMAP;
	if(i >= npixmaps)
		return nil;
	return pixmaps[i];
}

Pixmap
XCreatePixmap(Display *dpy, Drawable d, unsigned int width, unsigned int height,
	unsigned int depth)
{
	Image *im, **t;
	ulong i, n;

	USED(dpy);
	USED(d);
	if(width == 0 || height == 0 || (depth != 1 && depth != 24))
		return None;
	im = allocimage(xs_dpy, Rect(0, 0, width, height),
		depth == 1 ? GREY1 : RGB24, 0, DBlack);
	if(im == nil)
		return None;
	for(i = 0; i < npixmaps; i++)
		if(pixmaps[i] == nil)
			break;
	if(i == npixmaps){
		n = npixmaps ? npixmaps * 2 : 16;
		t = realloc(pixmaps, n * sizeof *t);
		if(t == nil){
			freeimage(im);
			return None;
		}
		memset(t + npixmaps, 0, (n - npixmaps) * sizeof *t);
		pixmaps = t;
		npixmaps = n;
	}
	pixmaps[i] = im;
	return XS_PIXMAP + i;
}

int
XFreePixmap(Display *dpy, Pixmap p)
{
	Image *im;

	USED(dpy);
	im = xs_pixmap_image(p);
	if(im == nil)
		return 0;
	freeimage(im);
	pixmaps[p - XS_PIXMAP] = nil;
	return 1;
}

/*
 * Between any two drawables.  With the GC's graphics_exposures set, the parts
 * whose source could not be read are reported (xs_event_copyexpose, event.c);
 * a window's parts obscured by a sibling are read as what is on the rio
 * window there, and so are not among them.
 */
int
XCopyArea(Display *dpy, Drawable src, Drawable dst, GC gc, int sx, int sy,
	unsigned int width, unsigned int height, int dx, int dy)
{
	xs_cliplist cl;
	Image *si, *di;
	Point so, dorg;
	Rectangle sclip, dclip;

	USED(dpy);
	si = xs_target(src, &so, &sclip);
	di = xs_target(dst, &dorg, &dclip);
	if(si == nil || di == nil)
		return 0;
	xs_clipset(&cl, di, dst, gc, dorg, dclip);
	while(xs_clipnext(&cl)){
		xs_maskdraw(di, Rect(dorg.x + dx, dorg.y + dy, dorg.x + dx + width, dorg.y + dy + height),
			si, Pt(so.x + sx, so.y + sy), gc, dorg);
	}
	if(gc != nil && gc->graphics_exposures)
		xs_event_copyexpose(dst, Rect(so.x + sx, so.y + sy, so.x + sx + width, so.y + sy + height),
			sclip, Pt(dx, dy), 62);	/* X_CopyArea */
	return 1;
}
