#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/Xresource.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define UNUSED(x)	if(x){}else{}

/*
 * The Xlib calls that need Xlib.h's own structures (window attributes,
 * visual info, extension records, text properties), so this file includes the
 * standard headers and no libdraw.  What it needs from the window tree comes
 * through xs_winattrs (window.c).
 */

extern int	xs_winattrs(Window w, int *x, int *y, unsigned int *width,
			unsigned int *height, unsigned int *bw, int *mapped,
			int *viewable, long *mask, Window *parent);

/* -- windows and visuals -- */

Status
XGetWindowAttributes(Display *dpy, Window w, XWindowAttributes *a)
{
	Screen *s;
	Window parent;
	long mask;
	int mapped, viewable;
	unsigned int bw;

	memset(a, 0, sizeof *a);
	if(!xs_winattrs(w, &a->x, &a->y, (unsigned int*)&a->width,
	    (unsigned int*)&a->height, &bw, &mapped, &viewable, &mask, &parent))
		return 0;
	s = ScreenOfDisplay(dpy, DefaultScreen(dpy));
	a->border_width = bw;
	a->depth = s->root_depth;
	a->visual = s->root_visual;
	a->root = s->root;
	a->class = InputOutput;
	a->bit_gravity = ForgetGravity;
	a->win_gravity = NorthWestGravity;
	a->backing_store = NotUseful;
	a->backing_planes = ~0UL;
	a->backing_pixel = 0;
	a->save_under = False;
	a->colormap = s->cmap;
	a->map_installed = True;
	a->map_state = !mapped ? IsUnmapped : viewable ? IsViewable : IsUnviewable;
	a->all_event_masks = mask;
	a->your_event_mask = mask;
	a->do_not_propagate_mask = 0;
	a->override_redirect = False;
	a->screen = s;
	return 1;
}

/* the one screen */
Screen*
_XScreenOfWindow(Display *dpy, Window w)
{
	UNUSED(w);
	return ScreenOfDisplay(dpy, DefaultScreen(dpy));
}

VisualID
XVisualIDFromVisual(Visual *v)
{
	return v->visualid;
}

char*
XDisplayString(Display *dpy)
{
	return DisplayString(dpy);
}

/* the visuals matching a template: there is one, TrueColor at depth 24 */
XVisualInfo*
XGetVisualInfo(Display *dpy, long mask, XVisualInfo *t, int *n)
{
	XVisualInfo vi, *r;
	Screen *s;
	Visual *v;

	*n = 0;
	s = ScreenOfDisplay(dpy, DefaultScreen(dpy));
	v = s->root_visual;
	vi.visual = v;
	vi.visualid = v->visualid;
	vi.screen = DefaultScreen(dpy);
	vi.depth = s->root_depth;
	vi.class = v->class;
	vi.red_mask = v->red_mask;
	vi.green_mask = v->green_mask;
	vi.blue_mask = v->blue_mask;
	vi.colormap_size = v->map_entries;
	vi.bits_per_rgb = v->bits_per_rgb;
	if(((mask & VisualIDMask) && t->visualid != vi.visualid)
	|| ((mask & VisualScreenMask) && t->screen != vi.screen)
	|| ((mask & VisualDepthMask) && t->depth != vi.depth)
	|| ((mask & VisualClassMask) && t->class != vi.class)
	|| ((mask & VisualRedMaskMask) && t->red_mask != vi.red_mask)
	|| ((mask & VisualGreenMaskMask) && t->green_mask != vi.green_mask)
	|| ((mask & VisualBlueMaskMask) && t->blue_mask != vi.blue_mask)
	|| ((mask & VisualColormapSizeMask) && t->colormap_size != vi.colormap_size)
	|| ((mask & VisualBitsPerRGBMask) && t->bits_per_rgb != vi.bits_per_rgb))
		return NULL;
	r = malloc(sizeof *r);
	if(r == NULL)
		return NULL;
	*r = vi;
	*n = 1;
	return r;
}

/*
 * TrueColor cells are read-only, so there are none to allocate and none to
 * store into: XAllocColorCells answers failure, as a server would, and
 * XStoreColors changes nothing (a server would report BadAccess).
 */
Status
XAllocColorCells(Display *dpy, Colormap cmap, Bool contig, unsigned long *planes,
	unsigned int nplanes, unsigned long *pixels, unsigned int npixels)
{
	UNUSED(dpy);
	UNUSED(cmap);
	UNUSED(contig);
	UNUSED(planes);
	UNUSED(nplanes);
	UNUSED(pixels);
	UNUSED(npixels);
	return 0;
}

int
XStoreColors(Display *dpy, Colormap cmap, XColor *defs, int n)
{
	UNUSED(dpy);
	UNUSED(cmap);
	UNUSED(defs);
	UNUSED(n);
	return 1;
}

/* WM_PROTOCOLS, a list of atoms, as XSetWMProtocols sets it */
Status
XSetWMProtocols(Display *dpy, Window w, Atom *protocols, int count)
{
	Atom prop;

	prop = XInternAtom(dpy, "WM_PROTOCOLS", False);
	if(prop == None)
		return 0;
	XChangeProperty(dpy, w, prop, XA_ATOM, 32, PropModeReplace,
		(unsigned char*)protocols, count);
	return 1;
}

/* -- the server, the pointer, the bell: one client, nothing to arbitrate -- */

/*
 * There is no server for these to act on: one client owns the whole display,
 * so a server grab excludes nobody, a close-down mode has no connection to
 * outlive, and a pointer grab's event mask is the window's own.  Plan 9 has no
 * bell device for a window, so XBell is silent.  Each answers success, which
 * is what a server would answer, and each is a thing a client may do without
 * checking.
 */
int
XGrabServer(Display *dpy)
{
	UNUSED(dpy);
	return 1;
}

int
XUngrabServer(Display *dpy)
{
	UNUSED(dpy);
	return 1;
}

int
XSetCloseDownMode(Display *dpy, int mode)
{
	UNUSED(dpy);
	UNUSED(mode);
	return 1;
}

int
XChangeActivePointerGrab(Display *dpy, unsigned int mask, Cursor c, Time t)
{
	UNUSED(dpy);
	UNUSED(mask);
	UNUSED(c);
	UNUSED(t);
	return 1;
}

int
XBell(Display *dpy, int percent)
{
	UNUSED(dpy);
	UNUSED(percent);
	return 1;
}

/*
 * XKillClient kills the client that owns a resource.  Every resource here is
 * this process's, so the only client it could kill is the caller; X's
 * AllTemporary (0) kills only clients that closed down, of which there are
 * none.  Neither is done: a call that would make the caller exit is not one
 * any program here makes on purpose (editres's is the case it exists for).
 */
int
XKillClient(Display *dpy, XID resource)
{
	UNUSED(dpy);
	UNUSED(resource);
	return 1;
}

/* -- resources and error text -- */

/*
 * XGetDefault: the program's resource, from the display's database if Xt or
 * the client has set one, else from the resource string the display carries
 * (rio's palette, xs_xdisplay.c).  The name is "program.option" and the class
 * "Program.Option", as libX11's GetDflt.c asks.
 */
char*
XGetDefault(Display *dpy, _Xconst char *prog, _Xconst char *option)
{
	static XrmDatabase strdb;
	XrmDatabase db;
	XrmValue v;
	char *type, name[256], class[256];
	const char *p;

	db = XrmGetDatabase(dpy);
	if(db == NULL){
		if(strdb == NULL && XResourceManagerString(dpy) != NULL)
			strdb = XrmGetStringDatabase(XResourceManagerString(dpy));
		db = strdb;
	}
	if(db == NULL || prog == NULL || option == NULL)
		return NULL;
	p = strrchr(prog, '/');
	if(p != NULL)
		prog = p + 1;
	snprintf(name, sizeof name, "%s.%s", prog, option);
	snprintf(class, sizeof class, "Program.Name");
	if(XrmGetResource(db, name, class, &type, &v) && v.addr != NULL)
		return v.addr;
	return NULL;
}

/* the core protocol's errors, worded as libX11 words them (ErrDes.c) */
static const char *errtext[] = {
	"no error",
	"BadRequest (invalid request code or no such operation)",
	"BadValue (integer parameter out of range for operation)",
	"BadWindow (invalid Window parameter)",
	"BadPixmap (invalid Pixmap parameter)",
	"BadAtom (invalid Atom parameter)",
	"BadCursor (invalid Cursor parameter)",
	"BadFont (invalid Font parameter)",
	"BadMatch (invalid parameter attributes)",
	"BadDrawable (invalid Pixmap or Window parameter)",
	"BadAccess (attempt to access private resource denied)",
	"BadAlloc (insufficient resources for operation)",
	"BadColor (invalid Colormap parameter)",
	"BadGC (invalid GC parameter)",
	"BadIDChoice (invalid resource ID chosen for this connection)",
	"BadName (named color or font does not exist)",
	"BadLength (poly request too large or internal Xlib length error)",
	"BadImplementation (server does not implement operation)",
};

int
XGetErrorText(Display *dpy, int code, char *buf, int n)
{
	UNUSED(dpy);
	if(n <= 0)
		return 0;
	if(code >= 0 && code < (int)(sizeof errtext / sizeof errtext[0]))
		snprintf(buf, n, "%s", errtext[code]);
	else
		snprintf(buf, n, "%d", code);
	return 1;
}

/*
 * There is no XErrorDB to look messages up in, so the caller's default text
 * is the answer -- which is what libX11 gives for any message its database
 * does not carry.
 */
int
XGetErrorDatabaseText(Display *dpy, _Xconst char *name, _Xconst char *message,
	_Xconst char *def, char *buf, int n)
{
	UNUSED(dpy);
	UNUSED(name);
	UNUSED(message);
	if(n <= 0)
		return 0;
	snprintf(buf, n, "%s", def != NULL ? def : "");
	return 1;
}

/* -- extensions: none exist, but a client may register for close hooks -- */

/*
 * XAddExtension makes an extension record a library can hang hooks on, as
 * libX11's InitExt.c does; Xmu's CloseHook uses it for XESetCloseDisplay.
 * Records go on the display's ext_procs list, and XCloseDisplay calls their
 * close_display hooks (xs_closehooks, called from display.c).
 */
XExtCodes*
XAddExtension(Display *dpy)
{
	_XExtension *e;
	static int next = 1;

	e = calloc(1, sizeof *e);
	if(e == NULL)
		return NULL;
	e->codes.extension = next++;
	e->next = dpy->ext_procs;
	dpy->ext_procs = e;
	return &e->codes;
}

static _XExtension*
findext(Display *dpy, int ext)
{
	_XExtension *e;

	for(e = dpy->ext_procs; e != NULL; e = e->next)
		if(e->codes.extension == ext)
			return e;
	return NULL;
}

CloseDisplayType
XESetCloseDisplay(Display *dpy, int ext, CloseDisplayType proc)
{
	_XExtension *e;
	CloseDisplayType old;

	e = findext(dpy, ext);
	if(e == NULL)
		return NULL;
	old = e->close_display;
	e->close_display = proc;
	return old;
}

void
xs_closehooks(void *v)
{
	Display *dpy;
	_XExtension *e, *next;

	dpy = v;
	if(dpy == NULL)
		return;
	for(e = dpy->ext_procs; e != NULL; e = next){
		next = e->next;
		if(e->close_display != NULL)
			(*e->close_display)(dpy, &e->codes);
		free(e);
	}
	dpy->ext_procs = NULL;
}

/* -- input methods: a local one, of the Root style -- */

/*
 * Plan 9's keyboard already delivers composed characters (the compose key is
 * the kernel's), so the input method here does what Xlib's built-in local IM
 * does with no compose table: nothing.  It supports one style, Root
 * (XIMPreeditNothing | XIMStatusNothing), and an IC's lookup is the key's
 * character in the form asked for (below).
 *
 * It has to EXIST rather than answer NULL: on a real server XOpenIM succeeds
 * through that local IM even with no input-method server running, so clients
 * treat NULL as a failure worth reporting -- Xaw printed "Input Method Open
 * Failed" on every start.  The IC records nothing, because with the Root
 * style there is nothing to place: no preedit area, no status area.
 */
struct _XIM {
	Display	*dpy;
};
struct _XIC {
	XIM	im;
};

XIM
XOpenIM(Display *dpy, XrmDatabase db, char *name, char *class)
{
	XIM im;

	UNUSED(db);
	UNUSED(name);
	UNUSED(class);
	im = malloc(sizeof *im);
	if(im != NULL)
		im->dpy = dpy;
	return im;
}

Status
XCloseIM(XIM im)
{
	free(im);
	return 1;
}

Display*
XDisplayOfIM(XIM im)
{
	return im != NULL ? im->dpy : NULL;
}

/* name/value pairs to a NULL name; the answer is the first name not
 * understood, or NULL when all were, as Xlib's */
char*
XGetIMValues(XIM im, ...)
{
	va_list ap;
	char *name;
	XIMStyles *st, **out;

	UNUSED(im);
	va_start(ap, im);
	while((name = va_arg(ap, char*)) != NULL){
		if(strcmp(name, XNQueryInputStyle) != 0){
			va_end(ap);
			return name;
		}
		out = va_arg(ap, XIMStyles**);
		st = malloc(sizeof *st + sizeof(XIMStyle));
		if(st == NULL){
			va_end(ap);
			return name;
		}
		st->count_styles = 1;
		st->supported_styles = (XIMStyle*)(st + 1);
		st->supported_styles[0] = XIMPreeditNothing | XIMStatusNothing;
		*out = st;
	}
	va_end(ap);
	return NULL;
}

XIC
XCreateIC(XIM im, ...)
{
	XIC ic;

	if(im == NULL)
		return NULL;
	ic = malloc(sizeof *ic);
	if(ic != NULL)
		ic->im = im;
	return ic;
}

void
XDestroyIC(XIC ic)
{
	free(ic);
}

XIM
XIMOfIC(XIC ic)
{
	return ic != NULL ? ic->im : NULL;
}

void
XSetICFocus(XIC ic)
{
	UNUSED(ic);
}

void
XUnsetICFocus(XIC ic)
{
	UNUSED(ic);
}

/* every value is accepted, and none changes anything in the Root style */
char*
XSetICValues(XIC ic, ...)
{
	UNUSED(ic);
	return NULL;
}

/*
 * The one value a client reads back without having set it is the event mask
 * the IC wants to filter, which is none; anything else is answered as not
 * understood rather than left unwritten for the caller to read.
 */
char*
XGetICValues(XIC ic, ...)
{
	va_list ap;
	char *name;
	unsigned long *mask;

	UNUSED(ic);
	va_start(ap, ic);
	while((name = va_arg(ap, char*)) != NULL){
		if(strcmp(name, XNFilterEvents) != 0){
			va_end(ap);
			return name;
		}
		mask = va_arg(ap, unsigned long*);
		*mask = 0;
	}
	va_end(ap);
	return NULL;
}

/* the character of a key event (xs_key.c); Rune is unsigned int, as wchar_t */
extern unsigned int	xs_keyrune(XKeyEvent *e, KeySym *keysym);

static void
keystatus(Status *status, int text, int fits, KeySym k)
{
	if(status == NULL)
		return;
	if(!fits)
		*status = XBufferOverflow;
	else if(text)
		*status = k != NoSymbol ? XLookupBoth : XLookupChars;
	else
		*status = k != NoSymbol ? XLookupKeySym : XLookupNone;
}

/*
 * The locale's text of a key, which is UTF-8 here (XLocaleOfFontSet answers
 * C.UTF-8): any character, unlike XLookupString's Latin-1.  A buffer too
 * small answers XBufferOverflow and nothing, as Xlib's.
 */
int
Xutf8LookupString(XIC ic, XKeyPressedEvent *e, char *buf, int n, KeySym *ks,
	Status *status)
{
	KeySym k;
	unsigned int r;
	char tmp[4];
	int len;

	UNUSED(ic);
	r = xs_keyrune(e, &k);
	if(ks != NULL)
		*ks = k;
	len = 0;
	if(r != 0){
		if(r < 0x80)
			tmp[len++] = r;
		else if(r < 0x800){
			tmp[len++] = 0xC0 | r >> 6;
			tmp[len++] = 0x80 | (r & 0x3F);
		}else if(r < 0x10000){
			tmp[len++] = 0xE0 | r >> 12;
			tmp[len++] = 0x80 | (r >> 6 & 0x3F);
			tmp[len++] = 0x80 | (r & 0x3F);
		}else{
			tmp[len++] = 0xF0 | r >> 18;
			tmp[len++] = 0x80 | (r >> 12 & 0x3F);
			tmp[len++] = 0x80 | (r >> 6 & 0x3F);
			tmp[len++] = 0x80 | (r & 0x3F);
		}
	}
	if(len > n){
		keystatus(status, 1, 0, k);
		return 0;
	}
	memcpy(buf, tmp, len);
	keystatus(status, len > 0, 1, k);
	return len;
}

int
XmbLookupString(XIC ic, XKeyPressedEvent *e, char *buf, int n, KeySym *ks,
	Status *status)
{
	return Xutf8LookupString(ic, e, buf, n, ks, status);
}

int
XwcLookupString(XIC ic, XKeyPressedEvent *e, wchar_t *buf, int n, KeySym *ks,
	Status *status)
{
	KeySym k;
	unsigned int r;

	UNUSED(ic);
	r = xs_keyrune(e, &k);
	if(ks != NULL)
		*ks = k;
	if(r != 0 && n < 1){
		keystatus(status, 1, 0, k);
		return 0;
	}
	if(r != 0)
		buf[0] = r;
	keystatus(status, r != 0, 1, k);
	return r != 0;
}

/* UTF-8 to code points: the count written, at most n */
static int
utf8towc(const char *s, int len, wchar_t *out, int n)
{
	const unsigned char *p, *e;
	unsigned long c;
	int k, i, need;

	p = (const unsigned char*)s;
	e = p + len;
	k = 0;
	while(p < e && k < n){
		c = *p++;
		need = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
		if(need > 0)
			c &= 0x3F >> need;
		for(i = 0; i < need && p < e && (*p & 0xC0) == 0x80; i++)
			c = c << 6 | (*p++ & 0x3F);
		if(i < need)
			c = 0xFFFD;
		out[k++] = c;
	}
	return k;
}


/*
 * XVaCreateNestedList: the (name, value) pairs up to a NULL name, as one
 * NULL-terminated array, with nested lists flattened in; XFree frees it.
 */
typedef struct {
	char	*name;
	XPointer value;
} Arg;

static int
nargs(Arg *a)
{
	int n;

	for(n = 0; a != NULL && a->name != NULL; a++)
		n += strcmp(a->name, XNVaNestedList) == 0 ? nargs((Arg*)a->value) : 1;
	return n;
}

static Arg*
copyargs(Arg *out, Arg *a)
{
	for(; a != NULL && a->name != NULL; a++)
		if(strcmp(a->name, XNVaNestedList) == 0)
			out = copyargs(out, (Arg*)a->value);
		else
			*out++ = *a;
	return out;
}

XVaNestedList
XVaCreateNestedList(int unused, ...)
{
	va_list ap;
	Arg *v, *w, one;
	char *name;
	int n;

	UNUSED(unused);
	n = 0;
	va_start(ap, unused);
	while((name = va_arg(ap, char*)) != NULL){
		one.value = va_arg(ap, XPointer);
		if(strcmp(name, XNVaNestedList) == 0)
			n += nargs((Arg*)one.value);
		else
			n++;
	}
	va_end(ap);
	v = malloc((n + 1) * sizeof *v);
	if(v == NULL)
		return NULL;
	w = v;
	va_start(ap, unused);
	while((name = va_arg(ap, char*)) != NULL){
		one.name = name;
		one.value = va_arg(ap, XPointer);
		if(strcmp(name, XNVaNestedList) == 0)
			w = copyargs(w, (Arg*)one.value);
		else
			*w++ = one;
	}
	va_end(ap);
	w->name = NULL;
	w->value = NULL;
	return (XVaNestedList)v;
}

/* -- text properties: multibyte text is UTF-8 -- */

/*
 * The encodings a text property arrives in: STRING is Latin-1, UTF8_STRING is
 * UTF-8, and COMPOUND_TEXT is read as Latin-1 too, which is exact for the
 * ISO 8859-1 text that is nearly all compound text says (the escape sequences
 * that switch character sets are not interpreted).  Anything else is
 * XConverterNotFound, as libX11 answers it.
 */
static int
latin1toutf8(const unsigned char *s, int n, char *out)
{
	int i, k;

	k = 0;
	for(i = 0; i < n; i++)
		if(s[i] < 0x80)
			out[k++] = s[i];
		else{
			out[k++] = 0xC0 | s[i] >> 6;
			out[k++] = 0x80 | (s[i] & 0x3F);
		}
	return k;
}

/* the property's elements as UTF-8, split at NULs: list[0] is the one block */
static int
proptoutf8(Display *dpy, const XTextProperty *tp, char ***list, int *count)
{
	Atom utf8, ctext;
	char *buf, **v;
	int len, n, i, k;

	*list = NULL;
	*count = 0;
	if(tp->format != 8)
		return XConverterNotFound;
	utf8 = XInternAtom(dpy, "UTF8_STRING", False);
	ctext = XInternAtom(dpy, "COMPOUND_TEXT", False);
	if(tp->encoding != XA_STRING && tp->encoding != utf8 && tp->encoding != ctext)
		return XConverterNotFound;
	buf = malloc(2 * tp->nitems + 1);
	if(buf == NULL)
		return XNoMemory;
	if(tp->encoding == utf8){
		memcpy(buf, tp->value, tp->nitems);
		len = tp->nitems;
	}else
		len = latin1toutf8(tp->value, tp->nitems, buf);
	buf[len] = '\0';
	n = 1;
	for(i = 0; i < len; i++)
		if(buf[i] == '\0' && i + 1 < len)
			n++;
	v = malloc((n + 1) * sizeof *v);
	if(v == NULL){
		free(buf);
		return XNoMemory;
	}
	v[0] = buf;
	for(i = 0, k = 1; i < len && k < n; i++)
		if(buf[i] == '\0')
			v[k++] = buf + i + 1;
	v[n] = NULL;
	*list = v;
	*count = n;
	return Success;
}

int
XmbTextPropertyToTextList(Display *dpy, const XTextProperty *tp, char ***list,
	int *count)
{
	return proptoutf8(dpy, tp, list, count);
}

int
Xutf8TextPropertyToTextList(Display *dpy, const XTextProperty *tp, char ***list,
	int *count)
{
	return proptoutf8(dpy, tp, list, count);
}

int
XwcTextPropertyToTextList(Display *dpy, const XTextProperty *tp, wchar_t ***list,
	int *count)
{
	char **u;
	wchar_t **v, *buf;
	int n, i, r, total, k;

	*list = NULL;
	*count = 0;
	r = proptoutf8(dpy, tp, &u, &n);
	if(r != Success)
		return r;
	total = 0;
	for(i = 0; i < n; i++)
		total += strlen(u[i]) + 1;
	buf = malloc(total * sizeof *buf);
	v = malloc((n + 1) * sizeof *v);
	if(buf == NULL || v == NULL){
		free(buf);
		free(v);
		XFreeStringList(u);
		return XNoMemory;
	}
	k = 0;
	for(i = 0; i < n; i++){
		v[i] = buf + k;
		k += utf8towc(u[i], strlen(u[i]), buf + k, total - k);
		buf[k++] = 0;
	}
	v[n] = NULL;
	XFreeStringList(u);
	*list = v;
	*count = n;
	return Success;
}

void
XwcFreeStringList(wchar_t **list)
{
	if(list != NULL){
		free(list[0]);
		free(list);
	}
}

/*
 * Code points to a text property.  Latin-1 text is written as STRING (which
 * COMPOUND_TEXT is too, for that text); anything wider becomes UTF8_STRING,
 * except under XStringStyle, which has no way to say it -- there each such
 * character becomes '?' and is counted, the count being the return value,
 * as libX11 counts unconvertible characters.
 */
static int
wctoprop(Display *dpy, wchar_t **list, int count, XICCEncodingStyle style,
	XTextProperty *tp)
{
	unsigned char *buf, *p;
	int i, total, latin, bad;
	wchar_t *w;

	total = 0;
	latin = 1;
	for(i = 0; i < count; i++){
		for(w = list[i]; *w != 0; w++){
			total += 4;
			if(*w > 0xFF)
				latin = 0;
		}
		total++;
	}
	buf = malloc(total + 1);
	if(buf == NULL)
		return XNoMemory;
	p = buf;
	bad = 0;
	for(i = 0; i < count; i++){
		for(w = list[i]; *w != 0; w++){
			if(latin || style == XStringStyle){
				if(*w > 0xFF){
					*p++ = '?';
					bad++;
				}else
					*p++ = *w;
			}else if(*w < 0x80)
				*p++ = *w;
			else if(*w < 0x800){
				*p++ = 0xC0 | *w >> 6;
				*p++ = 0x80 | (*w & 0x3F);
			}else if(*w < 0x10000){
				*p++ = 0xE0 | *w >> 12;
				*p++ = 0x80 | (*w >> 6 & 0x3F);
				*p++ = 0x80 | (*w & 0x3F);
			}else{
				*p++ = 0xF0 | *w >> 18;
				*p++ = 0x80 | (*w >> 12 & 0x3F);
				*p++ = 0x80 | (*w >> 6 & 0x3F);
				*p++ = 0x80 | (*w & 0x3F);
			}
		}
		if(i < count - 1)
			*p++ = '\0';
	}
	*p = '\0';
	tp->value = buf;
	tp->nitems = p - buf;
	tp->format = 8;
	tp->encoding = (latin || style == XStringStyle) ? XA_STRING
		: XInternAtom(dpy, "UTF8_STRING", False);
	return bad;
}

int
XwcTextListToTextProperty(Display *dpy, wchar_t **list, int count,
	XICCEncodingStyle style, XTextProperty *tp)
{
	return wctoprop(dpy, list, count, style, tp);
}

/* the same, from UTF-8: decoded first, so one encoder decides */
int
Xutf8TextListToTextProperty(Display *dpy, char **list, int count,
	XICCEncodingStyle style, XTextProperty *tp)
{
	wchar_t **w;
	int i, n, r;

	w = calloc(count + 1, sizeof *w);
	if(w == NULL)
		return XNoMemory;
	for(i = 0; i < count; i++){
		n = strlen(list[i]);
		w[i] = malloc((n + 1) * sizeof **w);
		if(w[i] == NULL){
			r = XNoMemory;
			goto out;
		}
		w[i][utf8towc(list[i], n, w[i], n)] = 0;
	}
	r = wctoprop(dpy, w, count, style, tp);
out:
	for(i = 0; i < count; i++)
		free(w[i]);
	free(w);
	return r;
}

/*
 * Motif's set: the screen accessors behind the macros, the colormap calls a
 * TrueColor screen answers trivially, text extents from the font's own
 * ascent and descent, and the output-method calls answered as "no output
 * method", which Motif's Text takes as no vertical text.
 */
Screen*
XScreenOfDisplay(Display *dpy, int scr)
{
	return ScreenOfDisplay(dpy, scr);
}

int
XScreenCount(Display *dpy)
{
	return ScreenCount(dpy);
}

int
XWidthOfScreen(Screen *s)
{
	return WidthOfScreen(s);
}

int
XHeightOfScreen(Screen *s)
{
	return HeightOfScreen(s);
}

/* the last request issued, which is the last one "processed": nothing waits */
unsigned long
XLastKnownRequestProcessed(Display *dpy)
{
	return ((struct _XDisplay*)dpy)->request;
}

/* libdraw cursors are 16x16 and nothing else */
Status
XQueryBestCursor(Display *dpy, Drawable d, unsigned int w, unsigned int h,
	unsigned int *rw, unsigned int *rh)
{
	UNUSED(dpy);
	UNUSED(d);
	UNUSED(w);
	UNUSED(h);
	*rw = 16;
	*rh = 16;
	return 1;
}

int
XStoreColor(Display *dpy, Colormap cmap, XColor *def)
{
	return XStoreColors(dpy, cmap, def, 1);
}

/* one colormap, always installed */
int
XInstallColormap(Display *dpy, Colormap cmap)
{
	UNUSED(dpy);
	UNUSED(cmap);
	return 1;
}

Colormap*
XListInstalledColormaps(Display *dpy, Window w, int *n)
{
	Colormap *c;

	UNUSED(w);
	*n = 0;
	c = malloc(sizeof *c);
	if(c == NULL)
		return NULL;
	c[0] = DefaultColormap(dpy, DefaultScreen(dpy));
	*n = 1;
	return c;
}

/* WM_COLORMAP_WINDOWS, a list of windows, kept as a property like X keeps it */
Status
XSetWMColormapWindows(Display *dpy, Window w, Window *wins, int count)
{
	Atom prop;

	prop = XInternAtom(dpy, "WM_COLORMAP_WINDOWS", False);
	if(prop == None)
		return 0;
	XChangeProperty(dpy, w, prop, XA_WINDOW, 32, PropModeReplace,
		(unsigned char*)wins, count);
	return 1;
}

Status
XGetWMColormapWindows(Display *dpy, Window w, Window **wins, int *count)
{
	Atom prop, type;
	int format;
	unsigned long n, after;
	unsigned char *data;

	*wins = NULL;
	*count = 0;
	prop = XInternAtom(dpy, "WM_COLORMAP_WINDOWS", True);
	if(prop == None)
		return 0;
	data = NULL;
	if(XGetWindowProperty(dpy, w, prop, 0, 1000000, False, XA_WINDOW, &type,
	    &format, &n, &after, &data) != Success || type != XA_WINDOW
	    || format != 32){
		if(data != NULL)
			XFree(data);
		return 0;
	}
	*wins = (Window*)data;
	*count = (int)n;
	return 1;
}

static void
textext(XFontStruct *fs, int width, int *dir, int *asc, int *desc,
	XCharStruct *all)
{
	*dir = FontLeftToRight;
	*asc = fs != NULL ? fs->ascent : 0;
	*desc = fs != NULL ? fs->descent : 0;
	all->lbearing = 0;
	all->rbearing = width;
	all->width = width;
	all->ascent = *asc;
	all->descent = *desc;
	all->attributes = 0;
}

int
XTextExtents(XFontStruct *fs, _Xconst char *s, int n, int *dir, int *asc,
	int *desc, XCharStruct *all)
{
	textext(fs, XTextWidth(fs, (char*)s, n), dir, asc, desc, all);
	return 1;
}

int
XTextExtents16(XFontStruct *fs, _Xconst XChar2b *s, int n, int *dir,
	int *asc, int *desc, XCharStruct *all)
{
	textext(fs, XTextWidth16(fs, (XChar2b*)s, n), dir, asc, desc, all);
	return 1;
}

/* there is no input method, so nothing is ever left uncommitted */
char*
XmbResetIC(XIC ic)
{
	UNUSED(ic);
	return NULL;
}

/* no output method: Motif then never asks for vertical text */
XOM
XOMOfOC(XOC oc)
{
	UNUSED(oc);
	return NULL;
}

char*
XGetOMValues(XOM om, ...)
{
	va_list a;
	char *name;

	UNUSED(om);
	va_start(a, om);
	name = va_arg(a, char*);
	va_end(a);
	return name != NULL ? name : "";
}

/* orientation is the one value asked for, and it is always left to right */
char*
XGetOCValues(XOC oc, ...)
{
	va_list a;
	char *name;
	XOrientation *o;

	UNUSED(oc);
	va_start(a, oc);
	while((name = va_arg(a, char*)) != NULL){
		if(strcmp(name, XNOrientation) != 0){
			va_end(a);
			return name;
		}
		o = va_arg(a, XOrientation*);
		*o = XOMOrientation_LTR_TTB;
	}
	va_end(a);
	return NULL;
}

/* only the orientation it already has can be set */
char*
XSetOCValues(XOC oc, ...)
{
	va_list a;
	char *name;
	int o;

	UNUSED(oc);
	va_start(a, oc);
	while((name = va_arg(a, char*)) != NULL){
		if(strcmp(name, XNOrientation) != 0){
			va_end(a);
			return name;
		}
		o = va_arg(a, int);
		if(o != XOMOrientation_LTR_TTB){
			va_end(a);
			return name;
		}
	}
	va_end(a);
	return NULL;
}

/* regions are kept as bounding boxes (xs_region.c), so equal boxes are equal */
Bool
XEqualRegion(Region a, Region b)
{
	XRectangle ra, rb;

	if(XEmptyRegion(a) || XEmptyRegion(b))
		return XEmptyRegion(a) && XEmptyRegion(b);
	XClipBox(a, &ra);
	XClipBox(b, &rb);
	return ra.x == rb.x && ra.y == rb.y && ra.width == rb.width
		&& ra.height == rb.height;
}

/*
 * For Tk's unix backend (tkUnixEvent.c, tkUnixWm.c, tkBind.c, tkUnixSend.c):
 * there is no screen saver, no host access list and no input-method server,
 * so each of these answers what an X server with none of them would.
 */
int
XForceScreenSaver(Display *dpy, int mode)
{
	(void)dpy; (void)mode;
	return 1;
}

int
XResetScreenSaver(Display *dpy)
{
	(void)dpy;
	return 1;
}

/* the request round trip that checks a connection: there is no connection */
int
XNoOp(Display *dpy)
{
	(void)dpy;
	return 1;
}

Window
XRootWindow(Display *dpy, int scr)
{
	return RootWindow(dpy, scr);
}

/*
 * Host access control is ON with an empty list: the strictest a server can
 * answer, and the true one here, since this `server' is inside the process
 * and no other client can connect to it at all.  It said OFF, as an X server
 * run -ac does, and Tk's send -- which runs a command arriving in a property
 * only when ServerSecure says nobody else could have put it there -- ignored
 * every one as `X server insecure'.
 */
XHostAddress*
XListHosts(Display *dpy, int *nhosts, Bool *state)
{
	(void)dpy;
	if(nhosts != NULL)
		*nhosts = 0;
	if(state != NULL)
		*state = True;
	return NULL;
}

int
XSetIconName(Display *dpy, Window w, _Xconst char *name)
{
	return XChangeProperty(dpy, w, XA_WM_ICON_NAME, XA_STRING, 8, PropModeReplace,
		(unsigned char*)name, name != NULL ? (int)strlen(name) : 0);
}

/*
 * No input-method server will ever appear, so there is nothing to be told
 * about: False is libX11's answer when it cannot register the callback, and
 * Tk then opens its IM (or does without) at startup as it would anyway.
 */
Bool
XRegisterIMInstantiateCallback(Display *dpy, struct _XrmHashBucketRec *rdb,
	char *name, char *class, XIDProc cb, XPointer data)
{
	(void)dpy; (void)rdb; (void)name; (void)class; (void)cb; (void)data;
	return False;
}

Bool
XUnregisterIMInstantiateCallback(Display *dpy, struct _XrmHashBucketRec *rdb,
	char *name, char *class, XIDProc cb, XPointer data)
{
	(void)dpy; (void)rdb; (void)name; (void)class; (void)cb; (void)data;
	return False;
}

/* names the first argument not set; every one is, as there is nothing to set */
char*
XSetIMValues(XIM im, ...)
{
	(void)im;
	return NULL;
}

/* every colormap is the default one, but the attribute is the window's to read back */
int
XSetWindowColormap(Display *dpy, Window w, Colormap cmap)
{
	XSetWindowAttributes a;

	a.colormap = cmap;
	return XChangeWindowAttributes(dpy, w, CWColormap, &a);
}

/*
 * ICCCM's restack of a top-level through the window manager.  There is no
 * window manager here, so the request goes to the window itself, which is
 * what libX11 does when the window is not managed.
 */
Status
XReconfigureWMWindow(Display *dpy, Window w, int scr, unsigned int mask, XWindowChanges *changes)
{
	(void)scr;
	return XConfigureWindow(dpy, w, mask, changes) != 0;
}
