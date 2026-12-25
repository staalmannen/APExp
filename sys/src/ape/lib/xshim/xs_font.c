#include <u.h>
#include <libc.h>
#include <draw.h>
#include <xshim_types.h>
#include "xshim_p.h"

/* xs_xdisplay.c: the standard font structure */
extern void	*xs_newfont(XID fid, int ascent, int descent, int width, char *xlfd, int *widths);
extern XID	xs_fontfid(void *fs);
extern void	xs_freefontstruct(void *fs);

/* xs_xlfd.c: X font names to native font files */
extern char	*xs_fontpath(char *name);
extern char	*xs_fontxlfd(char *name);

/*
 * Fonts, backed by libdraw's.  An X font id is an index into a table of
 * libdraw Fonts, plus one, so None (0) means "the default font".
 *
 * An X name is resolved to a Plan 9 font file by xs_xlfd.c, which knows what
 * /lib/font/bit holds: "fixed" is fixed/unicode.6x13.font, an XLFD asking for
 * 14-pixel bold helvetica gets the nearest bold lucidasans, and so on.  A name
 * that resolves to nothing fails, as in X, and the caller decides; but "fixed"
 * and "variable" never fail -- if the catalogue has nothing for them they are
 * the display's default font -- because Xt's last resort is "fixed", and a
 * client that cannot get it gives up entirely.
 */

static Font	**fonts;
static char	**names;	/* the XLFD each id was loaded as, or nil */
static ulong	nfonts;

/*
 * The open files.  Reading a font and measuring it takes a hundred messages to
 * the file server, and Tk loads and frees one for every widget with a font of
 * its own, so ids of one file share it, and the last few that nobody uses any
 * more stay open.
 */
typedef struct Kept Kept;
struct Kept {
	char	*path;
	Font	*f;
	int	refs;
	ulong	used;		/* when it was last let go */
	int	measured;
	int	widths[256];
};
enum { Nspare = 12 };		/* open and unused at most */

static Kept	**kept;
static int	nkept;
static ulong	keptclock;

static void
closekept(int i)
{
	Kept *k;

	k = kept[i];
	kept[i] = kept[--nkept];
	freefont(k->f);
	free(k->path);
	free(k);
}

/* takes path */
static Font*
getfont(char *path)
{
	Kept *k, **t;
	Font *f;
	int i;

	for(i = 0; i < nkept; i++)
		if(strcmp(kept[i]->path, path) == 0){
			kept[i]->refs++;
			free(path);
			return kept[i]->f;
		}
	f = openfont(xs_dpy, path);
	if(f == nil){
		free(path);
		return nil;
	}
	t = realloc(kept, (nkept + 1) * sizeof *t);
	if(t != nil)
		kept = t;
	k = t != nil? mallocz(sizeof *k, 1): nil;
	if(k == nil){
		freefont(f);
		free(path);
		return nil;
	}
	k->path = path;
	k->f = f;
	k->refs = 1;
	kept[nkept++] = k;
	return f;
}

static Kept*
keptof(Font *f)
{
	int i;

	for(i = 0; i < nkept; i++)
		if(kept[i]->f == f)
			return kept[i];
	return nil;
}

static void
putfont(Font *f)
{
	Kept *k;
	int i, n, old;

	k = keptof(f);
	if(k == nil)
		return;
	k->refs--;
	k->used = ++keptclock;
	n = 0;
	old = -1;
	for(i = 0; i < nkept; i++)
		if(kept[i]->refs == 0){
			n++;
			if(old < 0 || kept[i]->used < kept[old]->used)
				old = i;
		}
	if(n > Nspare)
		closekept(old);
}

/* before the display goes: every id with it */
void
xs_closefonts(void)
{
	ulong i;

	for(i = 0; i < nfonts; i++){
		fonts[i] = nil;
		names[i] = nil;
	}
	while(nkept > 0)
		closekept(nkept - 1);
}

/* the X core aliases that must not fail: see above */
static int
corealias(char *name)
{
	return strcmp(name, "fixed") == 0 || strcmp(name, "variable") == 0
		|| strcmp(name, "FIXED") == 0 || strcmp(name, "VARIABLE") == 0
		|| strcmp(name, "Fixed") == 0 || strcmp(name, "Variable") == 0
		/* the cursor font: Tk and Xmu load it by name and hand its id
		 * to XCreateGlyphCursor, which reads the shape from the source
		 * character and never the font -- so it only has to LOAD */
		|| strcmp(name, "cursor") == 0;
}

static XID
addfont(Font *f, char *xlfd)
{
	ulong n, old, i;
	Font **t;
	char **nt;

	for(i = 0; i < nfonts; i++)
		if(fonts[i] == nil)
			goto found;
	old = nfonts;
	n = old ? old + 16 : 16;
	t = realloc(fonts, n * sizeof *t);
	if(t == nil)
		return None;
	fonts = t;
	nt = realloc(names, n * sizeof *nt);
	if(nt == nil)
		return None;
	names = nt;
	memset(fonts + old, 0, (n - old) * sizeof *t);
	memset(names + old, 0, (n - old) * sizeof *nt);
	nfonts = n;
	i = old;
found:
	fonts[i] = f;
	names[i] = xlfd;
	return i + 1;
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
	char *path;

	USED(dpy);
	if(name == nil)
		return None;
	f = nil;
	path = xs_fontpath(name);
	if(path != nil)
		f = getfont(path);
	if(f == nil){
		if(!corealias(name))
			return None;
		f = xs_dpy->defaultfont;	/* never freed: see XUnloadFont */
	}
	return addfont(f, xs_fontxlfd(name));
}

/* a font structure with the standard layout (xs_xdisplay.c) */
static void*
newfont(XID id)
{
	Font *f;
	char *xlfd;
	Kept *k;
	int here[256], *w, i;
	Rune r;

	f = fontof(id);
	if(f == nil)
		return nil;
	xlfd = id != None && id <= nfonts ? names[id - 1] : nil;
	/*
	 * libdraw's Font.width is the widest character LOADED so far, which for
	 * a font just opened can be nothing; 'M' is loaded here so the width is
	 * at least that of a wide character.  A one-byte font also gets its 256
	 * widths, X's per_char, which a client measuring a byte at a time
	 * believes over XTextWidth (Tk's stock backend reads nothing else for
	 * Latin-1); the C0 and C1 controls are 0, as an X font that has no
	 * glyph for them says.  A two-byte font has none: see xs_newfont.
	 */
	k = keptof(f);
	w = k != nil? k->widths: here;
	if(k == nil || !k->measured){
		stringwidth(f, "M");
		for(i = 0; i < 256; i++){
			r = i;
			w[i] = (i < 0x20 || (i >= 0x7F && i < 0xA0)) ? 0 : runestringnwidth(f, &r, 1);
		}
		if(k != nil)
			k->measured = 1;
	}
	return xs_newfont(id, f->ascent, f->height - f->ascent,
		f->width > 0 ? f->width : stringwidth(f, "M"), xlfd, w);
}

void*
XLoadQueryFont(Display *dpy, char *name)
{
	XID id;

	id = XLoadFont(dpy, name);
	if(id == None)
		return nil;
	return newfont(id);
}

void*
XQueryFont(Display *dpy, XID id)
{
	USED(dpy);
	return newfont(id);
}

/* the default font is libdraw's and is never freed */
int
XUnloadFont(Display *dpy, XID id)
{
	USED(dpy);
	if(id == None || id > nfonts || fonts[id - 1] == nil)
		return 0;
	if(fonts[id - 1] != xs_dpy->defaultfont)
		putfont(fonts[id - 1]);
	fonts[id - 1] = nil;
	names[id - 1] = nil;
	return 1;
}

int
XFreeFont(Display *dpy, void *fs)
{
	XUnloadFont(dpy, xs_fontfid(fs));
	xs_freefontstruct(fs);
	return 1;
}

/*
 * Text, in a given font: X's y is the baseline and libdraw's point is the top
 * of the text.  With 'image' the text's cell (its width by the font's height)
 * is first filled with the GC's background, which is XDrawImageString.  The
 * string is UTF-8, as every string libdraw draws -- the font sets' Xmb and
 * Xutf8 calls pass theirs straight through; 'runes', if not nil, is drawn
 * instead of it, which is how the CORE calls below arrive (one rune a byte).  X counts a string in BYTES and libdraw's stringn in
 * RUNES, so n is converted with utfnlen: passing the byte count through would
 * read past the end of any string with a multibyte character in it that is
 * not NUL-terminated, which X strings need not be.  The font sets (xs_fontset.c) and the 16-bit calls
 * below come through here with a font id of their own.
 */
int
xs_drawtext(Drawable d, GC gc, XID fid, int x, int y, char *s, Rune *runes,
	int n, int image)
{
	xs_cliplist cl;
	Font *f;
	Image *c, *bg, *dst;
	Point org, torg, p;
	Rectangle clip;
	int w, how, pieces, bytes;

	bytes = n;
	if((dst = xs_target(d, &org, &clip)) == nil){
		if(xs_drawtrace())
			fprint(2, "xshim-draw: text d=0x%lux: no target\n", (ulong)d);
		return 0;
	}
	f = fontof(fid);
	if(f == nil || n <= 0)
		return f != nil;
	if(runes == nil)
		n = utfnlen(s, n);
	/* image text ignores the fill style, as X's does: solid fg on bg */
	if(image){
		c = xs_ink(dst, gc->foreground);
		how = XS_GCOWN;
		torg = org;
	}else
		c = xs_gcsrc(dst, gc, org, &torg, &how);
	if(c == nil)
		return 0;
	p = Pt(org.x + x, org.y + y - f->ascent);
	xs_clipset(&cl, dst, d, gc, org, clip);
	pieces = 0;
	while(xs_clipnext(&cl)){
		pieces++;
		if(image){
			w = runes != nil ? runestringnwidth(f, runes, n) : stringnwidth(f, s, n);
			bg = xs_ink(dst, gc->background);
			if(bg != nil){
				draw(dst, Rect(p.x, p.y, p.x + w, p.y + f->height), bg, nil, ZP);
				freeimage(bg);
			}
		}
		if(runes != nil)
			runestringn(dst, p, c, xs_gcsp(c, p, torg), f, runes, n);
		else
			stringn(dst, p, c, xs_gcsp(c, p, torg), f, s, n);
	}
	xs_gcdone(c, how);
	/* PIECES is the discriminator: 0 means clipped away entirely, and a
	 * line that never appears means the toolkit never asked */
	if(xs_drawtrace()){
		if(runes != nil)
			fprint(2, "xshim-draw: text d=0x%lux at %d,%d \"%.*S\" fg=%06lux pieces=%d\n",
				(ulong)d, x, y, n, runes, gc->foreground & 0xFFFFFF, pieces);
		else
			fprint(2, "xshim-draw: text d=0x%lux at %d,%d \"%.*s\" fg=%06lux pieces=%d\n",
				(ulong)d, x, y, bytes, s, gc->foreground & 0xFFFFFF, pieces);
	}
	return 1;
}

/* the width of text in a given font: UTF-8, or runes if not nil */
int
xs_textwidth(XID fid, char *s, Rune *runes, int n)
{
	Font *f;

	f = fontof(fid);
	if(f == nil || n <= 0)
		return 0;
	if(runes != nil)
		return runestringnwidth(f, runes, n);
	return stringnwidth(f, s, utfnlen(s, n));
}


/* X's XChar2b: two bytes, the high one first; here one rune each */
typedef struct { uchar byte1, byte2; } Char2b;

static Rune*
torunes(Char2b *s, int n)
{
	Rune *r;
	int i;

	r = malloc((n > 0 ? n : 1) * sizeof *r);
	if(r == nil)
		return nil;
	for(i = 0; i < n; i++)
		r[i] = s[i].byte1 << 8 | s[i].byte2;
	return r;
}

/*
 * The CORE text calls -- XDrawString, XDrawImageString, XTextWidth -- take
 * 8-bit strings, a byte a character, and an iso10646 font's first 256 code
 * points are Latin-1, so each byte is widened to one rune.  They are NOT
 * UTF-8, and were until Xaw: an AsciiText measures and paints its buffer a
 * byte at a time (XTextWidth(fs, &c, 1)), so a two-byte character was two
 * characters to it and the redraw began in the middle of one.  Unicode text
 * goes through the font sets' Xmb/Xutf8/Xwc calls, which is what Xaw's
 * international mode uses -- on by default here (xs_xdisplay.c).
 */
static Rune*
latin1runes(char *s, int n)
{
	Rune *r;
	int i;

	r = malloc((n > 0 ? n : 1) * sizeof *r);
	if(r == nil)
		return nil;
	for(i = 0; i < n; i++)
		r[i] = (uchar)s[i];
	return r;
}

static int
latin1text(Drawable d, GC gc, int x, int y, char *s, int n, int image)
{
	Rune *r;
	int ok;

	if(s == nil || n <= 0)
		return xs_drawtext(d, gc, gc->font, x, y, "", nil, 0, image);
	if((r = latin1runes(s, n)) == nil)
		return 0;
	ok = xs_drawtext(d, gc, gc->font, x, y, nil, r, n, image);
	free(r);
	return ok;
}

int
XDrawString(Display *dpy, Drawable d, GC gc, int x, int y, char *s, int n)
{
	USED(dpy);
	return latin1text(d, gc, x, y, s, n, 0);
}

int
XDrawImageString(Display *dpy, Drawable d, GC gc, int x, int y, char *s, int n)
{
	USED(dpy);
	return latin1text(d, gc, x, y, s, n, 1);
}

int
XDrawString16(Display *dpy, Drawable d, GC gc, int x, int y, void *s, int n)
{
	Rune *r;
	int ok;

	USED(dpy);
	if((r = torunes(s, n)) == nil)
		return 0;
	ok = xs_drawtext(d, gc, gc->font, x, y, nil, r, n, 0);
	free(r);
	return ok;
}

int
XDrawImageString16(Display *dpy, Drawable d, GC gc, int x, int y, void *s, int n)
{
	Rune *r;
	int ok;

	USED(dpy);
	if((r = torunes(s, n)) == nil)
		return 0;
	ok = xs_drawtext(d, gc, gc->font, x, y, nil, r, n, 1);
	free(r);
	return ok;
}

int
XTextWidth16(void *fs, void *s, int n)
{
	Rune *r;
	int w;

	if(s == nil || (r = torunes(s, n)) == nil)
		return 0;
	w = xs_textwidth(fs != nil ? xs_fontfid(fs) : None, nil, r, n);
	free(r);
	return w;
}

int
XTextWidth(void *fs, char *s, int n)
{
	Rune *r;
	int w;

	if(s == nil || n <= 0 || (r = latin1runes(s, n)) == nil)
		return 0;
	w = xs_textwidth(fs != nil ? xs_fontfid(fs) : None, nil, r, n);
	free(r);
	return w;
}
