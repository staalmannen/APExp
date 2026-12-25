/*
 * xshim_p.h -- private to the xshim implementation.  It uses libdraw, so the
 * including file must include <draw.h> first.
 */
#include <xshim_types.h>
#include "xs_clip.h"
#include "xs_win.h"

/* the one display, set by XOpenDisplay */
extern Display	*xs_dpy;

/*
 * XOpenDisplay (display.c), for the files here that open it themselves
 * (XkbOpenDisplay in xs_key.c).  In these libdraw files `Display' is
 * libdraw's name, so the X display comes back typed as one, as display.c
 * itself declares it; it is only ever handed back to the client.  Without
 * this the call is implicit int, and a 64-bit pointer returns truncated.
 */
extern Display	*XOpenDisplay(char *name);

/* set by eresized when rio resizes the window; the expose events are made on
 * the next read (event.c) */
extern int	xs_expose;

/* a 1x1 image of a TrueColor pixel, from draw.c; the caller frees it */
extern Image	*xs_colour(unsigned long pixel);

/* where a drawable is: the image it is drawn on (screen for a window, its own
 * for a pixmap), its origin there, and the rectangle its drawing may reach
 * (empty for an unmapped window).  nil if d is neither. */
extern Image	*xs_target(Drawable d, Point *org, Rectangle *clip);

/* the source image for a pixel on dst, which may be a depth-1 pixmap (draw.c) */
extern Image	*xs_ink(Image *dst, unsigned long pixel);

/* the source a GC's fill style draws with on dst, the absolute origin of its
 * pattern, the source point for an absolute anchor, and its release (draw.c) */
enum { XS_GCOWN = 1, XS_GCUNREPL = 2 };	/* *how: free it, or un-replicate it */
extern Image	*xs_gcsrc(Image *dst, GC gc, Point org, Point *torg, int *how);
extern Point	xs_gcsp(Image *src, Point at, Point torg);
extern void	xs_gcdone(Image *src, int how);

/* the image behind a pixmap id, or nil if d is not a pixmap (xs_pixmap.c) */
extern Image	*xs_pixmap_image(Drawable d);

/* clip all drawing on dst to c, and back to the whole of dst */
extern void	xs_clipbegin(Image *dst, Rectangle c);
extern void	xs_clipend(Image *dst);

/*
 * What a drawing on a window may touch, as rectangles (draw.c): the window's
 * visible rectangle less its mapped children (unless the GC says
 * IncludeInferiors), less every mapped sibling stacked above it or above an
 * ancestor, and inside the GC's clip region.  xs_clipnext sets the image's
 * clip to each in turn and restores it after the last:
 *	xs_clipset(&cl, dst, d, gc, org, clip);
 *	while(xs_clipnext(&cl))
 *		draw(...);
 */
enum { XS_NCLIP = 64 };
typedef struct xs_cliplist xs_cliplist;
struct xs_cliplist {
	Image		*dst;
	int		n, i;
	Rectangle	r[XS_NCLIP];
};
extern void	xs_clipset(xs_cliplist *cl, Image *dst, Drawable d, GC gc, Point org,
			Rectangle clip);
extern void	xs_clipwin(xs_cliplist *cl, xs_win *w, Rectangle clip, int inferiors);
extern int	xs_clipnext(xs_cliplist *cl);
/* draw() through the GC's pixmap clip mask, if it has one (draw.c) */
extern void	xs_maskdraw(Image *dst, Rectangle r, Image *src, Point p, GC gc,
			Point org);

/* clear w to its background pixel (draw.c) */
extern void	xs_clearwin(xs_win *w);
extern void	xs_cleararea(xs_win *w, int x, int y, unsigned int width,
			unsigned int height);

/* queue an Expose for w if it selects one (event.c): all of it, or a part */
extern void	xs_event_expose(xs_win *w);
extern void	xs_event_exposerect(xs_win *w, int x, int y, int width, int height);

/* the server's side of an exposure (draw.c): paint borders and backgrounds
 * of the viewable windows under the absolute rectangle r, below and including
 * w, and queue their Exposes; all of w; and the border alone */
extern void	xs_exposerect(xs_win *w, Rectangle r);
extern void	xs_exposetree(xs_win *w);
extern void	xs_paintborder(xs_win *w);
extern Rectangle	xs_win_cover(xs_win *w);

/* the env-gated traces to fd 2 (display.c) */
extern int	xs_traceflag(char *name, int *cache);
extern int	xs_wmtrace(void);
extern int	xs_nofill(void);	/* XS_NOFILL: top-levels keep their size */
extern int	xs_drawtrace(void);

/* the window-manager policy (window.c): a top-level fills the rio window */
extern int	xs_prop_has(xs_win *w, Atom name);
extern void	xs_wm_refill(void);

/* queue a PropertyNotify for w if it selects PropertyChangeMask (event.c) */
extern void	xs_event_property(xs_win *w, Atom atom, int state);

/* queue a Map/Unmap/Destroy/ConfigureNotify about w to whoever selects it (event.c) */
extern void	xs_event_struct(xs_win *w, int type);
extern void	xs_event_visibility(xs_win *w);
extern void	xs_event_vanish(xs_win *w);
extern void	xs_event_create(xs_win *w);
extern int	xs_emask;	/* Ekeyboard|Emouse, or 0 when this process could not open /dev/mouse */
extern void	xs_event_copyexpose(Drawable d, Rectangle sr, Rectangle avail,
			Point dp, int major);

/* queue an event as it is, for events X delivers whatever the mask (event.c) */
extern void	xs_event_queue(XEvent *e);
extern int	xs_sel_answer(Window to, XEvent *e);
extern void	xs_sel_poll(void);
extern char	*xs_snarffile;

/* the keycode and modifier state a rune arrives as (xs_key.c) */
extern void	xs_key_fromrune(Rune r, unsigned int *keycode, unsigned int *state);
extern Rune	xs_keyrune(XKeyEvent *e, KeySym *keysym);

/* the X display clients hold, as opposed to libdraw's (display.c) */
extern void	*xs_xdisplay(void);
extern void	xs_xerror(int code, int major, unsigned long resource);	/* xs_misc.c */
extern void	xs_setqlen(void *dpy, int n);	/* keep QLength(dpy) true, xs_xdisplay.c */
extern unsigned long	xs_serial(void);

/* the region and clip functions the GC code calls (xs_region.c, xs_gc.c) */
extern Region	XCreateRegion(void);
extern int	XDestroyRegion(Region rgn);
extern int	XUnionRectWithRegion(XRectangle *rect, Region src, Region dst);
extern int	XCopyRegion(Region src, Region dst);
extern int	XSetClipMask(Display *d, GC gc, Pixmap pixmap);

/* cursors (xs_cursor.c): ids are XS_CURSOR | the X cursor-font shape, or
 * XS_CURSOR | a serial number above 0xFFFF for the others */
#define XS_CURSOR	0x30000000UL
extern void	xs_cursor_track(Point p);	/* the pointer is at p: show its cursor */
extern void	xs_setcursor(xs_win *w, XID c);
extern void	xs_cursor_grab(XID c);
