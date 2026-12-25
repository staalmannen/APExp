#include <u.h>
#include <libc.h>
#include <draw.h>
#include <event.h>
#include "xshim_p.h"

/*
 * Events.  libdraw hands back one device event at a time; each becomes one or
 * more X events, routed through the window tree as X routes them: a pointer
 * event goes to the window under the pointer and propagates to the nearest
 * ancestor that selected it, and a key goes to the focus window the same way.
 * The queue GROWS, as Xlib's does.  It held 64 and dropped the newest without a
 * word, and mapping one Motif window makes more than that: xfile lost the
 * ConfigureNotify that sizes its shell and the Exposes of its menu bar.
 */
#define QMIN	64	/* a power of two times this is what it holds */

static XEvent	*queue;
static int	qmax;
static int	qhead, qlen;
static Mouse	lastmouse;
static XID	underid;	/* the window the pointer was last reported in */
static XID	grabid;		/* the implicit grab's window, while a button is down */

/* make room for one more event; 0 only if there is no memory */
static int
qroom(void)
{
	XEvent *q;
	int i, n;

	if(qlen < qmax)
		return 1;
	n = qmax != 0 ? 2*qmax : QMIN;
	q = malloc(n * sizeof *q);
	if(q == nil)
		return 0;
	for(i = 0; i < qlen; i++)
		q[i] = queue[(qhead + i) % qmax];
	free(queue);
	queue = q;
	qhead = 0;
	qmax = n;
	return 1;
}

static void
enqueue(XEvent *e)
{
	if(!qroom())
		return;
	if(e->xany.serial == 0)
		e->xany.serial = xs_serial();
	queue[(qhead + qlen) % qmax] = *e;
	qlen++;
	xs_setqlen(xs_xdisplay(), qlen);
}

/*
 * Time.  An X server stamps events with its clock in milliseconds, and
 * clients compare the stamps: Motif's _XmIsEventUnique takes an event with
 * the serial and time of one it has seen for the same event delivered twice,
 * so with every time 0 the click on a posted menu's item was dropped as a
 * repeat of the click that posted it.  The clock is nsec() from the first
 * call, never running backwards; each device event gets a time later than
 * the one before, as events from real devices do, and every X event made from
 * it shares that time, as X's do.
 */
static Time	evtime;

static Time
xs_time(void)
{
	static vlong t0;
	static Time last;
	vlong n;
	Time t;

	n = nsec();
	if(t0 == 0)
		t0 = n - 1000000;	/* so the first time is 1, not CurrentTime */
	t = (Time)((n - t0) / 1000000);
	if(t < last)
		t = last;
	last = t;
	return t;
}

static void
newevent(XEvent *e, int type, xs_win *w)
{
	memset(e, 0, sizeof *e);
	e->type = type;
	e->xany.display = xs_xdisplay();
	e->xany.window = w->id;
	switch(type){
	case KeyPress:
	case KeyRelease:
	case ButtonPress:
	case ButtonRelease:
	case MotionNotify:
	case EnterNotify:
	case LeaveNotify:	/* time is at the same offset in all of these */
		e->xkey.time = evtime != 0 ? evtime : xs_time();
		break;
	}
}

/* the pointer fields of a button or motion event, relative to w */
static void
setpointer(XEvent *e, xs_win *w, Point p)
{
	int rx, ry;

	xs_win_rel(w, p.x, p.y, &rx, &ry);
	e->xbutton.x = rx;
	e->xbutton.y = ry;
	xs_win_rel(xs_win_root(), p.x, p.y, &rx, &ry);
	e->xbutton.x_root = rx;	/* from the root window's origin, as X has it */
	e->xbutton.y_root = ry;
}

void
xs_event_exposerect(xs_win *w, int x, int y, int width, int height)
{
	XEvent xe;

	if(w == nil || !(w->mask & ExposureMask) || width <= 0 || height <= 0)
		return;
	newevent(&xe, Expose, w);
	xe.xexpose.x = x;
	xe.xexpose.y = y;
	xe.xexpose.width = width;
	xe.xexpose.height = height;
	xe.xexpose.count = 0;
	enqueue(&xe);
}

void
xs_event_expose(xs_win *w)
{
	if(w != nil)
		xs_event_exposerect(w, 0, 0, w->w, w->h);
}

void
xs_event_property(xs_win *w, Atom atom, int state)
{
	XEvent xe;

	if(w == nil || !(w->mask & PropertyChangeMask))
		return;
	newevent(&xe, PropertyNotify, w);
	xe.xproperty.atom = atom;
	xe.xproperty.time = xs_time();	/* when it changed: Motif reads the server time so */
	xe.xproperty.state = state;
	enqueue(&xe);
}

/*
 * A structure event about w: to w itself if it selects StructureNotifyMask,
 * and to its parent if that selects SubstructureNotifyMask.  'event' is the
 * window it is reported to and 'window' the one it is about.
 */
void
xs_event_struct(xs_win *w, int type)
{
	XEvent xe;
	xs_win *to[2];
	int i;

	if(w == nil)
		return;
	to[0] = (w->mask & StructureNotifyMask) ? w : nil;
	to[1] = (w->parent != nil && (w->parent->mask & SubstructureNotifyMask)) ? w->parent : nil;
	for(i = 0; i < 2; i++){
		if(to[i] == nil)
			continue;
		newevent(&xe, type, to[i]);
		/* event and window are the first two Window fields in all four */
		xe.xconfigure.event = to[i]->id;
		xe.xconfigure.window = w->id;
		if(type == ConfigureNotify){
			xe.xconfigure.x = w->x;
			xe.xconfigure.y = w->y;
			xe.xconfigure.width = w->w;
			xe.xconfigure.height = w->h;
			xe.xconfigure.border_width = w->bw;
			xe.xconfigure.above = (w->prev != nil) ? w->prev->id : None;
		}
		enqueue(&xe);
	}
}

/*
 * CreateNotify, to the parent only and only for SubstructureNotifyMask, as X
 * sends it (the new window has selected nothing yet).  XCreateWindowEvent is
 * XConfigureEvent's layout field for field up to border_width, with parent
 * where event is, which is how it is filled here: xshim_types.h carries no
 * xcreatewindow member, and adding one is another collision for the header
 * sweep's TOGETHER case.  Tk's embedding is the client: a container learns
 * its embedded window's wrapper from this and nothing else, and without it
 * every `toplevel -use' stayed 1x1 inside a correctly sized container.
 */
#ifndef CreateNotify
#define CreateNotify	16	/* X.h; xshim_types.h does not carry it */
#endif

void
xs_event_create(xs_win *w)
{
	XEvent xe;
	xs_win *p;

	p = w->parent;
	if(p == nil || !(p->mask & SubstructureNotifyMask))
		return;
	newevent(&xe, CreateNotify, p);
	xe.xconfigure.event = p->id;		/* xcreatewindow.parent */
	xe.xconfigure.window = w->id;
	xe.xconfigure.x = w->x;
	xe.xconfigure.y = w->y;
	xe.xconfigure.width = w->w;
	xe.xconfigure.height = w->h;
	xe.xconfigure.border_width = w->bw;
	enqueue(&xe);
}

/*
 * VisibilityNotify for a window that has just become viewable, and for every
 * mapped window below it, parents first and ahead of the exposes, which is
 * X's order.  Tk will not move the focus to a window that is not yet mapped:
 * it hangs a handler on VisibilityNotify and does it then (tkFocus.c,
 * FocusMapProc) -- so without this, `focus .w` before the first `update`,
 * which is how nearly every script and test sets it, was never carried out.
 * `tkwait visibility` waits on the same event.
 *
 * The state is always Unobscured.  X would compute it from the stacking, and
 * nothing here has been found to read it beyond "it came"; computing it is
 * the clip code's work (xs_clip.c) and is left for a client that needs it.
 */
static void
visibility(xs_win *w)
{
	XEvent xe;
	xs_win *c;

	if(w->mask & VisibilityChangeMask){
		newevent(&xe, VisibilityNotify, w);
		xe.xvisibility.state = VisibilityUnobscured;
		enqueue(&xe);
	}
	for(c = w->first; c != nil; c = c->next)
		if(c->mapped)
			visibility(c);
}

void
xs_event_visibility(xs_win *w)
{
	if(w != nil && xs_win_viewable(w))
		visibility(w);
}

/*
 * After XCopyArea or XCopyPlane with graphics_exposures set: a GraphicsExpose
 * for each part of the destination whose source could not be read, or one
 * NoExpose if every part could.  sr is the source rectangle and avail what of
 * the source could be read, both on the source's image; dp is where sr.min
 * lands, in the destination's own coordinates.  X sends these whatever the
 * window's event mask, the GC being what asked for them.
 *
 * "Could not be read" is the part of sr outside avail, which for a window
 * is its visible rectangle and for a pixmap its bounds.  X also counts the
 * parts of a window's source covered by a sibling; those are read here as
 * whatever is on the rio window there, which is what xs_pixmap.c's copy
 * already says.
 *
 * Tk's TkScrollWindow (unix/tkUnixDraw.c) needs this outright: it copies
 * and then loops on Tcl_ServiceEvent until a GraphicsExpose with count 0
 * or a NoExpose arrives, with no other exit, so without either every
 * scroll of a text, listbox or canvas spun for ever.  The rectangles it is
 * told about are the ones it redraws.
 */
void
xs_event_copyexpose(Drawable d, Rectangle sr, Rectangle avail, Point dp, int major)
{
	Rectangle in, piece[4];
	XEvent xe;
	int n, i;

	n = 0;
	in = sr;
	if(!rectclip(&in, avail))
		piece[n++] = sr;
	else{
		if(in.min.y > sr.min.y)
			piece[n++] = Rect(sr.min.x, sr.min.y, sr.max.x, in.min.y);
		if(in.max.y < sr.max.y)
			piece[n++] = Rect(sr.min.x, in.max.y, sr.max.x, sr.max.y);
		if(in.min.x > sr.min.x)
			piece[n++] = Rect(sr.min.x, in.min.y, in.min.x, in.max.y);
		if(in.max.x < sr.max.x)
			piece[n++] = Rect(in.max.x, in.min.y, sr.max.x, in.max.y);
	}
	memset(&xe, 0, sizeof xe);
	xe.xany.display = xs_xdisplay();
	if(n == 0){
		xe.type = NoExpose;
		xe.xnoexpose.drawable = d;
		xe.xnoexpose.major_code = major;
		enqueue(&xe);
		return;
	}
	for(i = 0; i < n; i++){
		xe.type = GraphicsExpose;
		xe.xany.serial = 0;
		xe.xgraphicsexpose.drawable = d;
		xe.xgraphicsexpose.x = piece[i].min.x - sr.min.x + dp.x;
		xe.xgraphicsexpose.y = piece[i].min.y - sr.min.y + dp.y;
		xe.xgraphicsexpose.width = Dx(piece[i]);
		xe.xgraphicsexpose.height = Dy(piece[i]);
		xe.xgraphicsexpose.count = n - 1 - i;
		xe.xgraphicsexpose.major_code = major;
		enqueue(&xe);
	}
}

void
xs_event_queue(XEvent *e)
{
	enqueue(e);
}

/* after rio resizes or uncovers the window, the whole tree is exposed: painted
 * by the server's rule and each window told, parents first */
static void focuscheck(void);
static void pointercheck(void);

static void
flushexpose(void)
{
	focuscheck();
	pointercheck();
	if(!xs_expose)
		return;
	xs_expose = 0;
	xs_exposetree(xs_win_root());
}

/*
 * The window a key event starts from, by X's rule: the window under the
 * pointer if that is the focus window or inside it, else the focus window
 * itself.  Without the first half a key reaches only the top-level (the
 * shell, under Xt), which selects nothing, and climbs to the root -- so no
 * widget below the shell would ever see a key.
 */
static xs_win*
keywindow(void)
{
	xs_win *f, *p, *a;

	f = xs_win_focus();
	p = xs_win_at(lastmouse.xy.x, lastmouse.xy.y);
	for(a = p; a != nil; a = a->parent)
		if(a == f)
			return p;
	return f;
}

/* X's state field: the buttons down before the event, Button1Mask upwards */
static unsigned int
bstate(int buttons)
{
	return (buttons & 7) * Button1Mask;
}

static int
isinside(xs_win *a, xs_win *w)	/* w is a or below it */
{
	for(; w != nil; w = w->parent)
		if(w == a)
			return 1;
	return 0;
}

/* a crossing event on w, unless the grab says otherwise: while a button is
 * held only the grab window hears about crossings, as X's implicit grab
 * (owner_events False) has it */
static xs_win	*vanishing;	/* see xs_event_vanish */

static void
cross(int type, xs_win *w, int detail, xs_win *sub, Point p, int buttons)
{
	XEvent xe;
	int rx, ry;

	if(vanishing != nil && isinside(vanishing, w))
		return;		/* unviewable now: X sends it nothing */
	if(w == nil || !(w->mask & (type == EnterNotify ? EnterWindowMask : LeaveWindowMask)))
		return;
	if(grabid != 0 && w->id != grabid)
		return;
	newevent(&xe, type, w);
	xs_win_rel(w, p.x, p.y, &rx, &ry);
	xe.xcrossing.root = XSHIM_ROOT;
	xe.xcrossing.subwindow = sub != nil ? sub->id : None;
	xe.xcrossing.x = rx;
	xe.xcrossing.y = ry;
	xs_win_rel(xs_win_root(), p.x, p.y, &rx, &ry);
	xe.xcrossing.x_root = rx;
	xe.xcrossing.y_root = ry;
	xe.xcrossing.mode = NotifyNormal;
	xe.xcrossing.detail = detail;
	xe.xcrossing.same_screen = True;
	xe.xcrossing.focus = isinside(w, xs_win_focus());
	xe.xcrossing.state = bstate(buttons);
	enqueue(&xe);
}

/* the child of a on the way down to w, which is strictly below a */
static xs_win*
childtoward(xs_win *a, xs_win *w)
{
	for(; w != nil && w->parent != a; w = w->parent)
		;
	return w;
}

/* the windows strictly between top and w, entered top first */
static void
entervirtual(xs_win *top, xs_win *w, int detail, Point p, int buttons)
{
	xs_win *c;

	for(c = childtoward(top, w); c != nil && c != w; c = childtoward(c, w))
		cross(EnterNotify, c, detail, childtoward(c, w), p, buttons);
}

/* the windows strictly between w and top, left from w upwards */
static void
leavevirtual(xs_win *w, xs_win *top, int detail, Point p, int buttons)
{
	xs_win *c;

	for(c = w->parent; c != nil && c != top; c = c->parent)
		cross(LeaveNotify, c, detail, childtoward(c, w), p, buttons);
}

/*
 * The pointer moved to p: if the deepest window under it is another one,
 * LeaveNotify and EnterNotify along the path between, with X's details.
 * Into a child is Inferior for the one left and Ancestor for the one entered,
 * out to a parent the other way round, and between two unrelated windows
 * Nonlinear, the windows passed through being Virtual or NonlinearVirtual.
 */
static void
crossing(Point p, int buttons)
{
	xs_win *a, *b, *c;

	b = xs_win_at(p.x, p.y);
	a = underid != 0 ? xs_win_find(underid) : nil;
	if(a == nil)
		a = xs_win_root();	/* the first event, or the old window went:
					 * the pointer comes in from the root */
	if(b == nil || a == b)
		return;
	underid = b->id;
	if(isinside(a, b)){
		cross(LeaveNotify, a, NotifyInferior, childtoward(a, b), p, buttons);
		entervirtual(a, b, NotifyVirtual, p, buttons);
		cross(EnterNotify, b, NotifyAncestor, nil, p, buttons);
	}else if(isinside(b, a)){
		cross(LeaveNotify, a, NotifyAncestor, nil, p, buttons);
		leavevirtual(a, b, NotifyVirtual, p, buttons);
		cross(EnterNotify, b, NotifyInferior, childtoward(b, a), p, buttons);
	}else{
		for(c = a->parent; c != nil && !isinside(c, b); c = c->parent)
			;
		cross(LeaveNotify, a, NotifyNonlinear, nil, p, buttons);
		leavevirtual(a, c, NotifyNonlinearVirtual, p, buttons);
		entervirtual(c, b, NotifyNonlinearVirtual, p, buttons);
		cross(EnterNotify, b, NotifyNonlinear, nil, p, buttons);
	}
}

/*
 * The window the pointer is in is being unmapped or destroyed: w, the top of
 * the subtree going, is already marked unmapped and is still in the tree.
 * X sends the crossings as though the pointer had moved from the old window
 * to the one now under it, and none to the windows that are going, since
 * they are no longer viewable -- so destroying a frame under the pointer
 * gives its parent EnterNotify, detail Inferior, and nothing else.  Without
 * this the pointer stayed `in' a window that no longer existed until the
 * mouse next moved, and Tk's event-9.x saw no crossing at all.
 */
void
xs_event_vanish(xs_win *w)
{
	xs_win *a;

	if(underid == 0 || (a = xs_win_find(underid)) == nil || !isinside(w, a))
		return;
	vanishing = w;
	crossing(lastmouse.xy, lastmouse.buttons);
	vanishing = nil;
}

/*
 * The window under the pointer can change with no mouse movement at all: a
 * window mapped, moved, resized or raised under it.  X sends the crossings
 * then, as though the pointer had moved, and this does too, lazily, on the
 * next look at the queue -- the same point as the focus check below.  Without
 * it the pointer stayed `in' whatever it last moved into, so a frame packed
 * under a still pointer was never entered, and destroying it then had nothing
 * to report either (xs_event_vanish needs the pointer to be IN the window
 * going).  Not before the first position is known: underid 0 is the pointer
 * nobody has seen yet, and the screen corner is not a place it has been.
 * The windows that are going are handled eagerly, by xs_event_vanish, since
 * once they are gone their ancestry is too.
 */
static void
pointercheck(void)
{
	if(underid != 0)
		crossing(lastmouse.xy, lastmouse.buttons);
}

/*
 * Focus events.  The focus window is xs_win_focus(): the one XSetInputFocus
 * named, or, with none named, the topmost mapped top-level -- the rio window
 * has the keyboard, so something in it does.  Whenever that changes, by any
 * call at all (a set, a map, an unmap, a destroy, a restack), X's sequence
 * is sent between the old and the new: FocusOut up from the old, FocusIn
 * down to the new, with the same Ancestor/Inferior/Virtual/Nonlinear
 * details the crossings above use.  It is checked lazily, on the next look
 * at the queue, which is when a client could first see it.
 *
 * Tk on X depends on it outright: it learns that a top-level has the focus
 * ONLY from a FocusIn on its wrapper with detail Ancestor or Nonlinear
 * (tkFocus.c, TkFocusFilterEvent), and until then sends no key anywhere --
 * so `focus -force` answered "" and every key binding in bind.test was
 * silent.  Xt's and Motif's keyboard traversal read the same events.
 *
 * The id, not a pointer, is what is remembered, so a focus window that has
 * been destroyed reads as None: the next focus comes in Nonlinear from
 * nowhere, as X has it for a focus that reverted.
 */
static XID	focusid;

static void
focusev(int type, xs_win *w, int detail)
{
	XEvent xe;

	if(w == nil || !(w->mask & FocusChangeMask))
		return;
	newevent(&xe, type, w);
	xe.xfocus.mode = NotifyNormal;
	xe.xfocus.detail = detail;
	enqueue(&xe);
}

/* FocusIn on the windows strictly between top and w, top first (top nil:
 * from the root down) */
static void
focusinvirtual(xs_win *top, xs_win *w, int detail)
{
	xs_win *c;

	c = top != nil ? childtoward(top, w) : xs_win_root();
	for(; c != nil && c != w; c = childtoward(c, w))
		focusev(FocusIn, c, detail);
}

static void
focusoutvirtual(xs_win *w, xs_win *top, int detail)
{
	xs_win *c;

	for(c = w->parent; c != nil && c != top; c = c->parent)
		focusev(FocusOut, c, detail);
}

static void
focuscheck(void)
{
	xs_win *a, *b, *c;

	b = xs_win_focus();
	if(b == nil || b->id == focusid)
		return;
	a = focusid != 0 ? xs_win_find(focusid) : nil;
	focusid = b->id;
	if(a == nil){
		focusinvirtual(nil, b, NotifyNonlinearVirtual);
		focusev(FocusIn, b, NotifyNonlinear);
	}else if(isinside(a, b)){
		focusev(FocusOut, a, NotifyInferior);
		focusinvirtual(a, b, NotifyVirtual);
		focusev(FocusIn, b, NotifyAncestor);
	}else if(isinside(b, a)){
		focusev(FocusOut, a, NotifyAncestor);
		focusoutvirtual(a, b, NotifyVirtual);
		focusev(FocusIn, b, NotifyInferior);
	}else{
		for(c = a->parent; c != nil && !isinside(c, b); c = c->parent)
			;
		focusev(FocusOut, a, NotifyNonlinear);
		focusoutvirtual(a, c, NotifyNonlinearVirtual);
		focusinvirtual(c, b, NotifyNonlinearVirtual);
		focusev(FocusIn, b, NotifyNonlinear);
	}
}

/*
 * A press with no other button down starts X's implicit grab on the window
 * that receives it: until the last button is released, motion and releases
 * go to that window, wherever the pointer is.  That is what lets a drag
 * that leaves a widget -- a text selection, a scrollbar -- keep going.
 */
static void
buttonevent(Point p, int i, int press, int before)
{
	XEvent xe;
	xs_win *w;

	if(!press && grabid != 0 && (w = xs_win_find(grabid)) != nil){
		if(!(w->mask & ButtonReleaseMask))
			w = nil;
	}else
		w = xs_win_select(xs_win_at(p.x, p.y),
			press ? ButtonPressMask : ButtonReleaseMask);
	if(press && before == 0)
		grabid = w != nil ? w->id : 0;
	if(w != nil){
		newevent(&xe, press ? ButtonPress : ButtonRelease, w);
		setpointer(&xe, w, p);
		xe.xbutton.root = XSHIM_ROOT;
		xe.xbutton.same_screen = True;
		xe.xbutton.state = bstate(before);
		xe.xbutton.button = i + 1;
		enqueue(&xe);
	}
	if(!press && (before & ~(1<<i)) == 0 && grabid != 0){
		/* the grab ends where the pointer is: the crossings it held back
		 * are made as if the pointer moved from the grab window to here,
		 * which is what X's NotifyUngrab events say (sent here with
		 * NotifyNormal) */
		underid = grabid;
		grabid = 0;
		crossing(p, 0);
	}
}

/* the motion mask a window needs for this event: any motion, or motion with
 * a button down (ButtonMotion), or with that button (Button1Motion..) */
static long
motionmask(int buttons)
{
	long m;
	int i;

	m = PointerMotionMask;
	if(buttons & 7)
		m |= ButtonMotionMask;
	for(i = 0; i < 3; i++)
		if(buttons & (1<<i))
			m |= Button1MotionMask << i;
	return m;
}

static void
motion(Point p, int buttons)
{
	XEvent xe;
	xs_win *w;
	long m;

	m = motionmask(buttons);
	if(grabid != 0 && (w = xs_win_find(grabid)) != nil){
		if(!(w->mask & m))
			return;
	}else if((w = xs_win_select(xs_win_at(p.x, p.y), m)) == nil)
		return;
	newevent(&xe, MotionNotify, w);
	setpointer(&xe, w, p);
	xe.xmotion.root = XSHIM_ROOT;
	xe.xmotion.same_screen = True;
	xe.xmotion.state = bstate(buttons);
	enqueue(&xe);
}

/* read one libdraw event (blocks unless the caller checked first) and queue
 * the X events it implies */
static void
pump(void)
{
	Event ev;
	XEvent xe;
	Point p;
	xs_win *w;
	ulong id;
	int i, changed, press;
	Time t;

	id = eread(xs_emask, &ev);
	t = xs_time();
	evtime = t > evtime ? t : evtime + 1;
	/* a paste is a press: an outside snarf has to be seen before it */
	if((id & Ekeyboard) || ((id & Emouse) && (ev.mouse.buttons & ~lastmouse.buttons)))
		xs_sel_poll();
	if(id & Ekeyboard){
		w = xs_win_select(keywindow(), KeyPressMask);
		if(w != nil){
			newevent(&xe, KeyPress, w);
			xs_key_fromrune(ev.kbdc, &xe.xkey.keycode, &xe.xkey.state);
			setpointer(&xe, w, lastmouse.xy);
			xe.xkey.root = XSHIM_ROOT;
			xe.xkey.same_screen = True;
			enqueue(&xe);
		}
	}
	if(id & Emouse){
		p = ev.mouse.xy;
		changed = ev.mouse.buttons ^ lastmouse.buttons;
		crossing(p, lastmouse.buttons);
		/* Plan 9 button bits 0,1,2 are X buttons 1,2,3; the wheel is not mapped */
		for(i = 0; i < 3; i++)
			if(changed & (1<<i)){
				press = (ev.mouse.buttons & (1<<i)) != 0;
				buttonevent(p, i, press, lastmouse.buttons);
				lastmouse.buttons ^= 1<<i;
			}
		if(!eqpt(p, lastmouse.xy))
			motion(p, ev.mouse.buttons);
		lastmouse = ev.mouse;
		xs_cursor_track(p);
	}
}

/*
 * Asking for events flushes the drawing first, as Xlib's own output buffer
 * is flushed by XPending, XNextEvent and XEventsQueued(QueuedAfterFlush):
 * that is the ONLY flush an Xt program makes before it waits, so without it
 * a keystroke's echo sat in libdraw's buffer until something else flushed
 * it -- typing in xmdemo appeared late, a character or several at a time.
 */
static void
flushout(void)
{
	flushexpose();
	/* only when there is drawing to send: Xt asks after every wakeup */
	if(xs_dpy->bufp > xs_dpy->buf)
		flushimage(xs_dpy, 1);
}

int
XPending(Display *dpy)
{
	USED(dpy);
	flushout();
	if(qlen == 0 && ecanread(xs_emask))
		pump();
	return qlen;
}

/* remove entry i of the queue, keeping the order of the rest */
static void
dequeue(int i, XEvent *e)
{
	int j;

	*e = queue[(qhead + i) % qmax];
	for(j = i; j > 0; j--)
		queue[(qhead + j) % qmax] = queue[(qhead + j - 1) % qmax];
	qhead = (qhead + 1) % qmax;
	qlen--;
	xs_setqlen(xs_xdisplay(), qlen);
}

/* block until the queue holds something */
static void
waitevent(void)
{
	for(;;){
		flushout();
		if(qlen > 0)
			return;
		/* a process with no input (display.c) would spin: eread(0) returns
		 * at once.  Nothing can arrive, so waiting means waiting. */
		if(xs_emask == 0){
			sleep(100);
			continue;
		}
		pump();
	}
}

int
XNextEvent(Display *dpy, XEvent *e)
{
	USED(dpy);
	waitevent();
	dequeue(0, e);
	return 1;
}

int
XPeekEvent(Display *dpy, XEvent *e)
{
	USED(dpy);
	waitevent();
	*e = queue[qhead];
	return 1;
}

/*
 * QueuedAlready counts what is queued; QueuedAfterReading also reads what the
 * devices have ready; QueuedAfterFlush also flushes the drawing first, which
 * is how Xt's XtAppNextEvent gets a widget's redraw onto the screen before it
 * waits.  This comment used to say the two were "the same here", and the
 * flush was missing from all three calls.
 */
int
XEventsQueued(Display *dpy, int mode)
{
	int n;

	USED(dpy);
	if(mode == QueuedAfterFlush)
		flushout();
	else
		flushexpose();
	/* bounded, so that a device that never pauses cannot hold the caller */
	if(mode != QueuedAlready)
		for(n = 0; n < 64 && ecanread(xs_emask); n++)
			pump();
	return qlen;
}

/* the event goes back at the head, so it is the next one read */
int
XPutBackEvent(Display *dpy, XEvent *e)
{
	USED(dpy);
	if(!qroom())
		return 0;
	qhead = (qhead + qmax - 1) % qmax;
	queue[qhead] = *e;
	qlen++;
	xs_setqlen(xs_xdisplay(), qlen);
	return 0;
}

typedef int (*Pred)(void*, XEvent*, XPointer);

/* the first queued event the predicate accepts, from n onwards */
static int
match(void *dpy, Pred pred, XPointer arg, int n)
{
	int i;

	for(i = n; i < qlen; i++)
		if((*pred)(dpy, &queue[(qhead + i) % qmax], arg))
			return i;
	return -1;
}

int
XIfEvent(Display *dpy, XEvent *e, Pred pred, XPointer arg)
{
	int i, n;

	USED(dpy);
	n = 0;
	for(;;){
		flushexpose();
		i = match(xs_xdisplay(), pred, arg, n);
		if(i >= 0){
			dequeue(i, e);
			return 0;
		}
		n = qlen;	/* each event is offered once */
		pump();
	}
}

/* like XIfEvent, but the event stays in the queue */
int
XPeekIfEvent(Display *dpy, XEvent *e, Pred pred, XPointer arg)
{
	int i, n;

	USED(dpy);
	n = 0;
	for(;;){
		flushexpose();
		i = match(xs_xdisplay(), pred, arg, n);
		if(i >= 0){
			*e = queue[(qhead + i) % qmax];
			return 0;
		}
		n = qlen;
		pump();
	}
}

Bool
XCheckIfEvent(Display *dpy, XEvent *e, Pred pred, XPointer arg)
{
	int i;

	USED(dpy);
	XEventsQueued(dpy, QueuedAfterReading);
	i = match(xs_xdisplay(), pred, arg, 0);
	if(i < 0)
		return False;
	dequeue(i, e);
	return True;
}

/* the first queued event of a type, and of a type for a window; never blocks */
static Bool
checktyped(Window w, int any, int type, XEvent *e)
{
	int i;
	XEvent *q;

	XEventsQueued(xs_xdisplay(), QueuedAfterReading);
	for(i = 0; i < qlen; i++){
		q = &queue[(qhead + i) % qmax];
		if(q->type == type && (any || q->xany.window == w)){
			dequeue(i, e);
			return True;
		}
	}
	return False;
}

Bool
XCheckTypedEvent(Display *dpy, int type, XEvent *e)
{
	USED(dpy);
	return checktyped(None, 1, type, e);
}

Bool
XCheckTypedWindowEvent(Display *dpy, Window w, int type, XEvent *e)
{
	USED(dpy);
	return checktyped(w, 0, type, e);
}

/*
 * The masked forms: an event matches when its type is one the mask selects,
 * as libX11's _Xevent_to_mask has it.  Types no mask selects (ClientMessage,
 * the selection events, MappingNotify) never match, which is X's rule too:
 * they reach a client only through XNextEvent and the typed calls.
 */
/* the event names xshim_types.h does not carry, with X.h's values */
#ifndef Button2MotionMask
#define Button2MotionMask	(1L<<9)
#endif
#ifndef Button3MotionMask
#define Button3MotionMask	(1L<<10)
#endif
#ifndef Button4MotionMask
#define Button4MotionMask	(1L<<11)
#endif
#ifndef Button5MotionMask
#define Button5MotionMask	(1L<<12)
#endif
#ifndef CirculateNotify
#define CirculateNotify	26
#endif
#ifndef CirculateRequest
#define CirculateRequest	27
#endif
#ifndef ColormapChangeMask
#define ColormapChangeMask	(1L<<23)
#endif
#ifndef ColormapNotify
#define ColormapNotify	32
#endif
#ifndef ConfigureRequest
#define ConfigureRequest	23
#endif
#ifndef CreateNotify
#define CreateNotify	16
#endif
#ifndef FocusChangeMask
#define FocusChangeMask	(1L<<21)
#endif
#ifndef FocusIn
#define FocusIn	9
#endif
#ifndef FocusOut
#define FocusOut	10
#endif
#ifndef GraphicsExpose
#define GraphicsExpose	13
#endif
#ifndef GravityNotify
#define GravityNotify	24
#endif
#ifndef KeymapNotify
#define KeymapNotify	11
#endif
#ifndef KeymapStateMask
#define KeymapStateMask	(1L<<14)
#endif
#ifndef MapRequest
#define MapRequest	20
#endif
#ifndef NoExpose
#define NoExpose	14
#endif
#ifndef PointerMotionHintMask
#define PointerMotionHintMask	(1L<<7)
#endif
#ifndef ReparentNotify
#define ReparentNotify	21
#endif
#ifndef ResizeRedirectMask
#define ResizeRedirectMask	(1L<<18)
#endif
#ifndef ResizeRequest
#define ResizeRequest	25
#endif
#ifndef SubstructureRedirectMask
#define SubstructureRedirectMask	(1L<<20)
#endif
#ifndef VisibilityChangeMask
#define VisibilityChangeMask	(1L<<16)
#endif
#ifndef VisibilityNotify
#define VisibilityNotify	15
#endif

static long
typemask(int type)
{
	enum { SN = StructureNotifyMask|SubstructureNotifyMask };

	switch(type){
	case KeyPress:		return KeyPressMask;
	case KeyRelease:	return KeyReleaseMask;
	case ButtonPress:	return ButtonPressMask;
	case ButtonRelease:	return ButtonReleaseMask;
	case MotionNotify:	return PointerMotionMask|PointerMotionHintMask|
					Button1MotionMask|Button2MotionMask|
					Button3MotionMask|Button4MotionMask|
					Button5MotionMask|ButtonMotionMask;
	case EnterNotify:	return EnterWindowMask;
	case LeaveNotify:	return LeaveWindowMask;
	case FocusIn:
	case FocusOut:		return FocusChangeMask;
	case KeymapNotify:	return KeymapStateMask;
	case Expose:
	case GraphicsExpose:
	case NoExpose:		return ExposureMask;
	case VisibilityNotify:	return VisibilityChangeMask;
	case CreateNotify:	return SubstructureNotifyMask;
	case DestroyNotify:
	case UnmapNotify:
	case MapNotify:
	case ReparentNotify:
	case ConfigureNotify:
	case GravityNotify:
	case CirculateNotify:	return SN;
	case MapRequest:
	case ConfigureRequest:
	case CirculateRequest:	return SubstructureRedirectMask;
	case ResizeRequest:	return ResizeRedirectMask;
	case PropertyNotify:	return PropertyChangeMask;
	case ColormapNotify:	return ColormapChangeMask;
	}
	return 0;
}

/* the first queued event the mask selects, for w unless any; never blocks */
static int
findmasked(Window w, int any, long mask)
{
	int i;
	XEvent *q;

	for(i = 0; i < qlen; i++){
		q = &queue[(qhead + i) % qmax];
		if((typemask(q->type) & mask) && (any || q->xany.window == w))
			return i;
	}
	return -1;
}

static void
waitmasked(Window w, int any, long mask, XEvent *e)
{
	int i;

	for(;;){
		flushexpose();
		if((i = findmasked(w, any, mask)) >= 0){
			dequeue(i, e);
			return;
		}
		pump();
	}
}

static Bool
checkmasked(Window w, int any, long mask, XEvent *e)
{
	int i;

	XEventsQueued(xs_xdisplay(), QueuedAfterReading);
	if((i = findmasked(w, any, mask)) < 0)
		return False;
	dequeue(i, e);
	return True;
}

int
XMaskEvent(Display *dpy, long mask, XEvent *e)
{
	USED(dpy);
	waitmasked(None, 1, mask, e);
	return 0;
}

int
XWindowEvent(Display *dpy, Window w, long mask, XEvent *e)
{
	USED(dpy);
	waitmasked(w, 0, mask, e);
	return 0;
}

Bool
XCheckMaskEvent(Display *dpy, long mask, XEvent *e)
{
	USED(dpy);
	return checkmasked(None, 1, mask, e);
}

Bool
XCheckWindowEvent(Display *dpy, Window w, long mask, XEvent *e)
{
	USED(dpy);
	return checkmasked(w, 0, mask, e);
}

/* nothing is ever grabbed or frozen, so there is nothing to release */
int
XAllowEvents(Display *dpy, int mode, Time t)
{
	USED(dpy);
	USED(mode);
	USED(t);
	return 1;
}

/* there is no input method, so nothing is ever filtered */
Bool
XFilterEvent(XEvent *e, Window w)
{
	USED(e);
	USED(w);
	return False;
}

/*
 * XSendEvent: the event reaches the destination as X sends it.  An empty mask
 * means the client that created the window, which here is this one; otherwise
 * the window (and, with propagate, its ancestors) must select one of the mask's
 * events.  PointerWindow and InputFocus name the obvious windows; InputFocus
 * is 1, which is also XSHIM_ROOT, so an event sent to the root goes to the
 * focus -- harmless while nothing here manages windows.
 */
Status
XSendEvent(Display *dpy, Window w, Bool propagate, long mask, XEvent *e)
{
	xs_win *win;
	XEvent xe;

	USED(dpy);
	if(w == 0)	/* PointerWindow */
		win = xs_win_at(lastmouse.xy.x, lastmouse.xy.y);
	else if(w == 1)	/* InputFocus */
		win = xs_win_focus();
	else
		win = xs_win_find(w);
	if(win == nil)
		return 0;
	if(mask != 0){
		if(propagate)
			win = xs_win_select(win, mask);
		else if(!(win->mask & mask))
			win = nil;
		if(win == nil)
			return 1;	/* sent, and nobody wanted it */
	}
	xe = *e;
	xe.xany.send_event = True;
	xe.xany.display = xs_xdisplay();
	xe.xany.window = win->id;
	if(xs_sel_answer(win->id, &xe))
		return 1;	/* the owner's answer to the snarf bridge */
	enqueue(&xe);
	return 1;
}

/* the pointer: its position from the last event, the window under it, and
 * the child of w that holds it */
Bool
XQueryPointer(Display *dpy, Window w, Window *root, Window *child,
	int *root_x, int *root_y, int *win_x, int *win_y, unsigned int *mask)
{
	xs_win *wn, *target, *c;
	Point p;
	int rx, ry;

	USED(dpy);
	p = lastmouse.xy;
	wn = xs_win_find(w);
	if(root != nil)
		*root = XSHIM_ROOT;
	xs_win_rel(xs_win_root(), p.x, p.y, &rx, &ry);
	if(root_x != nil)
		*root_x = rx;
	if(root_y != nil)
		*root_y = ry;
	target = xs_win_at(p.x, p.y);
	if(child != nil){
		*child = None;
		if(wn != nil && target != nil){
			for(c = target; c != nil && c->parent != wn; c = c->parent)
				;
			if(c != nil)
				*child = c->id;
		}
	}
	if(wn != nil){
		xs_win_rel(wn, p.x, p.y, &rx, &ry);
		if(win_x != nil)
			*win_x = rx;
		if(win_y != nil)
			*win_y = ry;
	}
	if(mask != nil)
		*mask = lastmouse.buttons;
	return True;
}

/*
 * XWarpPointer moves the real pointer (libdraw's emoveto): to (dx,dy) in dst,
 * or by (dx,dy) when dst is None.  X's source-window condition -- move only
 * if the pointer is in that rectangle of src -- is honoured.
 */
int
XWarpPointer(Display *dpy, Window src, Window dst, int sx, int sy,
	unsigned int sw, unsigned int sh, int dx, int dy)
{
	xs_win *s, *d;
	Point p;
	int ax, ay, rx, ry;

	USED(dpy);
	p = lastmouse.xy;
	if(src != None){
		s = xs_win_find(src);
		if(s == nil)
			return 0;
		xs_win_rel(s, p.x, p.y, &rx, &ry);
		if(sw == 0)
			sw = s->w - sx;
		if(sh == 0)
			sh = s->h - sy;
		if(rx < sx || ry < sy || rx >= sx + (int)sw || ry >= sy + (int)sh)
			return 1;
	}
	if(dst == None)
		p = addpt(p, Pt(dx, dy));
	else{
		d = xs_win_find(dst);
		if(d == nil)
			return 0;
		xs_win_abs(d, &ax, &ay);
		p = Pt(ax + dx, ay + dy);
	}
	emoveto(p);
	/* X: `just as if the user had instantaneously moved the pointer', so
	 * the crossings now and not when the mouse next reports */
	crossing(p, lastmouse.buttons);
	lastmouse.xy = p;
	xs_cursor_track(p);
	return 1;
}
