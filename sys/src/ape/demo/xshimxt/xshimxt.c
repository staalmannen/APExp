/*
 * xshimxt -- a proof-of-concept Xt program on libxshim, with no widget set:
 * the toolkit's own pieces only.  It exercises what a widget set rests on --
 * application start-up and resources (rio's palette comes back as the
 * window's colours), the translation manager and the keyboard map (keys are
 * actions), timers (the clock ticks through XtAppAddTimeOut, so Xt's sliced
 * wait in NextEvent.c is what wakes it), Expose handling, and the shell's
 * geometry negotiation (which waits for a ConfigureNotify).
 *
 *	q or Delete	quit
 *	any other key	shown, with its keysym name
 *	button 1	shown, with the position
 */
#include <X11/Intrinsic.h>
#include <X11/StringDefs.h>
#include <X11/Shell.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* kencc warns on an unused parameter, and on the first one (passed in a
 * register, then spilled) even after a (void) cast; an empty if is a use */
#define UNUSED(x)	if(x){}

static Widget	canvas;
static GC	gc;
static char	lastkey[64] = "(press a key)";
static char	lastbutton[64] = "(click)";
static Pixel	fg, bg;

static void
redraw(void)
{
	Display *d = XtDisplay(canvas);
	Window w = XtWindow(canvas);
	char now[64];
	time_t t;

	if(w == None)
		return;
	t = time(NULL);
	strftime(now, sizeof now, "%H:%M:%S", localtime(&t));
	XClearWindow(d, w);
	XDrawString(d, w, gc, 10, 20, "xshimxt: Xt on xshim", 20);
	XDrawString(d, w, gc, 10, 40, now, strlen(now));
	XDrawString(d, w, gc, 10, 60, lastkey, strlen(lastkey));
	XDrawString(d, w, gc, 10, 80, lastbutton, strlen(lastbutton));
	XDrawRectangle(d, w, gc, 4, 4, 200, 84);
}

static void
expose(Widget w, XtPointer client, XEvent *e, Boolean *cont)
{
	UNUSED(w);
	UNUSED(client);
	UNUSED(cont);
	if(e->xexpose.count == 0)
		redraw();
}

static void
tick(XtPointer client, XtIntervalId *id)
{
	redraw();
	XtAppAddTimeOut((XtAppContext)client, 1000, tick, client);
	UNUSED(id);
}

static void
quit(Widget w, XEvent *e, String *params, Cardinal *n)
{
	XtAppSetExitFlag(XtWidgetToApplicationContext(w));
	UNUSED(e);
	UNUSED(params);
	UNUSED(n);
}

static void
key(Widget w, XEvent *e, String *params, Cardinal *n)
{
	char buf[16];
	KeySym ks;
	int len;
	char *name;

	UNUSED(w);
	UNUSED(params);
	UNUSED(n);
	len = XLookupString(&e->xkey, buf, sizeof buf - 1, &ks, NULL);
	buf[len] = 0;
	name = XKeysymToString(ks);
	snprintf(lastkey, sizeof lastkey, "key %s (keycode %u, state %#x)",
		name != NULL ? name : "?", e->xkey.keycode, e->xkey.state);
	redraw();
}

static void
button(Widget w, XEvent *e, String *params, Cardinal *n)
{
	UNUSED(w);
	UNUSED(params);
	UNUSED(n);
	snprintf(lastbutton, sizeof lastbutton, "button %u at %d,%d",
		e->xbutton.button, e->xbutton.x, e->xbutton.y);
	redraw();
}

static XtActionsRec actions[] = {
	{ "quit",	quit },
	{ "key",	key },
	{ "button",	button },
};

static char translations[] =
	"<Key>q:	quit()\n"
	"<Key>Delete:	quit()\n"
	"<Key>:		key()\n"
	"<Btn1Down>:	button()\n";

int
main(int argc, char **argv)
{
	XtAppContext app;
	Widget top;
	XGCValues v;

	top = XtOpenApplication(&app, "XShimXt", NULL, 0, &argc, argv, NULL,
		applicationShellWidgetClass, NULL, 0);
	XtAppAddActions(app, actions, XtNumber(actions));
	canvas = XtVaCreateManagedWidget("canvas", coreWidgetClass, top,
		XtNwidth, (XtArgVal)240, XtNheight, (XtArgVal)100,
		XtNtranslations, XtParseTranslationTable(translations),
		NULL);
	XtAddEventHandler(canvas, ExposureMask, False, expose, NULL);
	XtRealizeWidget(top);
	XtVaGetValues(canvas, XtNbackground, &bg, NULL);
	fg = BlackPixelOfScreen(XtScreen(canvas));
	v.foreground = fg;
	v.background = bg;
	gc = XtGetGC(canvas, GCForeground | GCBackground, &v);
	XtAppAddTimeOut(app, 1000, tick, (XtPointer)app);
	XtAppMainLoop(app);
	XtDestroyApplicationContext(app);
	return 0;
}
