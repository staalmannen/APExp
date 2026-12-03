#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * Selections, within the process.  There is one client, so ownership is a
 * table and the protocol is the events alone: XSetSelectionOwner tells the old
 * owner with SelectionClear, and XConvertSelection asks the owner with
 * SelectionRequest, or answers SelectionNotify with property None itself when
 * there is no owner.  The owner then answers the requestor through
 * XChangeProperty and XSendEvent, as it would with a server.
 *
 * rio's snarf buffer (/dev/snarf) is connected to PRIMARY and CLIPBOARD, as
 * if another X client held them:
 *
 *	copy:	when the program takes either, xshim asks the new owner for
 *		UTF8_STRING (then STRING) on a hidden window of its own, and
 *		writes the answer to /dev/snarf.  Taking PRIMARY is what an X
 *		program does when text is SELECTED, so selecting is copying
 *		here, as it is between X programs.
 *	paste:	a conversion of either is answered from /dev/snarf when
 *		nothing in the process owns it, or when the snarf buffer no
 *		longer holds what xshim last wrote or read -- something
 *		outside snarfed since -- and then the old owner is told it
 *		lost the selection, as a server would tell it.
 *
 * /dev/snarf is UTF-8.  STRING (and TEXT and COMPOUND_TEXT, which a Latin-1
 * string is a valid instance of) is Latin-1, so a rune above 0xFF becomes
 * '?' there; UTF8_STRING carries everything.  A selection too big for one
 * property (Xt's INCR, above 256K) is not exported.
 */

typedef struct Sel Sel;
struct Sel {
	Atom	name;
	Window	owner;
	Time	time;
};

/* xs_sel.c includes libdraw, so the Xlib calls it makes are declared here */
extern Atom	XInternAtom(Display*, char*, int);
extern int	XChangeProperty(Display*, Window, Atom, Atom, int, int, unsigned char*, int);
extern int	XGetWindowProperty(Display*, Window, Atom, long, long, int, Atom, Atom*,
			int*, unsigned long*, unsigned long*, unsigned char**);
extern int	XDeleteProperty(Display*, Window, Atom);

#ifndef XA_PRIMARY
#define XA_PRIMARY	((Atom)1)
#endif
#ifndef XA_ATOM
#define XA_ATOM	((Atom)4)
#endif

/* the snarf file; the host harness points it elsewhere */
char	*xs_snarffile = "/dev/snarf";

enum { NSEL = 16 };
static Sel	sels[NSEL];
static int	nsel;

static Sel*
findsel(Atom name, int make)
{
	int i;

	for(i = 0; i < nsel; i++)
		if(sels[i].name == name)
			return &sels[i];
	if(!make || nsel == NSEL)
		return nil;
	sels[nsel].name = name;
	sels[nsel].owner = None;
	sels[nsel].time = CurrentTime;
	return &sels[nsel++];
}

static Window	liveowner(Sel*);
static void	exportsel(Atom, Atom);

static Atom	aclip, autf8, atargets, atext, actext, asnarfprop;
static XID	snarfwin;	/* the hidden window the owner answers on */
static char	*lastsnarf;	/* what /dev/snarf held when xshim last touched it */

static void
atoms(void)
{
	if(aclip != None)
		return;
	aclip = XInternAtom(nil, "CLIPBOARD", 0);
	autf8 = XInternAtom(nil, "UTF8_STRING", 0);
	atargets = XInternAtom(nil, "TARGETS", 0);
	atext = XInternAtom(nil, "TEXT", 0);
	actext = XInternAtom(nil, "COMPOUND_TEXT", 0);
	asnarfprop = XInternAtom(nil, "_XSHIM_SNARF", 0);
}

static Atom
utf8atom(void)
{
	atoms();
	return autf8;
}

static int
issnarfsel(Atom sel)
{
	atoms();
	return sel == XA_PRIMARY || sel == aclip;
}

/* the whole snarf buffer, NUL-terminated, or nil if there is none */
static char*
readsnarf(void)
{
	char *b, *nb;
	long n, m, cap;
	int fd;

	if((fd = open(xs_snarffile, O_RDONLY)) < 0)
		return nil;
	cap = 1024;
	n = 0;
	b = malloc(cap + 1);
	while(b != nil && (m = read(fd, b + n, cap - n)) > 0){
		n += m;
		if(n == cap){
			cap *= 2;
			nb = realloc(b, cap + 1);
			if(nb == nil)
				free(b);
			b = nb;
		}
	}
	close(fd);
	if(b != nil)
		b[n] = 0;
	return b;
}

static void
remember(char *t)
{
	free(lastsnarf);
	lastsnarf = t != nil ? strdup(t) : nil;
}

static void
writesnarf(char *t, long n)
{
	int fd;
	char *c;

	if((fd = open(xs_snarffile, O_WRONLY|O_TRUNC)) < 0)
		return;
	write(fd, t, n);
	close(fd);
	c = malloc(n + 1);
	if(c == nil)
		return;
	memmove(c, t, n);
	c[n] = 0;
	free(lastsnarf);
	lastsnarf = c;
}

/* Latin-1 to UTF-8 and back: the other side of STRING */
static char*
latin1toutf(uchar *p, long n)
{
	char *b, *q;
	Rune r;
	long i;

	b = malloc(2*n + 1);
	if(b == nil)
		return nil;
	q = b;
	for(i = 0; i < n; i++){
		r = p[i];
		q += runetochar(q, &r);
	}
	*q = 0;
	return b;
}

static char*
utftolatin1(char *s, long *np)
{
	char *b, *q;
	Rune r;

	b = malloc(strlen(s) + 1);
	if(b == nil)
		return nil;
	for(q = b; *s != 0; ){
		s += chartorune(&r, s);
		*q++ = r <= 0xFF ? r : '?';
	}
	*q = 0;
	*np = q - b;
	return b;
}

/* ask the owner of sel for it as target, on the hidden window */
static void
exportsel(Atom sel, Atom target)
{
	Sel *s;
	xs_win *w;
	XEvent xe;

	s = findsel(sel, 0);
	if(s == nil || liveowner(s) == None)
		return;
	if(snarfwin == 0 || xs_win_find(snarfwin) == nil){
		w = xs_win_create(xs_win_root(), -10, -10, 1, 1, 0, 0);
		if(w == nil)
			return;
		snarfwin = w->id;
	}
	memset(&xe, 0, sizeof xe);
	xe.xselectionrequest.type = SelectionRequest;
	xe.xselectionrequest.display = xs_xdisplay();
	xe.xselectionrequest.owner = s->owner;
	xe.xselectionrequest.requestor = snarfwin;
	xe.xselectionrequest.selection = sel;
	xe.xselectionrequest.target = target;
	xe.xselectionrequest.property = asnarfprop;
	xe.xselectionrequest.time = CurrentTime;
	xs_event_queue(&xe);
}

/*
 * The owner's answer to exportsel, sent to the hidden window, which is never
 * queued: the text goes to /dev/snarf.  A refusal of UTF8_STRING asks again
 * for STRING.  Called by XSendEvent; 1 if the event was this.
 */
int
xs_sel_answer(Window to, XEvent *e)
{
	Atom type;
	int format;
	unsigned long n, after;
	uchar *data;
	char *u;

	if(snarfwin == 0 || to != snarfwin)
		return 0;
	if(e->type != SelectionNotify)
		return 1;
	if(e->xselection.property == None){
		if(e->xselection.target == autf8)
			exportsel(e->xselection.selection, XA_STRING);
		return 1;
	}
	data = nil;
	if(XGetWindowProperty(nil, snarfwin, e->xselection.property, 0, 1<<24, 1,
	    AnyPropertyType, &type, &format, &n, &after, &data) != Success
	|| data == nil || format != 8)
		goto out;
	if(type == autf8)
		writesnarf((char*)data, n);
	else if(type == XA_STRING || type == atext || type == actext){
		if((u = latin1toutf(data, n)) != nil){
			writesnarf(u, strlen(u));
			free(u);
		}
	}
	/* anything else -- INCR above all -- is left alone */
out:
	free(data);
	return 1;
}

/*
 * Whether the snarf buffer t is newer than the process's own owner of sel:
 * there is no owner, or t is not what xshim last wrote or read, in which case
 * the owner has lost the selection to whoever snarfed, and is told so.
 */
static int
outside(Sel *s, Atom sel, char *t, Time time)
{
	XEvent xe;

	if(s == nil || liveowner(s) == None)
		return 1;
	if(lastsnarf != nil && strcmp(t, lastsnarf) == 0)
		return 0;
	memset(&xe, 0, sizeof xe);
	xe.xselectionclear.type = SelectionClear;
	xe.xselectionclear.display = xs_xdisplay();
	xe.xselectionclear.window = s->owner;
	xe.xselectionclear.selection = sel;
	xe.xselectionclear.time = time;
	xs_event_queue(&xe);
	s->owner = None;
	return 1;
}

/*
 * Before a press or a key: has something outside snarfed since the process
 * took PRIMARY or CLIPBOARD?  Xt pastes between its own widgets from its own
 * bookkeeping, never asking xshim, so the owner has to be told it lost the
 * selection before the event that pastes.  Reads the snarf buffer only while
 * the process owns one of the two.
 */
void
xs_sel_poll(void)
{
	char *t;
	int i;

	t = nil;
	for(i = 0; i < nsel; i++){
		if(!issnarfsel(sels[i].name) || liveowner(&sels[i]) == None)
			continue;
		if(t == nil && (t = readsnarf()) == nil)
			return;
		outside(&sels[i], sels[i].name, t, CurrentTime);
	}
	free(t);
}

/*
 * Answer a conversion of PRIMARY or CLIPBOARD from /dev/snarf, if that is
 * where the selection now is; 0 to let the owner answer instead.
 */
static int
fromsnarf(Sel *s, Atom sel, Atom target, Atom property, Window requestor,
	Time time)
{
	char *t, *l;
	long n;
	Atom list[5];
	XEvent xe;
	int ok;

	t = readsnarf();
	if(t == nil)
		return 0;	/* no snarf buffer: the process is on its own */
	if(!outside(s, sel, t, time)){
		free(t);
		return 0;	/* still ours: the owner is fresher */
	}
	remember(t);
	if(property == None)
		property = target;	/* an obsolete requestor, as ICCCM allows */
	ok = 1;
	if(target == atargets){
		list[0] = atargets;
		list[1] = autf8;
		list[2] = XA_STRING;
		list[3] = atext;
		list[4] = actext;
		XChangeProperty(nil, requestor, property, XA_ATOM, 32, PropModeReplace,
			(uchar*)list, 5);
	}else if(target == autf8)
		XChangeProperty(nil, requestor, property, autf8, 8, PropModeReplace,
			(uchar*)t, strlen(t));
	else if(target == XA_STRING || target == atext || target == actext){
		l = utftolatin1(t, &n);
		if(l != nil)
			XChangeProperty(nil, requestor, property,
				target == actext ? actext : XA_STRING, 8,
				PropModeReplace, (uchar*)l, n);
		free(l);
	}else
		ok = 0;
	free(t);
	memset(&xe, 0, sizeof xe);
	xe.xselection.type = SelectionNotify;
	xe.xselection.display = xs_xdisplay();
	xe.xselection.requestor = requestor;
	xe.xselection.selection = sel;
	xe.xselection.target = target;
	xe.xselection.property = ok ? property : None;
	xe.xselection.time = time;
	xs_event_queue(&xe);
	return 1;
}

/* a destroyed window owns nothing */
static Window
liveowner(Sel *s)
{
	if(s->owner != None && xs_win_find(s->owner) == nil)
		s->owner = None;
	return s->owner;
}

int
XSetSelectionOwner(Display *dpy, Atom selection, Window owner, Time time)
{
	Sel *s;
	xs_win *old;
	char *t;
	XEvent xe;

	USED(dpy);
	s = findsel(selection, 1);
	if(s == nil)
		return 0;
	if(owner != None && xs_win_find(owner) == nil)
		return 0;
	if(liveowner(s) != None && s->owner != owner){
		old = xs_win_find(s->owner);
		memset(&xe, 0, sizeof xe);
		xe.xselectionclear.type = SelectionClear;
		xe.xselectionclear.display = xs_xdisplay();
		xe.xselectionclear.window = old->id;
		xe.xselectionclear.selection = selection;
		xe.xselectionclear.time = time;
		xs_event_queue(&xe);
	}
	s->owner = owner;
	s->time = time;
	if(owner != None && issnarfsel(selection)){
		/*
		 * The snarf buffer as it is now is older than this owner, so
		 * the check Xt makes at once with XGetSelectionOwner must not
		 * take it for an outside snarf; the owner's answer replaces it.
		 */
		t = readsnarf();
		remember(t);
		free(t);
		exportsel(selection, utf8atom());
	}
	return 1;
}

Window
XGetSelectionOwner(Display *dpy, Atom selection)
{
	Sel *s;

	char *t;

	USED(dpy);
	s = findsel(selection, 0);
	if(s == nil)
		return None;
	/*
	 * Xt transfers between its own widgets without converting when it
	 * finds itself the owner, so an outside snarf must show here too.
	 */
	if(liveowner(s) != None && issnarfsel(selection) && (t = readsnarf()) != nil){
		outside(s, selection, t, CurrentTime);
		free(t);
	}
	return liveowner(s);
}

int
XConvertSelection(Display *dpy, Atom selection, Atom target, Atom property,
	Window requestor, Time time)
{
	Sel *s;
	XEvent xe;

	USED(dpy);
	if(xs_win_find(requestor) == nil)
		return 0;
	s = findsel(selection, 0);
	if(issnarfsel(selection) && fromsnarf(s, selection, target, property,
	    requestor, time))
		return 1;
	memset(&xe, 0, sizeof xe);
	if(s != nil && liveowner(s) != None){
		xe.xselectionrequest.type = SelectionRequest;
		xe.xselectionrequest.display = xs_xdisplay();
		xe.xselectionrequest.owner = s->owner;
		xe.xselectionrequest.requestor = requestor;
		xe.xselectionrequest.selection = selection;
		xe.xselectionrequest.target = target;
		xe.xselectionrequest.property = property;
		xe.xselectionrequest.time = time;
	}else{
		xe.xselection.type = SelectionNotify;
		xe.xselection.display = xs_xdisplay();
		xe.xselection.requestor = requestor;
		xe.xselection.selection = selection;
		xe.xselection.target = target;
		xe.xselection.property = None;
		xe.xselection.time = time;
	}
	xs_event_queue(&xe);
	return 1;
}
