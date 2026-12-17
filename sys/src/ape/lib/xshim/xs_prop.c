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

/* does w carry the property?  For the window-manager policy (window.c) */
int
xs_prop_has(xs_win *w, Atom name)
{
	return findprop(w, name, nil) != nil;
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
	if(win == nil){
		xs_xerror(3, 18, w);	/* BadWindow, X_ChangeProperty */
		return 0;
	}
	if(es == 0 || nelements < 0)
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

/*
 * XRotateWindowProperties: the value of names[i] moves to
 * names[(i + npositions) mod n].  Every name must already be a property of
 * the window, or nothing changes (BadMatch), as the protocol says.  Xlib's cut
 * buffers (XRotateBuffers, StBytes.c) are its one common caller.
 */
int
XRotateWindowProperties(Display *dpy, Window w, Atom *names, int n, int npositions)
{
	xs_win *win;
	xs_prop **p, tmp;
	int i, j, k;

	USED(dpy);
	win = xs_win_find(w);
	if(win == nil || n <= 0)
		return 0;
	p = malloc(n * sizeof *p);
	if(p == nil)
		return 0;
	for(i = 0; i < n; i++)
		if((p[i] = findprop(win, names[i], nil)) == nil){
			free(p);
			return 0;
		}
	k = npositions % n;
	if(k < 0)
		k += n;
	/* k single steps, each moving every value up one place */
	for(j = 0; j < k; j++){
		tmp = *p[n - 1];
		for(i = n - 1; i > 0; i--){
			p[i]->type = p[i - 1]->type;
			p[i]->format = p[i - 1]->format;
			p[i]->nitems = p[i - 1]->nitems;
			p[i]->data = p[i - 1]->data;
		}
		p[0]->type = tmp.type;
		p[0]->format = tmp.format;
		p[0]->nitems = tmp.nitems;
		p[0]->data = tmp.data;
	}
	for(i = 0; i < n; i++)
		xs_event_property(win, names[i], PropertyNewValue);
	free(p);
	return 1;
}
