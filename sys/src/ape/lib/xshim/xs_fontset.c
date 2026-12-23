#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

#define UNUSED(x)	if(x){}else{}

/*
 * Font lists and font sets, over the native fonts xs_xlfd.c finds.
 *
 * A font set is ONE font here.  X splits text by charset and draws each run in
 * the font for that charset, which is why a font set holds several; a libdraw
 * font is Unicode and finds every character's subfont itself, so the one font
 * is the whole set and nothing is ever missing.  The base name list is tried
 * name by name and the first that loads is the font; if none does, the
 * display's default font is used, so XCreateFontSet does not fail for want of
 * a name.
 *
 * Multibyte text is UTF-8 (Plan 9's, and the only encoding libdraw draws), and
 * wide text is wchar_t, which APE defines as a 32-bit code point, the same as
 * libdraw's Rune; so a wide string is drawn as runes without conversion.
 */

/* xs_font.c and xs_xlfd.c */
extern int	xs_drawtext(Drawable d, GC gc, XID fid, int x, int y, char *s,
			wchar_t *runes, int n, int image);
extern int	xs_textwidth(XID fid, char *s, wchar_t *runes, int n);
extern char	**xs_listfonts(const char *pat, int max, int *count);
extern void	xs_freefontnames(char **v);
extern char	*xs_fontxlfd(const char *name);

struct _XOC {
	XFontStruct	*font;
	char		*name;		/* the base name list, as given */
	char		*fontname;	/* the one font's name */
	XFontSetExtents	ext;
};

char**
XListFonts(Display *dpy, _Xconst char *pattern, int max, int *count)
{
	UNUSED(dpy);
	return xs_listfonts(pattern, max, count);
}

int
XFreeFontNames(char **list)
{
	xs_freefontnames(list);
	return 1;
}

/* each matching name with its font structure, as X lists them */
char**
XListFontsWithInfo(Display *dpy, _Xconst char *pattern, int max, int *count,
	XFontStruct **info)
{
	char **v;
	XFontStruct *fs;
	int i;

	*info = NULL;
	v = xs_listfonts(pattern, max, count);
	if(v == NULL)
		return NULL;
	fs = calloc(*count, sizeof *fs);
	if(fs == NULL){
		xs_freefontnames(v);
		*count = 0;
		return NULL;
	}
	for(i = 0; i < *count; i++){
		XFontStruct *f = XLoadQueryFont(dpy, v[i]);

		if(f != NULL){
			fs[i] = *f;
			fs[i].properties = NULL;	/* not kept: XFreeFontInfo frees the block */
			fs[i].n_properties = 0;
			XFreeFont(dpy, f);
		}
	}
	*info = fs;
	return v;
}

int
XFreeFontInfo(char **names, XFontStruct *info, int count)
{
	UNUSED(count);
	xs_freefontnames(names);
	free(info);
	return 1;
}

/* the first name of a comma-separated list that loads, in a fresh string */
static XFontStruct*
loadfirst(Display *dpy, const char *list, char **which)
{
	const char *s, *e;
	char *name;
	XFontStruct *f;
	size_t n;

	for(s = list; s != NULL && *s != '\0'; s = *e ? e + 1 : e){
		while(*s == ' ' || *s == '\t')
			s++;
		for(e = s; *e != '\0' && *e != ','; e++)
			;
		n = e - s;
		while(n > 0 && (s[n-1] == ' ' || s[n-1] == '\t'))
			n--;
		if(n == 0)
			continue;
		name = malloc(n + 1);
		if(name == NULL)
			return NULL;
		memcpy(name, s, n);
		name[n] = '\0';
		f = XLoadQueryFont(dpy, name);
		if(f != NULL){
			*which = name;
			return f;
		}
		free(name);
	}
	return NULL;
}

XFontSet
XCreateFontSet(Display *dpy, _Xconst char *base, char ***missing,
	int *nmissing, char **def)
{
	struct _XOC *oc;
	XFontStruct *f;
	char *which, *x;

	*missing = NULL;
	*nmissing = 0;
	if(def != NULL)
		*def = "";
	oc = calloc(1, sizeof *oc);
	if(oc == NULL)
		return NULL;
	which = NULL;
	f = loadfirst(dpy, base, &which);
	if(f == NULL){
		f = XLoadQueryFont(dpy, "fixed");	/* never fails: xs_font.c */
		which = strdup("fixed");
	}
	if(f == NULL){
		free(oc);
		return NULL;
	}
	oc->font = f;
	oc->name = strdup(base != NULL ? base : "");
	x = xs_fontxlfd(which);
	oc->fontname = x != NULL ? strdup(x) : which;
	if(x != NULL)
		free(which);
	oc->ext.max_ink_extent.x = 0;
	oc->ext.max_ink_extent.y = -f->ascent;
	oc->ext.max_ink_extent.width = f->max_bounds.width;
	oc->ext.max_ink_extent.height = f->ascent + f->descent;
	oc->ext.max_logical_extent = oc->ext.max_ink_extent;
	return oc;
}

void
XFreeFontSet(Display *dpy, XFontSet oc)
{
	if(oc == NULL)
		return;
	XFreeFont(dpy, oc->font);
	free(oc->name);
	free(oc->fontname);
	free(oc);
}

XFontSetExtents*
XExtentsOfFontSet(XFontSet oc)
{
	return oc != NULL ? &oc->ext : NULL;
}

int
XFontsOfFontSet(XFontSet oc, XFontStruct ***fonts, char ***names)
{
	if(oc == NULL){
		*fonts = NULL;
		*names = NULL;
		return 0;
	}
	*fonts = &oc->font;
	*names = &oc->fontname;
	return 1;
}

char*
XBaseFontNameListOfFontSet(XFontSet oc)
{
	return oc != NULL ? oc->name : NULL;
}

char*
XLocaleOfFontSet(XFontSet oc)
{
	UNUSED(oc);
	return "C.UTF-8";
}

/* text is drawn in the set's font, whatever the GC's font is, as in X */
static XID
fid(XFontSet oc)
{
	return oc != NULL ? oc->font->fid : None;
}

void
XmbDrawString(Display *dpy, Drawable d, XFontSet oc, GC gc, int x, int y,
	_Xconst char *s, int n)
{
	UNUSED(dpy);
	xs_drawtext(d, gc, fid(oc), x, y, (char*)s, NULL, n, 0);
}

void
Xutf8DrawString(Display *dpy, Drawable d, XFontSet oc, GC gc, int x, int y,
	_Xconst char *s, int n)
{
	XmbDrawString(dpy, d, oc, gc, x, y, s, n);
}

void
XmbDrawImageString(Display *dpy, Drawable d, XFontSet oc, GC gc, int x, int y,
	_Xconst char *s, int n)
{
	UNUSED(dpy);
	xs_drawtext(d, gc, fid(oc), x, y, (char*)s, NULL, n, 1);
}

void
Xutf8DrawImageString(Display *dpy, Drawable d, XFontSet oc, GC gc, int x, int y,
	_Xconst char *s, int n)
{
	XmbDrawImageString(dpy, d, oc, gc, x, y, s, n);
}

void
XwcDrawString(Display *dpy, Drawable d, XFontSet oc, GC gc, int x, int y,
	_Xconst wchar_t *s, int n)
{
	UNUSED(dpy);
	xs_drawtext(d, gc, fid(oc), x, y, NULL, (wchar_t*)s, n, 0);
}

void
XwcDrawImageString(Display *dpy, Drawable d, XFontSet oc, GC gc, int x, int y,
	_Xconst wchar_t *s, int n)
{
	UNUSED(dpy);
	xs_drawtext(d, gc, fid(oc), x, y, NULL, (wchar_t*)s, n, 1);
}

int
XmbTextEscapement(XFontSet oc, _Xconst char *s, int n)
{
	return xs_textwidth(fid(oc), (char*)s, NULL, n);
}

int
Xutf8TextEscapement(XFontSet oc, _Xconst char *s, int n)
{
	return XmbTextEscapement(oc, s, n);
}

int
XwcTextEscapement(XFontSet oc, _Xconst wchar_t *s, int n)
{
	return xs_textwidth(fid(oc), NULL, (wchar_t*)s, n);
}

/* the extents of a string: its width by the font's height, from the baseline */
static int
extents(XFontSet oc, int w, XRectangle *ink, XRectangle *logical)
{
	XRectangle r;

	r.x = 0;
	r.y = oc != NULL ? -oc->font->ascent : 0;
	r.width = w;
	r.height = oc != NULL ? oc->font->ascent + oc->font->descent : 0;
	if(ink != NULL)
		*ink = r;
	if(logical != NULL)
		*logical = r;
	return w;
}

int
XmbTextExtents(XFontSet oc, _Xconst char *s, int n, XRectangle *ink,
	XRectangle *logical)
{
	return extents(oc, XmbTextEscapement(oc, s, n), ink, logical);
}

int
Xutf8TextExtents(XFontSet oc, _Xconst char *s, int n, XRectangle *ink,
	XRectangle *logical)
{
	return XmbTextExtents(oc, s, n, ink, logical);
}

int
XwcTextExtents(XFontSet oc, _Xconst wchar_t *s, int n, XRectangle *ink,
	XRectangle *logical)
{
	return extents(oc, XwcTextEscapement(oc, s, n), ink, logical);
}
