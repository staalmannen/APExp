/*
 * xawdemo -- the Athena widgets (libXaw) on libXt and libxshim, in one rio
 * window.  What it exercises beyond xshimxt, which had no widget set:
 *
 *	Form		constraint geometry: children placed by fromHoriz/fromVert
 *	Label		text in a font asked for by XLFD, which xshim resolves to
 *			a native /lib/font/bit font (see xs_xlfd.c)
 *	Command		button-1 highlight, set and notify; a callback
 *	Toggle		a radio pair, so XawToggleGetCurrent and radioData
 *	AsciiText	an editable line: the keyboard map, the Text widget's own
 *			translations, the sink drawing in a font set (xs_fontset.c)
 *
 *	Count		adds one to the number in the label
 *	Copy		puts the text field's contents into the label
 *	Dim		makes Count insensitive, or sensitive again: Xaw greys its
 *			text with a TILED GC and its border with a stippled
 *			border pixmap, so this is the fill-style test
 *	Quit, or q in the label area
 *			exit
 *
 * The fallback resources name fonts the way an X program does.  On a
 * machine without the families asked for, xshim falls back to the nearest
 * size it has, and to the default font for `fixed' and `variable'.  Each is
 * given twice, as `font' and as `fontSet': xshim turns on Xaw's
 * `international' mode by default (Plan 9's text is UTF-8; the 8-bit mode is
 * Latin-1, as on any X server), and in it the widgets read the font set.
 * Run with -xrm '*international: false' for the 8-bit mode.
 */
#include <X11/Intrinsic.h>
#include <X11/StringDefs.h>
#include <X11/Shell.h>
#include <X11/Xaw/Form.h>
#include <X11/Xaw/Label.h>
#include <X11/Xaw/Command.h>
#include <X11/Xaw/Toggle.h>
#include <X11/Xaw/AsciiText.h>
#include <stdio.h>
#include <stdlib.h>

/* kencc warns on an unused parameter, and on the first one (passed in a
 * register, then spilled) even after a (void) cast; an empty if is a use */
#define UNUSED(x)	if(x){}

static String fallback[] = {
	"*font:		-*-helvetica-medium-r-normal--12-*-*-*-*-*-*-*",
	"*fontSet:	-*-helvetica-medium-r-normal--12-*-*-*-*-*-*-*",
	"*title.font:	-*-helvetica-bold-r-normal--14-*-*-*-*-*-*-*",
	"*title.fontSet:	-*-helvetica-bold-r-normal--14-*-*-*-*-*-*-*",
	"*text*font:	fixed",
	"*text*fontSet:	fixed",
	"*text.width:	240",
	"*text*editType:	edit",
	"*title.label:	xawdemo: Athena widgets on xshim",
	"*title.borderWidth:	0",
	"*count.label:	Count",
	"*copy.label:	Copy",
	"*quit.label:	Quit",
	"*dim.label:	Dim",
	"*small.label:	small",
	"*large.label:	large",
	NULL,
};

static Widget	title, text, small, countw;
static int	count;

static void
setlabel(char *s)
{
	Arg a[1];

	XtSetArg(a[0], XtNlabel, s);
	XtSetValues(title, a, 1);
	printf("label: %s\n", s);
	fflush(stdout);
}

static void
docount(Widget w, XtPointer client, XtPointer call)
{
	char buf[64];

	UNUSED(w); UNUSED(client); UNUSED(call);
	snprintf(buf, sizeof buf, "count %d (%s)", ++count,
		XawToggleGetCurrent(small) == (XtPointer)1 ? "small" : "large");
	setlabel(buf);
}

static void
docopy(Widget w, XtPointer client, XtPointer call)
{
	Arg a[1];
	String s;

	UNUSED(w); UNUSED(client); UNUSED(call);
	s = NULL;
	XtSetArg(a[0], XtNstring, &s);
	XtGetValues(text, a, 1);
	setlabel(s != NULL ? s : "(no text)");
}

static void
dodim(Widget w, XtPointer client, XtPointer call)
{
	UNUSED(w); UNUSED(client); UNUSED(call);
	XtSetSensitive(countw, !XtIsSensitive(countw));
	setlabel(XtIsSensitive(countw) ? "Count is sensitive" : "Count is insensitive");
}

static void
doquit(Widget w, XtPointer client, XtPointer call)
{
	UNUSED(w); UNUSED(client); UNUSED(call);
	printf("quit\n");
	exit(0);
}

static void
quitaction(Widget w, XEvent *e, String *p, Cardinal *n)
{
	UNUSED(w); UNUSED(e); UNUSED(p); UNUSED(n);
	doquit(NULL, NULL, NULL);
}

static XtActionsRec actions[] = {
	{ "quit", quitaction },
};

static Widget
button(char *name, Widget parent, Widget horiz, Widget vert, XtCallbackProc cb)
{
	Widget b;
	Arg a[2];
	int n;

	n = 0;
	XtSetArg(a[n], XtNfromHoriz, horiz); n++;
	XtSetArg(a[n], XtNfromVert, vert); n++;
	b = XtCreateManagedWidget(name, commandWidgetClass, parent, a, n);
	XtAddCallback(b, XtNcallback, cb, NULL);
	return b;
}

int
main(int argc, char **argv)
{
	XtAppContext app;
	Widget top, form, count, copy, quit, large;
	Arg a[4];
	int n;

	top = XtAppInitialize(&app, "XawDemo", NULL, 0, &argc, argv,
		fallback, NULL, 0);
	XtAppAddActions(app, actions, XtNumber(actions));
	form = XtCreateManagedWidget("form", formWidgetClass, top, NULL, 0);

	title = XtCreateManagedWidget("title", labelWidgetClass, form, NULL, 0);
	XtOverrideTranslations(title, XtParseTranslationTable("<Key>q: quit()"));

	count = button("count", form, NULL, title, docount);
	countw = count;
	copy = button("copy", form, count, title, docopy);
	quit = button("quit", form, copy, title, doquit);
	button("dim", form, quit, title, dodim);

	n = 0;
	XtSetArg(a[n], XtNfromVert, count); n++;
	XtSetArg(a[n], XtNradioData, (XtPointer)1); n++;
	XtSetArg(a[n], XtNstate, True); n++;
	small = XtCreateManagedWidget("small", toggleWidgetClass, form, a, n);
	n = 0;
	XtSetArg(a[n], XtNfromVert, count); n++;
	XtSetArg(a[n], XtNfromHoriz, small); n++;
	XtSetArg(a[n], XtNradioData, (XtPointer)2); n++;
	XtSetArg(a[n], XtNradioGroup, small); n++;
	large = XtCreateManagedWidget("large", toggleWidgetClass, form, a, n);
	UNUSED(large);

	n = 0;
	XtSetArg(a[n], XtNfromVert, small); n++;
	XtSetArg(a[n], XtNstring, "type here"); n++;
	text = XtCreateManagedWidget("text", asciiTextWidgetClass, form, a, n);

	XtRealizeWidget(top);
	XtAppMainLoop(app);
	return 0;
}
