/*
 * xmdemo -- the Motif widgets (libXm 2.3.8) on libXt and libxshim, in one
 * rio window.  What it exercises:
 *
 *	XmMainWindow	a menu bar over a work area
 *	XmCascadeButton	the File menu, a pulldown XmRowColumn in a MenuShell
 *	XmLabel		a heading
 *	XmPushButton	Count adds one to the number in the label
 *	XmToggleButton	a radio box of two, in an XmRowColumn with radioBehavior
 *	XmTextField	an editable line; Copy puts its contents in the label
 *	XmScale		a slider; moving it prints its value
 *
 * Every callback prints what it did, so a scripted run can be read without
 * looking at the window.  ON 9front RUN IT WITH STDOUT REDIRECTED
 * (./6.out >/tmp/xmdemo.log): this process draws in the very rio window
 * its stdout goes to, and rio, writing a line of text there, repaints its
 * own text frame -- scroll bar included -- over the left of the widgets.
 * That looked exactly like a clipping bug in xshim and was not one.
 */
#include <Xm/Xm.h>
#include <Xm/MainW.h>
#include <Xm/RowColumn.h>
#include <Xm/CascadeB.h>
#include <Xm/PushB.h>
#include <Xm/Label.h>
#include <Xm/ToggleB.h>
#include <Xm/TextF.h>
#include <Xm/Scale.h>
#include <stdio.h>
#include <stdlib.h>

/* kencc warns on an unused parameter, even after a (void) cast */
#define UNUSED(x)	if(x){}

static String fallback[] = {
	"*fontList:	-*-helvetica-medium-r-normal--12-*-*-*-*-*-*-*",
	"*text.fontList:	fixed",
	"*title.labelString:	xmdemo: Motif widgets on xshim",
	"*count.labelString:	Count",
	"*copy.labelString:	Copy",
	"*small.labelString:	small",
	"*large.labelString:	large",
	"*file.labelString:	File",
	"*quit.labelString:	Quit",
	"*text.columns:	24",
	"*text.value:	type here",
	"*scale.orientation:	horizontal",
	"*scale.showValue:	True",
	"*scale.maximum:	100",
	NULL,
};

static Widget title, text;
static int counter;

static void
setlabel(char *s)
{
	XmString x;

	x = XmStringCreateLocalized(s);
	XtVaSetValues(title, XmNlabelString, x, NULL);
	XmStringFree(x);
	printf("label: %s\n", s);
	fflush(stdout);
}

static void
docount(Widget w, XtPointer client, XtPointer call)
{
	char buf[32];

	UNUSED(w); UNUSED(client); UNUSED(call);
	snprintf(buf, sizeof buf, "count %d", ++counter);
	setlabel(buf);
}

static void
docopy(Widget w, XtPointer client, XtPointer call)
{
	char *s;

	UNUSED(w); UNUSED(client); UNUSED(call);
	s = XmTextFieldGetString(text);
	setlabel(s);
	XtFree(s);
}

static void
dotoggle(Widget w, XtPointer client, XtPointer call)
{
	XmToggleButtonCallbackStruct *t;

	UNUSED(client);
	t = (XmToggleButtonCallbackStruct*)call;
	printf("toggle %s: %s\n", XtName(w), t->set ? "set" : "unset");
	fflush(stdout);
}

static void
doscale(Widget w, XtPointer client, XtPointer call)
{
	UNUSED(w); UNUSED(client);
	printf("scale: %d\n", ((XmScaleCallbackStruct*)call)->value);
	fflush(stdout);
}

static void
doquit(Widget w, XtPointer client, XtPointer call)
{
	UNUSED(w); UNUSED(client); UNUSED(call);
	printf("quit\n");
	exit(0);
}

/* where each widget landed, for a run that cannot look at the window */
static void
geometry(Widget w, int depth)
{
	Position x, y;
	Dimension wd, ht;
	WidgetList kids;
	Cardinal n, i;

	XtVaGetValues(w, XmNx, &x, XmNy, &y, XmNwidth, &wd, XmNheight, &ht, NULL);
	printf("%*s%s %dx%d+%d+%d\n", depth*2, "", XtName(w), wd, ht, x, y);
	if(XtIsComposite(w)){
		kids = NULL;
		n = 0;
		XtVaGetValues(w, XmNchildren, &kids, XmNnumChildren, &n, NULL);
		for(i = 0; i < n; i++)
			geometry(kids[i], depth+1);
	}
}

int
main(int argc, char **argv)
{
	XtAppContext app;
	Widget top, main, bar, menu, casc, work, row, radio, w;

	top = XtAppInitialize(&app, "XmDemo", NULL, 0, &argc, argv,
		fallback, NULL, 0);
	main = XmCreateMainWindow(top, "main", NULL, 0);
	XtManageChild(main);

	bar = XmCreateMenuBar(main, "bar", NULL, 0);
	menu = XmCreatePulldownMenu(bar, "filemenu", NULL, 0);
	w = XmCreatePushButton(menu, "quit", NULL, 0);
	XtAddCallback(w, XmNactivateCallback, doquit, NULL);
	XtManageChild(w);
	casc = XtVaCreateManagedWidget("file", xmCascadeButtonWidgetClass, bar,
		XmNsubMenuId, menu, NULL);
	UNUSED(casc);
	XtManageChild(bar);

	work = XtVaCreateManagedWidget("work", xmRowColumnWidgetClass, main,
		XmNorientation, XmVERTICAL, NULL);
	title = XtCreateManagedWidget("title", xmLabelWidgetClass, work, NULL, 0);

	row = XtVaCreateManagedWidget("buttons", xmRowColumnWidgetClass, work,
		XmNorientation, XmHORIZONTAL, NULL);
	w = XtCreateManagedWidget("count", xmPushButtonWidgetClass, row, NULL, 0);
	XtAddCallback(w, XmNactivateCallback, docount, NULL);
	w = XtCreateManagedWidget("copy", xmPushButtonWidgetClass, row, NULL, 0);
	XtAddCallback(w, XmNactivateCallback, docopy, NULL);

	radio = XmCreateRadioBox(work, "radio", NULL, 0);
	w = XtVaCreateManagedWidget("small", xmToggleButtonWidgetClass, radio,
		XmNset, True, NULL);
	XtAddCallback(w, XmNvalueChangedCallback, dotoggle, NULL);
	w = XtCreateManagedWidget("large", xmToggleButtonWidgetClass, radio, NULL, 0);
	XtAddCallback(w, XmNvalueChangedCallback, dotoggle, NULL);
	XtManageChild(radio);

	text = XtCreateManagedWidget("text", xmTextFieldWidgetClass, work, NULL, 0);
	w = XtCreateManagedWidget("scale", xmScaleWidgetClass, work, NULL, 0);
	XtAddCallback(w, XmNvalueChangedCallback, doscale, NULL);

	XmMainWindowSetAreas(main, bar, NULL, NULL, NULL, work);
	XtRealizeWidget(top);
	if(getenv("XMDEMO_GEOMETRY") != NULL)
		geometry(top, 0);
	XtAppMainLoop(app);
	return 0;
}
