/*
 * xshim_p.h -- private to the xshim implementation.  It uses libdraw, so the
 * including file must include <draw.h> first.
 */
#include <xshim_types.h>
#include "xs_clip.h"
#include "xs_win.h"

/* the one display, set by XOpenDisplay */
extern Display	*xs_dpy;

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

/* the image behind a pixmap id, or nil if d is not a pixmap (xs_pixmap.c) */
extern Image	*xs_pixmap_image(Drawable d);

/* clip all drawing on dst to c, and back to the whole of dst */
extern void	xs_clipbegin(Image *dst, Rectangle c);
extern void	xs_clipend(Image *dst);

/* clear w to its background pixel (draw.c) */
extern void	xs_clearwin(xs_win *w);
extern void	xs_cleararea(xs_win *w, int x, int y, unsigned int width,
			unsigned int height);

/* queue an Expose for w if it selects one (event.c) */
extern void	xs_event_expose(xs_win *w);

/* queue a PropertyNotify for w if it selects PropertyChangeMask (event.c) */
extern void	xs_event_property(xs_win *w, Atom atom, int state);

/* queue a Map/Unmap/Destroy/ConfigureNotify about w to whoever selects it (event.c) */
extern void	xs_event_struct(xs_win *w, int type);

/* queue an event as it is, for events X delivers whatever the mask (event.c) */
extern void	xs_event_queue(XEvent *e);

/* the keycode and modifier state a rune arrives as (xs_key.c) */
extern void	xs_key_fromrune(Rune r, unsigned int *keycode, unsigned int *state);
extern Rune	xs_keyrune(XKeyEvent *e, KeySym *keysym);

/* the X display clients hold, as opposed to libdraw's (display.c) */
extern void	*xs_xdisplay(void);

/* the region and clip functions the GC code calls (xs_region.c, xs_gc.c) */
extern Region	XCreateRegion(void);
extern int	XDestroyRegion(Region rgn);
extern int	XUnionRectWithRegion(XRectangle *rect, Region src, Region dst);
extern int	XCopyRegion(Region src, Region dst);
extern int	XSetClipMask(Display *d, GC gc, Pixmap pixmap);
