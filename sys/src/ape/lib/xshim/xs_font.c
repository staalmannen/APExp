#include <u.h>
#include <libc.h>
#include <draw.h>
#include <xshim_types.h>
#include "xshim_p.h"

/* xs_xdisplay.c: the standard font structure */
extern void	*xs_newfont(XID fid, int ascent, int descent, int width);
extern XID	xs_fontfid(void *fs);

/*
 * Fonts, backed by libdraw's font support.  An X font id is an index into a
 * table of libdraw Fonts, plus one, so None (0) means "the default font".
 *
 * An X font name is handed to libdraw's openfont, which takes a Plan 9 font
 * file.  X names such as "fixed" or "-misc-fixed-..." are not Plan 9 files, so
 * they fall back to libdraw's default font.  That is the honest mapping for
 * now: the names are not translated, and any X font name gets the native one.
 */

static Font	**fonts;
static ulong	nfonts;

static XID
addfont(Font *f)
{
	ulong n, old;
	Font **t;

	old = nfonts;
	n = old ? old + 16 : 16;
	t = realloc(fonts, n * sizeof *t);
	if(t == nil)
		return None;
	memset(t + old, 0, (n - old) * sizeof *t);
	fonts = t;
	nfonts = n;
	fonts[old] = f;
	return old + 1;
}

/* the libdraw Font for an X font id; the default font for None */
static Font*
fontof(XID id)
{
	if(id == None || id > nfonts || fonts[id - 1] == nil)
		return xs_dpy->defaultfont;
	return fonts[id - 1];
}

XID
XLoadFont(Display *dpy, char *name)
{
	Font *f;

	USED(dpy);
	f = nil;
	if(name != nil && strcmp(name, "fixed") != 0)
		f = openfont(xs_dpy, name);
	if(f == nil)
		return None;
	return addfont(f);
}

/* a font structure with the standard layout (xs_xdisplay.c) */
void*
XLoadQueryFont(Display *dpy, char *name)
{
	Font *f;
	XID id;

	USED(dpy);
	id = XLoadFont(dpy, name);
	f = fontof(id);
	if(f == nil)
		return nil;
	return xs_newfont(id, f->ascent, f->height - f->ascent, f->width);
}

void*
XQueryFont(Display *dpy, XID id)
{
	Font *f;

	USED(dpy);
	f = fontof(id);
	if(f == nil)
		return nil;
	return xs_newfont(id, f->ascent, f->height - f->ascent, f->width);
}

/* the default font is libdraw's and is never freed */
int
XUnloadFont(Display *dpy, XID id)
{
	USED(dpy);
	if(id == None || id > nfonts || fonts[id - 1] == nil)
		return 0;
	freefont(fonts[id - 1]);
	fonts[id - 1] = nil;
	return 1;
}

int
XFreeFont(Display *dpy, void *fs)
{
	USED(dpy);
	if(fs != nil)
		free(fs);
	return 1;
}

/* X's y is the baseline; libdraw's point is the top of the text */
int
XDrawString(Display *dpy, Drawable d, GC gc, int x, int y, char *s, int n)
{
	Font *f;
	Image *c;
	Point org, p;
	Image *dst;
	Rectangle clip;

	USED(dpy);
	if((dst = xs_target(d, &org, &clip)) == nil)
		return 0;
	f = fontof(gc->font);
	if(f == nil)
		return 0;
	c = xs_ink(dst, gc->foreground);
	if(c == nil)
		return 0;
	p = Pt(org.x + x, org.y + y - f->ascent);
	xs_clipbegin(dst, clip);
	stringn(dst, p, c, ZP, f, s, n);
	xs_clipend(dst);
	freeimage(c);
	return 1;
}

int
XTextWidth(void *fs, char *s, int n)
{
	Font *f;
	char *buf;
	int w;

	f = fs != nil ? fontof(xs_fontfid(fs)) : xs_dpy->defaultfont;
	if(f == nil || s == nil)
		return 0;
	buf = malloc(n + 1);
	if(buf == nil)
		return 0;
	memmove(buf, s, n);
	buf[n] = 0;
	w = stringwidth(f, buf);
	free(buf);
	return w;
}
