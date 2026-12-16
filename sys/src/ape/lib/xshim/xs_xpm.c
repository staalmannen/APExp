#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <X11/xpm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/*
 * An XPM reader: XPM3 (the C array) and XPM2 (bare lines), read into a
 * pixmap of the screen's depth and, when any colour is None, a depth-1
 * mask.  Written for xshim rather than imported: libXpm is ten times the
 * size and most of it is the writer and the XImage paths.
 *
 * What it reads: "w h ncolors cpp [xhot yhot] [XPMEXT]", then one line per
 * colour, then h lines of w*cpp characters.  A colour line holds the key
 * characters and then key/value pairs whose value may be several words
 * ("c dark slate grey"); the visual keys are c, g, g4 and m, tried in that
 * order, so a colour this display cannot parse falls back to the next one,
 * as libXpm does.  s names a symbol a caller may override with
 * XpmColorSymbols.  Extensions are skipped.
 *
 * What it answers in XpmAttributes: width, height, the hot spot when there
 * is one, cpp and ncolors, and the allocated pixels with XpmReturnPixels.
 */

enum {
	MAXDIM = 4096,		/* a side; 16M pixels in all */
	MAXCPP = 8,
};

typedef struct Col Col;
struct Col {
	char	key[MAXCPP+1];
	int	none;		/* transparent: drawn into the mask as 0 */
	unsigned long	pixel;
};

/* the strings of an XPM, as a vector */
typedef struct Strs Strs;
struct Strs {
	char	**s;
	int	n;
	int	cap;
};

static int
addstr(Strs *v, char *p)
{
	char **ns;

	if(v->n == v->cap){
		v->cap = v->cap ? 2*v->cap : 64;
		ns = realloc(v->s, v->cap * sizeof *ns);
		if(ns == NULL)
			return -1;
		v->s = ns;
	}
	v->s[v->n++] = p;
	return 0;
}

/*
 * Split a file's text into its strings, in place.  XPM2 is "! XPM2" and then
 * one string per line; anything else is read as C: the quoted strings, with
 * comments skipped and \" and \\ unescaped.
 */
static int
split(char *b, Strs *v)
{
	char *p, *q, *e;

	if(strncmp(b, "! XPM2", 6) == 0){
		p = strchr(b, '\n');
		while(p != NULL){
			p++;
			e = strchr(p, '\n');
			if(e != NULL){
				*e = 0;
				if(e > p && e[-1] == '\r')
					e[-1] = 0;
			}
			if(*p != 0 && *p != '!' && addstr(v, p) < 0)
				return XpmNoMemory;
			p = e;
		}
		return XpmSuccess;
	}
	if(strstr(b, "XPM") == NULL)
		return XpmFileInvalid;
	for(p = b; *p != 0; ){
		if(p[0] == '/' && p[1] == '*'){
			e = strstr(p+2, "*/");
			if(e == NULL)
				break;
			p = e + 2;
		}else if(p[0] == '/' && p[1] == '/'){
			while(*p != 0 && *p != '\n')
				p++;
		}else if(*p == '"'){
			q = ++p;
			if(addstr(v, q) < 0)
				return XpmNoMemory;
			while(*p != 0 && *p != '"'){
				if(*p == '\\' && p[1] != 0)
					p++;
				*q++ = *p++;
			}
			if(*p == 0)
				return XpmFileInvalid;
			*q = 0;	/* may overwrite the closing quote: p is past it */
			p++;
		}else
			p++;
	}
	return XpmSuccess;
}

static int
iskey(char *t)
{
	return strcmp(t, "c") == 0 || strcmp(t, "m") == 0 || strcmp(t, "g") == 0
		|| strcmp(t, "g4") == 0 || strcmp(t, "s") == 0;
}

static int
casecmp(const char *a, const char *b)
{
	for(; *a != 0 && tolower((unsigned char)*a) == tolower((unsigned char)*b); a++, b++)
		;
	return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

/*
 * One colour line: the values of c, g4, g, m and s, each the words up to the
 * next key, written into the caller's buffers.  0 if a key has no value.
 */
static int
colorline(char *s, int cpp, char val[5][128])
{
	char *t, *w, buf[512];
	int k, i, n;

	for(i = 0; i < 5; i++)
		val[i][0] = 0;
	if((int)strlen(s) < cpp)
		return 0;
	n = snprintf(buf, sizeof buf, "%s", s + cpp);
	if(n < 0)
		return 0;
	k = -1;
	for(t = strtok(buf, " \t"); t != NULL; t = strtok(NULL, " \t")){
		if(iskey(t) && (k < 0 || val[k][0] != 0)){
			k = t[0] == 'c' ? 0 : strcmp(t, "g4") == 0 ? 1 : t[0] == 'g' ? 2 :
				t[0] == 'm' ? 3 : 4;
			val[k][0] = 0;
			continue;
		}
		if(k < 0)
			return 0;
		w = val[k];
		if(w[0] != 0 && strlen(w) + 1 < 128)
			strcat(w, " ");
		if(strlen(w) + strlen(t) < 128)
			strcat(w, t);
	}
	return k >= 0 && val[k][0] != 0;
}

/* the pixel for one colour line; None is transparent */
static int
pickcolor(Display *dpy, Colormap cmap, char val[5][128], XpmAttributes *attr,
	Col *c, int *warned)
{
	static const int order[] = { 0, 1, 2, 3 };	/* c, g4, g, m */
	XpmColorSymbol *sym;
	XColor xc;
	unsigned int i;
	int k, first;
	char *v;

	if(attr != NULL && (attr->valuemask & XpmColorSymbols))
		for(i = 0; i < attr->numsymbols; i++){
			sym = &attr->colorsymbols[i];
			if(sym->name != NULL && val[4][0] != 0 && casecmp(sym->name, val[4]) == 0){
				if(sym->value != NULL && sym->value[0] != 0){
					/* a value replaces the colour, parsed below */
					snprintf(val[0], 128, "%s", sym->value);
					break;
				}
				c->pixel = sym->pixel;
				return XpmSuccess;
			}
			if(sym->name == NULL && sym->value != NULL && val[0][0] != 0
			&& casecmp(sym->value, val[0]) == 0){
				c->pixel = sym->pixel;
				return XpmSuccess;
			}
		}
	first = 1;
	for(k = 0; k < 4; k++){
		v = val[order[k]];
		if(v[0] == 0)
			continue;
		if(casecmp(v, "None") == 0){
			c->none = 1;
			c->pixel = 0;
			return XpmSuccess;
		}
		if(XParseColor(dpy, cmap, v, &xc) && XAllocColor(dpy, cmap, &xc)){
			c->pixel = xc.pixel;
			if(!first)
				*warned = 1;	/* libXpm: XpmColorError, a fallback used */
			return XpmSuccess;
		}
		first = 0;
	}
	return XpmColorFailed;
}

static int
findcol(Col *cols, int n, int cpp, char *p, int *quick)
{
	int i;

	if(quick != NULL)
		return quick[cpp == 1 ? (unsigned char)p[0]
			: ((unsigned char)p[0] << 8 | (unsigned char)p[1])];
	for(i = 0; i < n; i++)
		if(memcmp(cols[i].key, p, cpp) == 0)
			return i;
	return -1;
}

static int
create(Display *dpy, Drawable d, char **s, int ns, Pixmap *pixp, Pixmap *maskp,
	XpmAttributes *attr)
{
	unsigned int w, h, nc, cpp, xh, yh;
	int nf, i, x, y, run, ci, cj, err, warned, anynone;
	char ext[16], val[5][128];
	Col *cols;
	int *quick;
	Colormap cmap;
	unsigned int depth;
	Pixmap pix, mask;
	GC gc, mgc;
	XGCValues gv;
	char *row;
	unsigned long *pixels;

	if(pixp != NULL)
		*pixp = None;
	if(maskp != NULL)
		*maskp = None;
	if(ns < 1)
		return XpmFileInvalid;
	ext[0] = 0;
	nf = sscanf(s[0], "%u %u %u %u %u %u %15s", &w, &h, &nc, &cpp, &xh, &yh, ext);
	if(nf < 4 || w == 0 || h == 0 || w > MAXDIM || h > MAXDIM || nc == 0
	|| cpp == 0 || cpp > MAXCPP || ns < 1 + (int)nc + (int)h)
		return XpmFileInvalid;
	if(nf == 5){	/* "w h nc cpp XPMEXT": the fifth was the word */
		xh = yh = 0;
	}
	cmap = attr != NULL && (attr->valuemask & XpmColormap) ? attr->colormap
		: DefaultColormap(dpy, DefaultScreen(dpy));
	depth = attr != NULL && (attr->valuemask & XpmDepth) ? attr->depth
		: (unsigned int)DefaultDepth(dpy, DefaultScreen(dpy));

	cols = calloc(nc, sizeof *cols);
	quick = NULL;
	if(cpp <= 2)
		quick = malloc((cpp == 1 ? 256 : 65536) * sizeof *quick);
	if(cols == NULL || (cpp <= 2 && quick == NULL)){
		free(cols);
		free(quick);
		return XpmNoMemory;
	}
	if(quick != NULL)
		for(i = 0; i < (cpp == 1 ? 256 : 65536); i++)
			quick[i] = -1;
	warned = 0;
	anynone = 0;
	err = XpmSuccess;
	for(i = 0; i < (int)nc; i++){
		if(!colorline(s[1+i], cpp, val)){
			err = XpmFileInvalid;
			goto out;
		}
		memcpy(cols[i].key, s[1+i], cpp);
		if((err = pickcolor(dpy, cmap, val, attr, &cols[i], &warned)) != XpmSuccess)
			goto out;
		anynone |= cols[i].none;
		if(quick != NULL)
			quick[cpp == 1 ? (unsigned char)cols[i].key[0]
				: ((unsigned char)cols[i].key[0] << 8
				| (unsigned char)cols[i].key[1])] = i;
	}
	for(y = 0; y < (int)h; y++)
		if(strlen(s[1+nc+y]) < (size_t)w * cpp){
			err = XpmFileInvalid;
			goto out;
		}

	pix = XCreatePixmap(dpy, d, w, h, depth);
	if(pix == None){
		err = XpmNoMemory;
		goto out;
	}
	mask = None;
	if(anynone && maskp != NULL)
		mask = XCreatePixmap(dpy, d, w, h, 1);
	gc = XCreateGC(dpy, pix, 0, &gv);
	mgc = mask != None ? XCreateGC(dpy, mask, 0, &gv) : NULL;
	if(mgc != NULL){
		XSetForeground(dpy, mgc, 0);
		XFillRectangle(dpy, mask, mgc, 0, 0, w, h);
		XSetForeground(dpy, mgc, 1);
	}
	/* runs of one colour, a rectangle each, rather than an XImage pixel by pixel */
	for(y = 0; y < (int)h && err == XpmSuccess; y++){
		row = s[1+nc+y];
		for(x = 0; x < (int)w; x += run){
			ci = findcol(cols, nc, cpp, row + x*cpp, quick);
			if(ci < 0){
				err = XpmFileInvalid;
				break;
			}
			for(run = 1; x + run < (int)w; run++){
				cj = findcol(cols, nc, cpp, row + (x+run)*cpp, quick);
				if(cj != ci)
					break;
			}
			if(cols[ci].none)
				continue;
			XSetForeground(dpy, gc, cols[ci].pixel);
			XFillRectangle(dpy, pix, gc, x, y, run, 1);
			if(mgc != NULL)
				XFillRectangle(dpy, mask, mgc, x, y, run, 1);
		}
	}
	XFreeGC(dpy, gc);
	if(mgc != NULL)
		XFreeGC(dpy, mgc);
	if(err != XpmSuccess){
		XFreePixmap(dpy, pix);
		if(mask != None)
			XFreePixmap(dpy, mask);
		goto out;
	}

	if(attr != NULL){
		attr->width = w;
		attr->height = h;
		attr->valuemask |= XpmSize;
		attr->cpp = cpp;
		attr->ncolors = nc;
		attr->valuemask |= XpmCharsPerPixel;
		if(nf >= 6){
			attr->x_hotspot = xh;
			attr->y_hotspot = yh;
			attr->valuemask |= XpmHotspot;
		}
		if(attr->valuemask & XpmReturnPixels){
			pixels = malloc(nc * sizeof *pixels);
			attr->npixels = 0;
			if(pixels != NULL)
				for(i = 0; i < (int)nc; i++)
					if(!cols[i].none)
						pixels[attr->npixels++] = cols[i].pixel;
			attr->pixels = pixels;
		}
	}
	if(pixp != NULL)
		*pixp = pix;
	else
		XFreePixmap(dpy, pix);
	if(maskp != NULL)
		*maskp = mask;
	if(warned)
		err = XpmColorError;
out:
	free(cols);
	free(quick);
	return err;
}

int
XpmCreatePixmapFromData(Display *dpy, Drawable d, char **data, Pixmap *pix,
	Pixmap *mask, XpmAttributes *attr)
{
	unsigned int w, h, nc, cpp;

	if(data == NULL || data[0] == NULL
	|| sscanf(data[0], "%u %u %u %u", &w, &h, &nc, &cpp) != 4
	|| h > MAXDIM || nc > MAXDIM*MAXDIM)
		return XpmFileInvalid;
	/* the array has 1 + nc + h strings, the extensions after them */
	return create(dpy, d, data, 1 + nc + h, pix, mask, attr);
}

int
XpmReadFileToPixmap(Display *dpy, Drawable d, const char *file, Pixmap *pix,
	Pixmap *mask, XpmAttributes *attr)
{
	FILE *f;
	char *b, *nb;
	long n, cap;
	size_t m;
	Strs v;
	int err;

	if(pix != NULL)
		*pix = None;
	if(mask != NULL)
		*mask = None;
	if((f = fopen(file, "r")) == NULL)
		return XpmOpenFailed;
	cap = 4096;
	n = 0;
	b = malloc(cap + 1);
	while(b != NULL && (m = fread(b + n, 1, cap - n, f)) > 0){
		n += m;
		if(n == cap){
			if(cap >= 64L*1024*1024){	/* not an icon */
				free(b);
				b = NULL;
				break;
			}
			cap *= 2;
			nb = realloc(b, cap + 1);
			if(nb == NULL)
				free(b);
			b = nb;
		}
	}
	fclose(f);
	if(b == NULL)
		return XpmNoMemory;
	b[n] = 0;
	memset(&v, 0, sizeof v);
	err = split(b, &v);
	if(err == XpmSuccess)
		err = create(dpy, d, v.s, v.n, pix, mask, attr);
	free(v.s);
	free(b);
	return err;
}

void
XpmFreeAttributes(XpmAttributes *attr)
{
	if(attr == NULL)
		return;
	if((attr->valuemask & XpmReturnPixels) && attr->pixels != NULL){
		free(attr->pixels);
		attr->pixels = NULL;
		attr->npixels = 0;
	}
}

char*
XpmGetErrorString(int code)
{
	switch(code){
	case XpmSuccess:	return "XpmSuccess";
	case XpmColorError:	return "XpmColorError";
	case XpmOpenFailed:	return "XpmOpenFailed";
	case XpmFileInvalid:	return "XpmFileInvalid";
	case XpmNoMemory:	return "XpmNoMemory";
	case XpmColorFailed:	return "XpmColorFailed";
	}
	return "Invalid XpmError";
}
