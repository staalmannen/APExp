#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

/*
 * XGetImage and XPutImage, the XImage half (draw.c holds the libdraw half,
 * moving XRGB32 pixels).  The image structure and its pixel functions are
 * libX11's own ImUtil.c; the display's pixmap formats (xs_xdisplay.c) give
 * it 32 bits per pixel at depth 24 and 1 at depth 1.  Pixels go through
 * XGetPixel and XPutPixel one at a time, which serves every format ImUtil
 * knows and is fast enough for the icons, cursors and widget pieces that
 * toolkits move this way.
 */

extern int	xs_readrgb(Drawable, int, int, int, int, unsigned char*, int*);
extern int	xs_writergb(Drawable, GC, int, int, int, int, unsigned char*);
extern int	xs_drawdepth(Drawable);

/* libX11 keeps this in PutImage.c, whose XPutImage is the wire protocol */
int
_XReverse_Bytes(unsigned char *bpt, int nb)
{
	unsigned char c;
	int i;

	for(; nb > 0; nb--, bpt++){
		c = 0;
		for(i = 0; i < 8; i++)
			if(*bpt & (1 << i))
				c |= 0x80 >> i;
		*bpt = c;
	}
	return 0;
}

static unsigned long
rgbat(unsigned char *p)
{
	return (unsigned long)p[2] << 16 | (unsigned long)p[1] << 8 | p[0];
}

/* read w*h of d into dest at (dx,dy); NULL on failure */
static XImage*
readinto(Display *dpy, Drawable d, int x, int y, unsigned int w, unsigned int h,
	unsigned long plane, XImage *dest, int dx, int dy)
{
	unsigned char *buf, *p;
	unsigned long v;
	unsigned int i, j;
	int depth;

	if(dpy == NULL)
		return NULL;
	buf = malloc(4 * (size_t)w * h);
	if(buf == NULL)
		return NULL;
	if(!xs_readrgb(d, x, y, w, h, buf, &depth)){
		free(buf);
		return NULL;
	}
	for(j = 0; j < h; j++)
		for(i = 0; i < w; i++){
			p = buf + 4 * ((size_t)j * w + i);
			v = rgbat(p);
			if(depth == 1)
				v = v != 0;
			XPutPixel(dest, dx + i, dy + j, v & plane);
		}
	free(buf);
	return dest;
}

XImage*
XGetImage(Display *dpy, Drawable d, int x, int y, unsigned int w, unsigned int h,
	unsigned long plane, int format)
{
	XImage *img;
	int depth;
	size_t n;

	depth = xs_drawdepth(d);
	if(depth == 0 || w == 0 || h == 0)
		return NULL;
	img = XCreateImage(dpy, DefaultVisual(dpy, DefaultScreen(dpy)), depth,
		depth == 1 && format == XYPixmap ? XYBitmap : format, 0, NULL, w, h, 32, 0);
	if(img == NULL)
		return NULL;
	n = (size_t)img->bytes_per_line * h;
	if(format == XYPixmap)
		n *= depth;
	img->data = calloc(1, n ? n : 1);
	if(img->data == NULL || readinto(dpy, d, x, y, w, h, plane, img, 0, 0) == NULL){
		XDestroyImage(img);
		return NULL;
	}
	return img;
}

XImage*
XGetSubImage(Display *dpy, Drawable d, int x, int y, unsigned int w, unsigned int h,
	unsigned long plane, int format, XImage *dest, int dx, int dy)
{
	(void)format;
	if(dest == NULL)
		return NULL;
	return readinto(dpy, d, x, y, w, h, plane, dest, dx, dy);
}

/*
 * A bitmap image (depth 1, any format) is drawn as X draws an XYBitmap:
 * the GC's foreground for 1 and background for 0 -- which on a bitmap
 * drawable, where the pixels are bits, is just the bits.
 */
int
XPutImage(Display *dpy, Drawable d, GC gc, XImage *img, int sx, int sy, int dx,
	int dy, unsigned int w, unsigned int h)
{
	unsigned char *buf, *p;
	unsigned long v;
	unsigned int i, j;
	int ddepth, ok;
	XGCValues gv;

	if(img == NULL || gc == NULL)
		return BadValue;
	/* xshim's GC is not libX11's _XGC: ask for the two pixels */
	if(!XGetGCValues(dpy, gc, GCForeground | GCBackground, &gv))
		return BadGC;
	if(sx < 0){ dx -= sx; w += sx; sx = 0; }
	if(sy < 0){ dy -= sy; h += sy; sy = 0; }
	if(sx + (int)w > img->width)
		w = img->width > sx ? img->width - sx : 0;
	if(sy + (int)h > img->height)
		h = img->height > sy ? img->height - sy : 0;
	if((int)w <= 0 || (int)h <= 0)
		return Success;
	ddepth = xs_drawdepth(d);
	if(ddepth == 0)
		return BadDrawable;
	buf = malloc(4 * (size_t)w * h);
	if(buf == NULL)
		return BadAlloc;
	for(j = 0; j < h; j++)
		for(i = 0; i < w; i++){
			v = XGetPixel(img, sx + i, sy + j);
			if(img->depth == 1)
				v = v ? gv.foreground : gv.background;
			if(ddepth == 1)
				v = (v & 1) ? 0xFFFFFF : 0;
			p = buf + 4 * ((size_t)j * w + i);
			p[0] = v;
			p[1] = v >> 8;
			p[2] = v >> 16;
			p[3] = 0xFF;
		}
	ok = xs_writergb(d, gc, dx, dy, w, h, buf);
	free(buf);
	return ok ? Success : BadDrawable;
}
