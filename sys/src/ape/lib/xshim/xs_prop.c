#include <u.h>
#include <libc.h>
#include <draw.h>
#include "xshim_p.h"

/*
 * Window properties, kept in the process: there is no server.  Each window
 * holds a list of properties.  The X request units are kept exactly: offsets
 * and lengths in XGetWindowProperty are in 32-bit units, and bytes_after is in
 * the property's own format, so clients that read a property in pieces (as Xt's
 * selection code does) get the same answers a server would give.  Format-32
 * data is held as longs, as Xlib holds it in client memory.
 */

#define	Success		0
#define	BadValue	2
#define	BadMatch	8

static int
elemsize(int format)
{
	switch(format){
	case 8:
		return 1;
	case 16:
		return sizeof(short);
	case 32:
		return sizeof(long);
	}
	return 0;
}

static xs_prop*
findprop(xs_win *w, Atom name, xs_prop ***linkp)
{
	xs_prop **pp;

	for(pp = &w->props; *pp != nil; pp = &(*pp)->next)
		if((*pp)->name == name){
			if(linkp != nil)
				*linkp = pp;
			return *pp;
		}
	return nil;
}

int
XChangeProperty(Display *dpy, Window w, Atom property, Atom type, int format,
	int mode, unsigned char *data, int nelements)
{
	xs_win *win;
	xs_prop *p;
	unsigned char *nd;
	int es;
	unsigned long n;

	USED(dpy);
	win = xs_win_find(w);
	es = elemsize(format);
	if(win == nil || es == 0 || nelements < 0)
		return 0;
	p = findprop(win, property, nil);
	if(p != nil && mode != PropModeReplace && (p->type != type || p->format != format))
		return 0;	/* BadMatch: a prepend or append must keep type and format */
	if(p == nil){
		p = mallocz(sizeof *p, 1);
		if(p == nil)
			return 0;
		p->name = property;
		p->next = win->props;
		win->props = p;
		mode = PropModeReplace;
	}
	if(mode == PropModeReplace){
		nd = malloc(nelements * es + 1);
		if(nd == nil)
			return 0;
		memmove(nd, data, nelements * es);
		free(p->data);
		p->data = nd;
		p->nitems = nelements;
	} else {
		n = p->nitems + nelements;
		nd = malloc(n * es + 1);
		if(nd == nil)
			return 0;
		if(mode == PropModePrepend){
			memmove(nd, data, nelements * es);
			memmove(nd + nelements * es, p->data, p->nitems * es);
		} else {
			memmove(nd, p->data, p->nitems * es);
			memmove(nd + p->nitems * es, data, nelements * es);
		}
		free(p->data);
		p->data = nd;
		p->nitems = n;
	}
	p->type = type;
	p->format = format;
	xs_event_property(win, property, PropertyNewValue);
	return 1;
}

int
XDeleteProperty(Display *dpy, Window w, Atom property)
{
	xs_win *win;
	xs_prop *p, **link;

	USED(dpy);
	win = xs_win_find(w);
	if(win == nil)
		return 0;
	p = findprop(win, property, &link);
	if(p == nil)
		return 1;
	*link = p->next;
	free(p->data);
	free(p);
	xs_event_property(win, property, PropertyDelete);
	return 1;
}

int
XGetWindowProperty(Display *dpy, Window w, Atom property, long long_offset,
	long long_length, Bool delete, Atom req_type, Atom *actual_type,
	int *actual_format, unsigned long *nitems, unsigned long *bytes_after,
	unsigned char **prop)
{
	xs_win *win;
	xs_prop *p;
	unsigned long unit, start, count, total;
	int es;
	unsigned char *out;

	*actual_type = None;
	*actual_format = 0;
	*nitems = 0;
	*bytes_after = 0;
	*prop = nil;
	win = xs_win_find(w);
	if(win == nil)
		return BadValue;
	p = findprop(win, property, nil);
	if(p == nil)
		return Success;
	unit = p->format / 8;
	total = p->nitems * unit;		/* the property's length in bytes */
	*actual_type = p->type;
	*actual_format = p->format;
	if(req_type != AnyPropertyType && req_type != p->type){
		*bytes_after = total;
		return Success;
	}
	if(4 * (unsigned long)long_offset > total)
		return BadValue;
	start = 4 * long_offset / unit;
	count = 4 * long_length / unit;
	if(start + count > p->nitems)
		count = p->nitems - start;
	es = elemsize(p->format);
	out = malloc(count * es + 1);
	if(out == nil)
		return BadValue;
	memmove(out, p->data + start * es, count * es);
	out[count * es] = 0;		/* as Xlib does: the data is always terminated */
	*prop = out;
	*nitems = count;
	*bytes_after = (p->nitems - start - count) * unit;
	if(delete && *bytes_after == 0)
		XDeleteProperty(dpy, w, property);
	return Success;
}

/* the window's name, as WM_NAME */
int
XStoreName(Display *dpy, Window w, char *name)
{
	return XChangeProperty(dpy, w, XA_WM_NAME, XA_STRING, 8, PropModeReplace,
		(unsigned char*)name, name != nil ? strlen(name) : 0);
}

/* libX11's internal hostname hook, used by XSetWMClientMachine (SetTxtProp.c) */
int
_XGetHostname(char *buf, int maxlen)
{
	char *s;
	int n;

	if(maxlen <= 0 || buf == nil)
		return 0;
	s = getenv("sysname");
	if(s == nil)
		s = "plan9";
	n = strlen(s);
	if(n >= maxlen)
		n = maxlen - 1;
	memmove(buf, s, n);
	buf[n] = 0;
	return n;
}
