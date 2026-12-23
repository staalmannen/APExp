#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <stdlib.h>
#include <string.h>

/* kencc warns about a parameter a cast does not use; a test does use it */
#define UNUSED(x)	if(x){}else{}

/*
 * The X display and font structures, built with the standard layout so that
 * the public macros (DisplayWidth, DefaultRootWindow, ...) and clients' field
 * accesses are right.  This file includes only the standard header, not libdraw,
 * so its names never meet libdraw's Display or Font.  The root window is id 1,
 * as in xs_win.c.
 */

/* the display clients hold (display.c) */
extern void	*xs_xdisplay(void);

#define XS_ROOT	1UL
#define XS_COLORMAP	0x20000001UL	/* outside the window id range */
#define XS_VISUALID	0x21UL

/*
 * One TrueColor visual, 8 bits a channel, as the pixels are packed everywhere
 * in the shim (xs_colour in draw.c): 0xRRGGBB.  The screen offers depth 24
 * with that visual, and depth 1 with none, for bitmaps.
 */
static Visual visual24 = {
	NULL, XS_VISUALID, TrueColor, 0xFF0000, 0x00FF00, 0x0000FF, 8, 256
};
static Depth depths[] = {
	{ 24, 1, &visual24 },
	{ 1, 0, NULL },
};

/*
 * The default X resources, from stock rio's palette, so Xt, Xaw and Motif
 * programs look like rio's own windows.  Rio's source is not in this tree;
 * the values are rio's as set in rio/wind.c and rio/rio.c:
 *	text background		white			cols[BACK]
 *	text			black			cols[TEXT]
 *	selected text		#CCCCCC			cols[HIGH]
 *	active border		DGreygreen #55AAAA	titlecol
 *	inactive border		DPalegreygreen #9EEEEE	lighttitlecol
 * Check them against /sys/src/cmd/rio on the machine; this is the only place
 * they are set.  A theme-aware rio would replace this string at open time.
 */
static char rio_resources[] =
	"*background:\t#FFFFFF\n"
	"*foreground:\t#000000\n"
	"*borderColor:\t#55AAAA\n"
	"*highlightColor:\t#55AAAA\n"
	"*selectColor:\t#CCCCCC\n"
	"*selectBackground:\t#CCCCCC\n"
	"*selectForeground:\t#000000\n"
	"*troughColor:\t#9EEEEE\n"
	/* Xaw's text widgets in their Unicode mode (MultiSrc/MultiSink, font
	 * sets, XwcLookupString): the 8-bit mode is Latin-1, as on any X
	 * server, and Plan 9's text is UTF-8 -- so this is the site default a
	 * UTF-8 X installation sets in its app-defaults */
	"*international:\ttrue\n";

static ScreenFormat formats[2];

void*
xs_newxdisplay(int width, int height)
{
	struct _XDisplay *d;
	Screen *s;

	/*
	 * The full libX11 display structure (imported Xlibint.h), not only its
	 * public prefix: the resource manager and the context manager, imported
	 * from libX11, use db, flags, context_db and free_funcs.
	 */
	d = calloc(1, sizeof *d);
	s = calloc(1, sizeof *s);
	if(d == NULL || s == NULL){
		free(d);
		free(s);
		return NULL;
	}
	d->free_funcs = calloc(1, sizeof(_XFreeFuncRec));
	if(d->free_funcs == NULL){
		free(d);
		free(s);
		return NULL;
	}
	s->display = (Display*)d;
	s->root = XS_ROOT;
	s->width = width;
	s->height = height;
	s->root_depth = 24;
	s->white_pixel = 0xFFFFFF;
	s->black_pixel = 0;
	s->max_maps = 1;
	s->min_maps = 1;
	s->root_visual = &visual24;
	s->cmap = XS_COLORMAP;
	s->ndepths = 2;
	s->depths = depths;
	s->mwidth = width * 254 / 960;	/* 96 dpi, in millimetres */
	s->mheight = height * 254 / 960;
	s->backing_store = NotUseful;
	s->save_unders = False;
	s->root_input_mask = 0;
	d->screens = s;
	d->nscreens = 1;
	d->default_screen = 0;
	d->display_name = ":0";
	d->vendor = "APExp xshim (libdraw)";
	d->proto_major_version = 11;
	d->proto_minor_version = 0;
	d->fd = -1;
	d->max_request_size = 65535;
	d->xdefaults = rio_resources;
	/*
	 * What ImUtil.c builds an XImage from: little-endian, a depth-24 pixel
	 * in 32 bits (0x00RRGGBB, as libdraw's XRGB32 lays it out), a bitmap
	 * LSB first in 32-bit units, every scanline padded to 32 bits.
	 */
	formats[0].depth = 1;
	formats[0].bits_per_pixel = 1;
	formats[0].scanline_pad = 32;
	formats[1].depth = 24;
	formats[1].bits_per_pixel = 32;
	formats[1].scanline_pad = 32;
	d->pixmap_format = formats;
	d->nformats = 2;
	d->byte_order = LSBFirst;
	d->bitmap_unit = 32;
	d->bitmap_pad = 32;
	d->bitmap_bit_order = LSBFirst;
	return d;
}

/*
 * The screen's default GC, which DefaultGC names: made once the display is
 * open, since a GC needs a drawable.  X's defaults (foreground 0,
 * background 1), as the server's would be.
 */
void
xs_defaultgc(void *dpy)
{
	struct _XDisplay *d;

	d = dpy;
	if(d == NULL || d->screens == NULL || d->screens[0].default_gc != NULL)
		return;
	d->screens[0].default_gc = XCreateGC((Display*)d, d->screens[0].root, 0, NULL);
}

/*
 * The event queue is event.c's, but QLength(dpy) is a macro that reads the
 * Display's own qlen, and a client may test it instead of calling XPending:
 * Tk's unix backend does, before every XNextEvent.  event.c reports each
 * change here so the two agree.
 */
void
xs_setqlen(void *dpy, int n)
{
	struct _XDisplay *d;

	d = dpy;
	if(d != NULL)
		d->qlen = n;
}

/* rio resized the window: the screen's size follows it */
void
xs_resizexdisplay(void *dpy, int width, int height)
{
	struct _XDisplay *d;

	d = dpy;
	if(d == NULL || d->screens == NULL)
		return;
	d->screens[0].width = width;
	d->screens[0].height = height;
	d->screens[0].mwidth = width * 254 / 960;
	d->screens[0].mheight = height * 254 / 960;
}

/*
 * A font, with the standard layout; the metrics the shim knows are filled in.
 * Its one property is FONT, the XLFD it resolved to (xs_xlfd.c), which is how
 * Xaw's text widgets find a font's name; nil leaves it without properties.
 */
void*
xs_newfont(XID fid, int ascent, int descent, int width, char *xlfd, int *widths)
{
	XFontStruct *fs;
	XFontProp *fp;
	int i, w;

	fs = calloc(1, sizeof *fs);
	if(fs == NULL)
		return NULL;
	fs->fid = fid;
	fs->ascent = ascent;
	fs->descent = descent;
	fs->min_char_or_byte2 = 0;
	fs->max_char_or_byte2 = 255;
	fs->default_char = ' ';
	fs->max_bounds.ascent = ascent;
	fs->max_bounds.descent = descent;
	fs->max_bounds.width = width;
	fs->max_bounds.rbearing = width;
	fs->min_bounds = fs->max_bounds;
	/*
	 * The name's charset says how many bytes a character takes (xs_xlfd.c)
	 * and the structure has to agree, since a client reads the one to
	 * decide and the other to index: an iso10646 font is rows 0-255 of
	 * columns 0-255, the BMP, measured through XTextWidth16 and so with no
	 * per-character table (65536 of them, and the font's subfonts loaded to
	 * fill it).  A one-byte font carries the 256 widths it was given, which
	 * is what X's per_char is for and what a client measuring a byte at a
	 * time believes: with it nil, Tk took every Latin-1 character to be
	 * max_bounds wide, right only for a monospaced font.
	 */
	if(xlfd != NULL && strstr(xlfd, "iso10646") != NULL){
		fs->min_byte1 = 0;
		fs->max_byte1 = 255;
	}else if(widths != NULL && (fs->per_char = calloc(256, sizeof(XCharStruct))) != NULL){
		for(i = 0; i < 256; i++){
			w = widths[i];
			fs->per_char[i].width = w;
			fs->per_char[i].rbearing = w;
			fs->per_char[i].ascent = ascent;
			fs->per_char[i].descent = descent;
			if(w > fs->max_bounds.width)
				fs->max_bounds.width = fs->max_bounds.rbearing = w;
			if(w > 0 && (fs->min_bounds.width == 0 || w < fs->min_bounds.width))
				fs->min_bounds.width = fs->min_bounds.rbearing = w;
		}
	}
	if(xlfd != NULL && xs_xdisplay() != NULL && (fp = calloc(1, sizeof *fp)) != NULL){
		fp->name = XA_FONT;
		fp->card32 = XInternAtom(xs_xdisplay(), xlfd, False);
		fs->properties = fp;
		fs->n_properties = 1;
	}
	return fs;
}

Bool
XGetFontProperty(XFontStruct *fs, Atom atom, unsigned long *value)
{
	int i;

	if(fs == NULL)
		return False;
	for(i = 0; i < fs->n_properties; i++)
		if(fs->properties[i].name == atom){
			*value = fs->properties[i].card32;
			return True;
		}
	return False;
}

/* the structure and its properties, made by xs_newfont (xs_font.c's XFreeFont) */
void
xs_freefontstruct(void *v)
{
	XFontStruct *fs;

	fs = v;
	if(fs == NULL)
		return;
	free(fs->properties);
	free(fs->per_char);
	free(fs);
}

XID
xs_fontfid(void *fs)
{
	return fs != NULL ? ((XFontStruct*)fs)->fid : None;
}

/*
 * The Xlib functions that the standard macros of the same stem stand beside.
 * Each reads the standard display structure, as the macros do.
 */
int
XDefaultScreen(Display *dpy)
{
	return ((struct _XDisplay*)dpy)->default_screen;
}

Window
XDefaultRootWindow(Display *dpy)
{
	return ScreenOfDisplay(dpy, DefaultScreen(dpy))->root;
}

Screen*
XDefaultScreenOfDisplay(Display *dpy)
{
	return ScreenOfDisplay(dpy, DefaultScreen(dpy));
}

/*
 * The function form of ConnectionNumber, which was declared and not
 * defined.  xshim has no connection, so it is -1, as XOpenDisplay sets it:
 * xfile's forked reader closes it, and close(-1) is a harmless EBADF.
 */
int
XConnectionNumber(Display *dpy)
{
	return ConnectionNumber(dpy);
}

Colormap
XDefaultColormap(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->cmap;
}

Colormap
XDefaultColormapOfScreen(Screen *s)
{
	return s->cmap;
}

int
XDefaultDepth(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->root_depth;
}

int
XDefaultDepthOfScreen(Screen *s)
{
	return s->root_depth;
}

Visual*
XDefaultVisual(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->root_visual;
}

Visual*
XDefaultVisualOfScreen(Screen *s)
{
	return s->root_visual;
}

GC
XDefaultGC(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->default_gc;
}

GC
XDefaultGCOfScreen(Screen *s)
{
	return s->default_gc;
}

int
XDisplayWidth(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->width;
}

int
XDisplayHeight(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->height;
}

unsigned long
XBlackPixel(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->black_pixel;
}

unsigned long
XWhitePixel(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr)->white_pixel;
}

/* the resource string Xt reads at start-up: rio's palette (see above) */
char*
XResourceManagerString(Display *dpy)
{
	return ((struct _XDisplay*)dpy)->xdefaults;
}

/* there is one screen, and its resources are the display's */
char*
XScreenResourceString(Screen *screen)
{
	UNUSED(screen);
	return NULL;
}

/* the display name: the one asked for, else $DISPLAY, else the shim's own */
char*
XDisplayName(const char *name)
{
	char *e;

	if(name != NULL && *name != '\0')
		return (char*)name;
	e = getenv("DISPLAY");
	if(e != NULL && *e != '\0')
		return e;
	return ":0";
}

Display*
XDisplayOfScreen(Screen *s)
{
	return s->display;
}

int
XScreenNumberOfScreen(Screen *s)
{
	struct _XDisplay *d;

	d = (struct _XDisplay*)s->display;
	return (int)(s - d->screens);
}

long
XMaxRequestSize(Display *dpy)
{
	return ((struct _XDisplay*)dpy)->max_request_size;
}

/* no requests go anywhere, but the serial still counts, for clients that
 * compare it */
unsigned long
XNextRequest(Display *dpy)
{
	return ++((struct _XDisplay*)dpy)->request;
}

/*
 * The serial an event carries: the last request the server had processed
 * when it made the event.  Xt drops a SelectionClear whose serial is older
 * than the XNextRequest it took the selection at, so an event stamped 0 is
 * ignored.
 *
 * And it has to COUNT, because the requests themselves never do: X's
 * NextRequest(dpy) is the macro `request + 1`, which a client reads
 * before a call and then expects every event that call causes to meet.
 * Tk's WaitForConfigureNotify takes it before XMoveResizeWindow and waits
 * for a ConfigureNotify with a serial >= it -- and a serial of `request`,
 * one short, made every resize of a toplevel wait out Tk's two-second
 * timeout and give up.  So each event takes the next number, which is
 * what it would have had if the call that caused it had been counted.
 */
unsigned long
xs_serial(void)
{
	struct _XDisplay *d;

	d = (struct _XDisplay*)xs_xdisplay();
	if(d == NULL)
		return 0;
	d->last_request_read = ++d->request;
	return d->request;
}

int*
XListDepths(Display *dpy, int scr, int *count)
{
	Screen *s;
	int *d, i;

	s = ScreenOfDisplay(dpy, scr);
	d = malloc(s->ndepths * sizeof *d);
	if(d == NULL){
		*count = 0;
		return NULL;
	}
	for(i = 0; i < s->ndepths; i++)
		d[i] = s->depths[i].depth;
	*count = s->ndepths;
	return d;
}

Status
XMatchVisualInfo(Display *dpy, int scr, int depth, int class, XVisualInfo *vi)
{
	Screen *s;
	Visual *v;

	s = ScreenOfDisplay(dpy, scr);
	v = s->root_visual;
	if(depth != s->root_depth || class != v->class)
		return 0;
	vi->visual = v;
	vi->visualid = v->visualid;
	vi->screen = scr;
	vi->depth = depth;
	vi->class = v->class;
	vi->red_mask = v->red_mask;
	vi->green_mask = v->green_mask;
	vi->blue_mask = v->blue_mask;
	vi->colormap_size = v->map_entries;
	vi->bits_per_rgb = v->bits_per_rgb;
	return 1;
}
