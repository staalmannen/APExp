#include <u.h>
#include <libc.h>
#include <draw.h>
#include <event.h>
#include <cursor.h>
#include "xshim_p.h"

/*
 * Cursors.  An X cursor becomes a libdraw Cursor: 16x16, a hot spot, and
 * two bit planes, `set' drawn black and `clr' drawn white.  An X cursor has
 * a foreground and a background colour instead, so each is kept as the two
 * planes it paints -- fg and bg -- and the libdraw planes are built from
 * whichever colour is dark and whichever is light.  XRecolorCursor only
 * rebuilds them.
 *
 * Font cursors (XCreateFontCursor, and glyph cursors from the cursor font)
 * are drawn here rather than read from a font: Plan 9 has no cursor font.
 * The shapes a toolkit actually asks for -- the text I-beam, the watch,
 * the crosshair, the resize arrows, the hand -- have a bitmap below; the
 * left pointer and anything unknown are rio's own arrow (esetcursor(nil)),
 * which is what X's default cursor looks like anyway.
 *
 * Which cursor shows is X's rule: the cursor defined on the window under
 * the pointer, else its parent's, and so on to the root; a pointer grab with
 * a cursor overrides it until the grab ends.  esetcursor is called only when
 * that changes.
 */

/* Xlib's XColor, which this file cannot include beside libdraw; the layout is
 * Xlib.h's own */
typedef struct XsColor XsColor;
struct XsColor {
	unsigned long	pixel;
	unsigned short	red, green, blue;
	char		flags;
	char		pad;
};

typedef struct Xcur Xcur;
struct Xcur {
	XID	id;
	uchar	fg[32];		/* the pixels painted in the foreground */
	uchar	bg[32];		/* and in the background */
	int	fgdark;		/* the colours, reduced to dark or light */
	int	bgdark;
	Point	hot;
	int	arrow;		/* rio's default arrow: no bitmap */
	Cursor	c;
	Xcur	*next;
};

static Xcur	*cursors;
static XID	nextid = 0x10000;	/* above any font cursor shape */
static XID	shown;			/* what esetcursor was last given */
static int	everset;
static XID	grabbed;		/* a pointer grab's cursor, or 0 */
static Point	lastp;

/*
 * The shapes, as 16 rows: X is the foreground.  The background (a one-pixel
 * outline, as X's cursor font masks are) is made from them.  h is the hot
 * spot.  Rows are 16 characters; a shorter one is padded with blanks.
 */
typedef struct Shape Shape;
struct Shape {
	int	xc[6];		/* the XC_ values that draw this, 0-terminated
				 * except that XC_X_cursor is 0, so -1 ends */
	int	hx, hy;
	char	*row[16];
};

static Shape shapes[] = {
	{ { 152, -1 }, 4, 8, {		/* XC_xterm */
		"",
		".XXX.XXX",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		"....X",
		".XXX.XXX",
	} },
	{ { 150, 26, -1 }, 7, 7, {	/* XC_watch, XC_clock */
		"",
		"..XXXXXXXXXXX",
		"..XXXXXXXXXXX",
		"...X.......X",
		"....X.....X",
		".....X...X",
		"......X.X",
		".......X",
		"......X.X",
		".....X...X",
		"....X..X..X",
		"...X..XXX..X",
		"..X.XXXXXXX.X",
		"..XXXXXXXXXXX",
		"..XXXXXXXXXXX",
	} },
	{ { 34, 30, 130, 90, 32, -1 }, 7, 7, {	/* crosshair, cross, tcross, plus, cross_reverse */
		"",
		".......X",
		".......X",
		".......X",
		".......X",
		".......X",
		"",
		".XXXXX...XXXXX",
		"",
		".......X",
		".......X",
		".......X",
		".......X",
		".......X",
	} },
	{ { 52, 120, 36, 66, -1 }, 7, 7, {	/* fleur, sizing, diamond_cross, iron_cross */
		"",
		".......X",
		"......XXX",
		".....XXXXX",
		".......X",
		"...X...X...X",
		"..XX...X...XX",
		".XXXXXXXXXXXXX",
		"..XX...X...XX",
		"...X...X...X",
		".......X",
		".....XXXXX",
		"......XXX",
		".......X",
	} },
	{ { 108, 70, 96, 110, 112, 50 }, 7, 7, {	/* sb_h_double_arrow, left/right_side, sb_left/right_arrow, exchange */
		"",
		"",
		"",
		"",
		"",
		"...X.......X",
		"..XX.......XX",
		".XXXXXXXXXXXXX",
		"..XX.......XX",
		"...X.......X",
	} },
	{ { 116, 42, 138, 16, 114, 106 }, 7, 7, {	/* sb_v_double_arrow, double_arrow, top/bottom_side, sb_up/down_arrow */
		"",
		".......X",
		"......XXX",
		".....XXXXX",
		".......X",
		".......X",
		".......X",
		".......X",
		".......X",
		".......X",
		".......X",
		".....XXXXX",
		"......XXX",
		".......X",
	} },
	{ { 134, 136, 12, 14, 144, 148 }, 7, 7, {	/* the corners and angles */
		"",
		".XXXXXXX",
		".XXXXXX",
		".XXXXX",
		".XXXXXX",
		".XX.XXXX",
		".X...XXXX",
		"......XXXX",
		".......XXXX...X",
		"........XXXX.XX",
		".........XXXXXX",
		"..........XXXXX",
		".........XXXXXX",
		"........XXXXXXX",
	} },
	{ { 58, 60, -1 }, 6, 1, {	/* hand1, hand2 */
		"",
		"......XX",
		".....XooX",
		".....XooX",
		".....XooXXX",
		".....XooXooXX",
		"..XX.XooXooXoXX",
		".XooXXooooooooX",
		".XoooXoooooooooX",
		"..XooooooooooooX",
		"..XoooooooooooX",
		"...XooooooooooX",
		"....XooooooooX",
		".....XooooooX",
		".....XXXXXXXX",
	} },
	{ { 0, 88, -1 }, 7, 7, {	/* X_cursor, pirate */
		"",
		".XX.........XX",
		".XXX.......XXX",
		"..XXX.....XXX",
		"...XXX...XXX",
		"....XXX.XXX",
		".....XXXXX",
		"......XXX",
		".....XXXXX",
		"....XXX.XXX",
		"...XXX...XXX",
		"..XXX.....XXX",
		".XXX.......XXX",
		".XX.........XX",
	} },
	{ { 38, 40, 128, 24, -1 }, 7, 7, {	/* dot, dotbox, target, circle */
		"",
		"",
		"",
		".....XXXXX",
		"....X.....X",
		"...X.......X",
		"...X..XXX..X",
		"...X..XXX..X",
		"...X..XXX..X",
		"...X.......X",
		"....X.....X",
		".....XXXXX",
	} },
};

static void
setbit(uchar *p, int x, int y)
{
	if(x >= 0 && x < 16 && y >= 0 && y < 16)
		p[2*y + x/8] |= 0x80 >> (x%8);
}

static int
getbit(uchar *p, int x, int y)
{
	if(x < 0 || x >= 16 || y < 0 || y >= 16)
		return 0;
	return (p[2*y + x/8] & (0x80 >> (x%8))) != 0;
}

/* the libdraw planes from the X ones: a dark colour is set, a light one clr;
 * where both planes paint, the foreground wins, as X draws it on top */
static void
build(Xcur *k)
{
	int i, f;

	memset(k->c.set, 0, sizeof k->c.set);
	memset(k->c.clr, 0, sizeof k->c.clr);
	for(i = 0; i < 32; i++){
		f = k->fg[i];
		if(k->fgdark)
			k->c.set[i] |= f;
		else
			k->c.clr[i] |= f;
		if(k->bgdark)
			k->c.set[i] |= k->bg[i] & ~f;
		else
			k->c.clr[i] |= k->bg[i] & ~f;
	}
	k->c.offset = Pt(-k->hot.x, -k->hot.y);
}

static Xcur*
newcur(XID id)
{
	Xcur *k;

	k = malloc(sizeof *k);
	if(k == nil)
		return nil;
	memset(k, 0, sizeof *k);
	k->id = id;
	k->fgdark = 1;		/* X's usual black on white */
	k->bgdark = 0;
	k->next = cursors;
	cursors = k;
	return k;
}

static Xcur*
findcur(XID id)
{
	Xcur *k;

	for(k = cursors; k != nil; k = k->next)
		if(k->id == id)
			return k;
	return nil;
}

static Shape*
findshape(unsigned int xc)
{
	int i, j;

	for(i = 0; i < nelem(shapes); i++)
		for(j = 0; j < nelem(shapes[i].xc); j++){
			if(shapes[i].xc[j] == (int)xc)
				return &shapes[i];
			if(shapes[i].xc[j] == -1)
				break;
		}
	return nil;
}

/* the shape's pixels: X is foreground, o is background (filled insides), and
 * every blank pixel next to a foreground one is background too -- the mask */
static void
drawshape(Xcur *k, Shape *s)
{
	int x, y, dx, dy, n;
	char *r;

	for(y = 0; y < 16; y++){
		r = s->row[y];
		if(r == nil)
			continue;
		n = strlen(r);
		for(x = 0; x < n && x < 16; x++)
			if(r[x] == 'X')
				setbit(k->fg, x, y);
			else if(r[x] == 'o')
				setbit(k->bg, x, y);
	}
	for(y = 0; y < 16; y++)
		for(x = 0; x < 16; x++){
			if(!getbit(k->fg, x, y))
				continue;
			for(dy = -1; dy <= 1; dy++)
				for(dx = -1; dx <= 1; dx++)
					if(!getbit(k->fg, x+dx, y+dy))
						setbit(k->bg, x+dx, y+dy);
		}
	k->hot = Pt(s->hx, s->hy);
}

/* the id is the shape itself, as before, so equal shapes share a cursor */
static Xcur*
fontcursor(unsigned int xc)
{
	Xcur *k;
	Shape *s;
	XID id;

	id = XS_CURSOR | xc;
	if((k = findcur(id)) != nil)
		return k;
	if((k = newcur(id)) == nil)
		return nil;
	s = findshape(xc);
	if(s == nil)
		k->arrow = 1;
	else{
		drawshape(k, s);
		build(k);
	}
	return k;
}

XID
XCreateFontCursor(Display *dpy, unsigned int shape)
{
	Xcur *k;

	USED(dpy);
	k = fontcursor(shape);
	return k != nil ? k->id : None;
}

static int
dark(XsColor *c)
{
	if(c == nil)
		return 1;
	/* luminance below half, with the usual weights */
	return (299L*c->red + 587L*c->green + 114L*c->blue) / 1000 < 0x8000;
}

/*
 * Glyph cursors: from the cursor font, which is what every toolkit passes
 * (Xmu's "FONT name index" form included), the source character IS the
 * shape.  A glyph from any other font has nothing here to draw it with and
 * gets the same treatment, which at worst is rio's arrow.
 */
XID
XCreateGlyphCursor(Display *dpy, XID sf, XID mf, unsigned int sc, unsigned int mc,
	XsColor *fg, XsColor *bg)
{
	Xcur *k, *f;

	USED(dpy);
	USED(sf);
	USED(mf);
	USED(mc);
	f = fontcursor(sc);
	if(f == nil || (k = newcur(XS_CURSOR | nextid++)) == nil)
		return None;
	memmove(k->fg, f->fg, sizeof k->fg);
	memmove(k->bg, f->bg, sizeof k->bg);
	k->hot = f->hot;
	k->arrow = f->arrow;
	k->fgdark = dark(fg);
	k->bgdark = bg != nil ? dark(bg) : 0;
	if(!k->arrow)
		build(k);
	return k->id;
}

/* the bits of a depth-1 pixmap, one per pixel, MSB first, as unloadimage
 * gives a GREY1 image's */
static uchar*
pixbits(Pixmap p, Rectangle *r, int *bpl)
{
	Image *i;
	uchar *b;
	int n;

	i = xs_pixmap_image(p);
	if(i == nil || i->depth != 1)
		return nil;
	*r = i->r;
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

static int
pixbit(uchar *b, int bpl, Rectangle r, int x, int y)
{
	if(x < 0 || y < 0 || x >= Dx(r) || y >= Dy(r))
		return 0;
	return (b[y*bpl + x/8] & (0x80 >> (x%8))) != 0;
}

/*
 * A pixmap cursor: where the mask is set, a source 1 is the foreground and
 * a 0 the background.  A cursor bigger than 16x16 is cut to the 16x16 square
 * that keeps the hot spot nearest its own place in it.
 */
XID
XCreatePixmapCursor(Display *dpy, Pixmap src, Pixmap mask, XsColor *fg, XsColor *bg,
	unsigned int hx, unsigned int hy)
{
	Xcur *k;
	uchar *sb, *mb;
	Rectangle sr, mr;
	int sbpl, mbpl, x, y, x0, y0, on;

	USED(dpy);
	sb = pixbits(src, &sr, &sbpl);
	if(sb == nil)
		return None;
	mb = nil;
	if(mask != None)
		mb = pixbits(mask, &mr, &mbpl);
	if((k = newcur(XS_CURSOR | nextid++)) == nil){
		free(sb);
		free(mb);
		return None;
	}
	x0 = 0;
	y0 = 0;
	if(Dx(sr) > 16 && (int)hx > 7)
		x0 = (int)hx - 7 < Dx(sr) - 16 ? (int)hx - 7 : Dx(sr) - 16;
	if(Dy(sr) > 16 && (int)hy > 7)
		y0 = (int)hy - 7 < Dy(sr) - 16 ? (int)hy - 7 : Dy(sr) - 16;
	for(y = 0; y < 16; y++)
		for(x = 0; x < 16; x++){
			on = mb != nil ? pixbit(mb, mbpl, mr, x0+x, y0+y)
				: (x0+x < Dx(sr) && y0+y < Dy(sr));
			if(!on)
				continue;
			if(pixbit(sb, sbpl, sr, x0+x, y0+y))
				setbit(k->fg, x, y);
			else
				setbit(k->bg, x, y);
		}
	free(sb);
	free(mb);
	k->hot = Pt((int)hx - x0, (int)hy - y0);
	k->fgdark = dark(fg);
	k->bgdark = bg != nil ? dark(bg) : 0;
	build(k);
	return k->id;
}

int
XRecolorCursor(Display *dpy, XID c, XsColor *fg, XsColor *bg)
{
	Xcur *k;

	USED(dpy);
	k = findcur(c);
	if(k == nil)
		return 0;
	k->fgdark = dark(fg);
	k->bgdark = dark(bg);
	if(!k->arrow)
		build(k);
	shown = ~(XID)0;	/* show it again, in its new colours */
	xs_cursor_track(lastp);
	return 1;
}

/* a font cursor stays (the id names a shape, and another XCreateFontCursor
 * of it returns the same id); the others are freed, and a window still
 * holding one falls back to its parent's, as a server would keep it until
 * the window let go */
int
XFreeCursor(Display *dpy, XID c)
{
	Xcur **kp, *k;

	USED(dpy);
	if((c & 0xFFFF0000UL) == XS_CURSOR)
		return 1;
	for(kp = &cursors; (k = *kp) != nil; kp = &k->next)
		if(k->id == c){
			*kp = k->next;
			free(k);
			break;
		}
	return 1;
}

/* the cursor the pointer shows at p (absolute) */
static XID
cursorat(Point p)
{
	xs_win *w;

	if(grabbed != 0)
		return grabbed;
	for(w = xs_win_at(p.x, p.y); w != nil; w = w->parent)
		if(w->cursor != 0)
			return w->cursor;
	return 0;
}

void
xs_cursor_track(Point p)
{
	XID id;
	Xcur *k;

	lastp = p;
	id = cursorat(p);
	if(everset && id == shown)
		return;
	everset = 1;
	shown = id;
	k = id != 0 ? findcur(id) : nil;
	if(k == nil || k->arrow)
		esetcursor(nil);
	else
		esetcursor(&k->c);
}

void
xs_setcursor(xs_win *w, XID c)
{
	if(w == nil)
		return;
	w->cursor = c;
	xs_cursor_track(lastp);
}

/* a pointer grab's cursor, or 0 when the grab ends or names none */
void
xs_cursor_grab(XID c)
{
	grabbed = c;
	xs_cursor_track(lastp);
}

int
XDefineCursor(Display *dpy, Window w, XID c)
{
	USED(dpy);
	xs_setcursor(xs_win_find(w), c);
	return 1;
}

int
XUndefineCursor(Display *dpy, Window w)
{
	USED(dpy);
	xs_setcursor(xs_win_find(w), 0);
	return 1;
}
