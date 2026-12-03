#include <X11/Xlibint.h>
#include <stdlib.h>
#include <string.h>

/*
 * The X display and font structures, built with the standard layout so that
 * the public macros (DisplayWidth, DefaultRootWindow, ...) and clients' field
 * accesses are right.  This file includes only the standard header, not libdraw,
 * so its names never meet libdraw's Display or Font.  The root window is id 1,
 * as in xs_win.c.
 */

#define XS_ROOT	1UL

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
	"*troughColor:\t#9EEEEE\n";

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
	return d;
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
}

/* a font, with the standard layout; the metrics the shim knows are filled in */
void*
xs_newfont(XID fid, int ascent, int descent)
{
	XFontStruct *fs;

	fs = calloc(1, sizeof *fs);
	if(fs == NULL)
		return NULL;
	fs->fid = fid;
	fs->ascent = ascent;
	fs->descent = descent;
	fs->min_char_or_byte2 = 0;
	fs->max_char_or_byte2 = 255;
	return fs;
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
	(void)screen;
	return NULL;
}
