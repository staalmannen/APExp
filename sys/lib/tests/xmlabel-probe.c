/*
 * xmlabel-probe -- why xfile's menu bar and file list draw no text
 * while its status bar (an XmLabel) does.
 *
 * A PROBE: it asserts nothing, it prints what Motif and xshim compute.
 * xfile's menu labels are XmStringGenerate(..., XmCHARSET_TEXT, NULL) set
 * as XmNlabelString WITH an XmNmnemonic; xmdemo's working cascade takes
 * its label from the widget NAME and has no mnemonic.  XmStringCreate-
 * Localized is the same call as XmStringGenerate(text, NULL,
 * XmCHARSET_TEXT, NULL) (XmString.c:927), so the string is not the
 * difference.  The file list draws through a render table built from
 * the Helvetica XLFDs in xfile's res/fonts.ad.
 *
 * So the cases separate: A is xmdemo's shape, B adds xfile's labelString,
 * C adds the mnemonic, D is an XmLabel with B's string.  E and F ask the
 * font side directly.  A zero height or ascent says "measured with a
 * font that has no size"; a sane size with nothing on screen says the
 * DRAW is the fault; a sane size for A and not B/C names the resource.
 *
 * Run in a rio window:  pcc -o xmlabel-probe xmlabel-probe.c && ./xmlabel-probe
 * It realizes, waits half a second for layout, prints and exits.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Intrinsic.h>
#include <Xm/Xm.h>
#include <Xm/MainW.h>
#include <Xm/RowColumn.h>
#include <Xm/CascadeB.h>
#include <Xm/Label.h>
#include <Xm/XmP.h>

static Widget top, wa, wb, wc, wd;

static void
dims(char *name, Widget w)
{
	Dimension wid = 0, ht = 0, mh = 0, mw = 0;
	XmString s = NULL;
	XmRenderTable rt = NULL;
	Dimension sw = 0, sh = 0;
	int asc = 0, desc = 0, h = 0;

	XtVaGetValues(w, XmNwidth, &wid, XmNheight, &ht, XmNmarginHeight, &mh,
		XmNmarginWidth, &mw, XmNlabelString, &s, XmNrenderTable, &rt, NULL);
	printf("%s: widget %dx%d margins w%d h%d realized=%d\n", name,
		wid, ht, mw, mh, XtIsRealized(w));
	if(rt == NULL){
		printf("%s:   XmNrenderTable is NULL\n", name);
	}else{
		XmRenderTableGetDefaultFontExtents(rt, &h, &asc, &desc);
		printf("%s:   render table default font: height %d ascent %d descent %d\n",
			name, h, asc, desc);
		if(s != NULL){
			char *txt = NULL;

			XmStringExtent(rt, s, &sw, &sh);
			txt = (char*)XmStringUnparse(s, NULL, XmCHARSET_TEXT,
				XmCHARSET_TEXT, NULL, 0, XmOUTPUT_ALL);
			printf("%s:   labelString \"%s\" extent %dx%d empty=%d\n", name,
				txt ? txt : "(null)", sw, sh, XmStringEmpty(s));
			XtFree(txt);
		}
	}
	if(s != NULL)
		XmStringFree(s);
}

static void
font(char *xlfd)
{
	XFontStruct *f;

	f = XLoadQueryFont(XtDisplay(top), xlfd);
	if(f == NULL){
		printf("F: XLoadQueryFont(\"%s\") = NULL\n", xlfd);
		return;
	}
	printf("F: \"%s\": ascent %d descent %d max_bounds.width %d XTextWidth(\"File\") %d\n",
		xlfd, f->ascent, f->descent, f->max_bounds.width,
		XTextWidth(f, "File", 4));
	XFreeFont(XtDisplay(top), f);
}

static void
rendtab(char *xlfd)
{
	Arg a[4];
	int n = 0, h = 0, asc = 0, desc = 0;
	XmRendition r;
	XmRenderTable rt;
	XmString s;
	Dimension sw = 0, sh = 0;

	XtSetArg(a[n], XmNfontName, xlfd); n++;
	XtSetArg(a[n], XmNfontType, XmFONT_IS_FONT); n++;
	XtSetArg(a[n], XmNloadModel, XmLOAD_IMMEDIATE); n++;
	r = XmRenditionCreate(top, "regular", a, n);
	rt = XmRenderTableAddRenditions(NULL, &r, 1, XmMERGE_REPLACE);
	XmRenderTableGetDefaultFontExtents(rt, &h, &asc, &desc);
	s = XmStringGenerate("probe.c", NULL, XmCHARSET_TEXT, "regular");
	XmStringExtent(rt, s, &sw, &sh);
	printf("E: rendition \"%s\": height %d ascent %d descent %d; \"probe.c\" extent %dx%d\n",
		xlfd, h, asc, desc, sw, sh);
	XmStringFree(s);
	XmRenderTableFree(rt);
	XmRenditionFree(r);
}

static void
report(XtPointer cd, XtIntervalId *id)
{
	(void)cd; (void)id;
	dims("A cascade, name only (xmdemo's shape)", wa);
	dims("B cascade, XmNlabelString", wb);
	dims("C cascade, labelString + mnemonic (xfile's shape)", wc);
	dims("D label, same string", wd);
	rendtab("-*-helvetica-medium-r-*-*-12-*-*-*-*-*-*-*");
	rendtab("fixed");
	font("-*-helvetica-medium-r-*-*-12-*-*-*-*-*-*-*");
	font("fixed");
	printf("xmlabel-probe: done\n");
	fflush(stdout);
	exit(0);
}

int
main(int argc, char **argv)
{
	XtAppContext app;
	Widget main, bar, work, m1, m2, m3;
	XmString s;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("xmlabel-probe: starting\n");
	top = XtAppInitialize(&app, "XmLabelProbe", NULL, 0, &argc, argv,
		NULL, NULL, 0);
	main = XmCreateMainWindow(top, "main", NULL, 0);
	XtManageChild(main);
	bar = XmCreateMenuBar(main, "bar", NULL, 0);

	m1 = XmCreatePulldownMenu(bar, "m1", NULL, 0);
	wa = XtVaCreateManagedWidget("File", xmCascadeButtonWidgetClass, bar,
		XmNsubMenuId, m1, NULL);

	m2 = XmCreatePulldownMenu(bar, "m2", NULL, 0);
	s = XmStringGenerate("Edit", NULL, XmCHARSET_TEXT, NULL);
	wb = XtVaCreateManagedWidget("editCascade", xmCascadeButtonWidgetClass, bar,
		XmNsubMenuId, m2, XmNlabelString, s, NULL);
	XmStringFree(s);

	m3 = XmCreatePulldownMenu(bar, "m3", NULL, 0);
	s = XmStringGenerate("View", NULL, XmCHARSET_TEXT, NULL);
	wc = XtVaCreateManagedWidget("viewCascade", xmCascadeButtonWidgetClass, bar,
		XmNsubMenuId, m3, XmNlabelString, s, XmNmnemonic, (KeySym)'V', NULL);
	XtManageChild(bar);

	work = XtVaCreateManagedWidget("work", xmRowColumnWidgetClass, main, NULL);
	wd = XtVaCreateManagedWidget("label", xmLabelWidgetClass, work,
		XmNlabelString, s, NULL);
	XmStringFree(s);
	XmMainWindowSetAreas(main, bar, NULL, NULL, NULL, work);

	XtRealizeWidget(top);
	XtAppAddTimeOut(app, 500, report, NULL);
	XtAppMainLoop(app);
	return 0;
}
