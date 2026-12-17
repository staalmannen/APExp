/*
 * xs_win.h -- the window tree.  Plain integers only, so the tree can be built
 * and tested on the host without libdraw.
 */
#include <xshim_types.h>

typedef struct xs_win xs_win;
typedef struct xs_prop xs_prop;

/* a window property: elements of 1, sizeof(short) or sizeof(long) bytes for
 * format 8, 16 or 32, as Xlib holds them in client memory */
struct xs_prop {
	Atom		name;
	Atom		type;
	int		format;
	unsigned long	nitems;
	unsigned char	*data;
	xs_prop		*next;
};
struct xs_win {
	XID		id;
	xs_win		*parent;
	xs_win		*first, *last;	/* children, bottom of the stack first */
	xs_win		*prev, *next;	/* siblings */
	xs_win		*allnext;	/* every window, for lookup */
	int		x, y;		/* top-left, relative to the parent */
	unsigned int	w, h;
	int		mapped;
	unsigned long	bg;		/* background pixel */
	long		mask;		/* the event mask from XSelectInput */
	xs_prop		*props;		/* its properties (xs_prop.c) */
	Pixmap		bgpix;		/* the background pixmap, or None: tiled
					 * instead of bg when set (draw.c) */
	/* appended for borders and server-side painting (draw.c) */
	unsigned int	bw;		/* border width: x,y is the border's
					 * top-left, the inside starts at bw,bw */
	unsigned long	bdpixel;	/* border pixel */
	Pixmap		bdpix;		/* border pixmap, or None */
	int		bgmode;		/* XS_BGPIXEL, XS_BGNONE, XS_BGPARENT */
	XID		cursor;		/* XDefineCursor's, or 0 for the parent's */
	/* appended for the window-manager policy (window.c, xs_wm_*) */
	int		override;	/* override-redirect: never managed */
};

/* a window's background: its pixel (or pixmap), none at all (never painted,
 * X's background None), or its parent's (ParentRelative) */
enum { XS_BGPIXEL, XS_BGNONE, XS_BGPARENT };

/* the root window: the rio window's rectangle, in display coordinates */
extern void	xs_win_setroot(int x, int y, unsigned int w, unsigned int h);
extern xs_win*	xs_win_root(void);
extern xs_win*	xs_win_find(XID id);
extern xs_win*	xs_win_all(void);
extern xs_win*	xs_win_create(xs_win *parent, int x, int y, unsigned int w,
			unsigned int h, unsigned long bg, long mask);
extern void	xs_win_destroy(xs_win *w);
extern void	xs_win_raise(xs_win *w, int top);
extern void	xs_win_abs(xs_win *w, int *ax, int *ay);
extern void	xs_win_visible(xs_win *w, int *x0, int *y0, int *x1, int *y1);
/* the same, for the window with its border: what it covers in its parent */
extern void	xs_win_outer(xs_win *w, int *x0, int *y0, int *x1, int *y1);
/* mapped, and so is every ancestor */
extern int	xs_win_viewable(xs_win *w);
extern xs_win*	xs_win_at(int ax, int ay);
extern void	xs_win_rel(xs_win *w, int ax, int ay, int *rx, int *ry);
extern xs_win*	xs_win_select(xs_win *w, long bit);
extern xs_win*	xs_win_focus(void);
extern void	xs_win_setfocus(xs_win *w);
/* move w to be the topmost child of p, at (x,y) in it */
extern void	xs_win_reparent(xs_win *w, xs_win *p, int x, int y);
