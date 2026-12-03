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
 * XChangeProperty and XSendEvent, as it would with a server.  rio's snarf
 * buffer is not connected yet.
 */

typedef struct Sel Sel;
struct Sel {
	Atom	name;
	Window	owner;
	Time	time;
};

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
	return 1;
}

Window
XGetSelectionOwner(Display *dpy, Atom selection)
{
	Sel *s;

	USED(dpy);
	s = findsel(selection, 0);
	if(s == nil)
		return None;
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
