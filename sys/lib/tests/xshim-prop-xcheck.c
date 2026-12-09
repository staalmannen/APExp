/*
 * xshim-prop-xcheck.c -- a HOST check of xshim's property store (xs_prop.c)
 * and in-process selections (xs_sel.c), over the real window tree (xs_win.c),
 * with the event queue replaced by a recorder.  Run xshim-prop-xcheck.sh.
 *
 * Why: Xt's selection code reads properties in pieces, and XGetWindowProperty
 * counts its offset and length in 32-bit units whatever the property's format,
 * while bytes_after is in bytes.  A unit slip there is silent: the data comes
 * back, just the wrong part of it.  Control: `start = long_offset' in place of
 * `start = 4 * long_offset / unit' fails exactly the offset check (run once,
 * recorded).  On the host format 32 is 8-byte longs; under kencc 4.
 */
#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"
/* the recorder replaces event.c; the display pointer is a token */

#define PropModeReplace 0
#define PropModePrepend 1
#define PropModeAppend 2
int XChangeProperty(void*, Window, Atom, Atom, int, int, unsigned char*, int);
int XDeleteProperty(void*, Window, Atom);
int XGetWindowProperty(void*, Window, Atom, long, long, Bool, Atom, Atom*, int*, unsigned long*, unsigned long*, unsigned char**);
int XSetSelectionOwner(void*, Atom, Window, Time);
Window XGetSelectionOwner(void*, Atom);
int XConvertSelection(void*, Atom, Atom, Atom, Window, Time);
void *_MALLOCZ(int n, int clr){ void *p = malloc(n); if(p && clr) memset(p, 0, n); return p; }
void *xs_xdisplay(void){ return (void*)0x1234; }
static XEvent ev[16]; static int nev; static int props[16]; static int npropev;
void xs_event_property(xs_win *w, Atom a, int state){ if(w->mask & PropertyChangeMask){ props[npropev++] = state; } }
void xs_event_queue(XEvent *e){ ev[nev++] = *e; }
static int f;
static void ok(int c, char *m){ printf("%s: %s\n", c?"PASS":"FAIL", m); f += !c; }
int main(void){
	xs_win *a, *b; Atom t; int fmt; unsigned long n, after; unsigned char *d; long l[3] = {10, 20, 30};
	xs_win_setroot(0,0,100,100);
	a = xs_win_create(xs_win_root(), 0,0,10,10, 0, PropertyChangeMask);
	b = xs_win_create(xs_win_root(), 0,0,10,10, 0, 0);
	ok(XChangeProperty(0, a->id, 100, 31, 8, PropModeReplace, (unsigned char*)"hello", 5), "replace accepted");
	ok(npropev == 1 && props[0] == PropertyNewValue, "PropertyNotify NewValue sent to a selecting window");
	XChangeProperty(0, a->id, 100, 31, 8, PropModeAppend, (unsigned char*)" world", 6);
	XGetWindowProperty(0, a->id, 100, 0, 100, False, AnyPropertyType, &t, &fmt, &n, &after, &d);
	ok(t == 31 && fmt == 8 && n == 11 && after == 0 && strcmp((char*)d, "hello world") == 0, "append, read whole, terminated");
	free(d);
	XGetWindowProperty(0, a->id, 100, 1, 1, False, AnyPropertyType, &t, &fmt, &n, &after, &d);
	ok(n == 4 && memcmp(d, "o wo", 4) == 0 && after == 3, "offset and length in 32-bit units, bytes_after");
	free(d);
	XGetWindowProperty(0, a->id, 100, 0, 1, False, 99, &t, &fmt, &n, &after, &d);
	ok(t == 31 && fmt == 8 && n == 0 && after == 11 && d == nil, "wrong type: type, format and size, no data");
	ok(XGetWindowProperty(0, a->id, 100, 3, 1, False, AnyPropertyType, &t, &fmt, &n, &after, &d) == 2, "offset past the end is BadValue");
	ok(XChangeProperty(0, a->id, 100, 32, 8, PropModeAppend, (unsigned char*)"x", 1) == 0, "append of another type refused");
	XChangeProperty(0, a->id, 101, 6, 32, PropModeReplace, (unsigned char*)l, 3);
	XGetWindowProperty(0, a->id, 101, 1, 2, False, 6, &t, &fmt, &n, &after, &d);
	ok(fmt == 32 && n == 2 && ((long*)d)[0] == 20 && ((long*)d)[1] == 30 && after == 0, "format 32 read as longs");
	free(d);
	npropev = 0;
	XGetWindowProperty(0, a->id, 101, 0, 3, True, 6, &t, &fmt, &n, &after, &d);
	free(d);
	XGetWindowProperty(0, a->id, 101, 0, 3, False, AnyPropertyType, &t, &fmt, &n, &after, &d);
	ok(t == None && npropev == 1 && props[0] == PropertyDelete, "delete on complete read, with PropertyDelete");
	XChangeProperty(0, b->id, 100, 31, 8, PropModeReplace, (unsigned char*)"q", 1);
	ok(npropev == 1, "no event for a window that does not select it");
	/* selections */
	nev = 0;
	XConvertSelection(0, 1, 31, 200, b->id, 0);
	ok(nev == 1 && ev[0].type == SelectionNotify && ev[0].xselection.property == None && ev[0].xselection.requestor == b->id, "no owner: SelectionNotify with None");
	XSetSelectionOwner(0, 1, a->id, 5);
	ok(XGetSelectionOwner(0, 1) == a->id && nev == 1, "owner set, nobody cleared");
	XConvertSelection(0, 1, 31, 200, b->id, 7);
	ok(nev == 2 && ev[1].type == SelectionRequest && ev[1].xselectionrequest.owner == a->id && ev[1].xselectionrequest.requestor == b->id && ev[1].xselectionrequest.property == 200, "owner: SelectionRequest to the owner");
	XSetSelectionOwner(0, 1, b->id, 8);
	ok(nev == 3 && ev[2].type == SelectionClear && ev[2].xselectionclear.window == a->id, "new owner: SelectionClear to the old");
	xs_win_destroy(b);
	ok(XGetSelectionOwner(0, 1) == None, "a destroyed window owns nothing");
	printf("%d failure(s)\n", f); return f != 0;
}
