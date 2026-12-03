#include <X11/Xlibint.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include <X11/xpm.h>
#include <stdlib.h>

#define UNUSED(x)	if(x){}else{}

/*
 * The two extension interfaces Xaw and Xmu link against, both written for
 * xshim (the headers say why each answers as it does).
 *
 * SHAPE is absent: xshim's windows are rectangles.  XShapeQueryExtension says
 * so, and the calls that would change a shape leave the rectangle alone.
 */
Bool
XShapeQueryExtension(Display *dpy, int *event_base, int *error_base)
{
	UNUSED(dpy);
	*event_base = 0;
	*error_base = 0;
	return False;
}

Status
XShapeQueryVersion(Display *dpy, int *major, int *minor)
{
	UNUSED(dpy);
	*major = 0;
	*minor = 0;
	return 0;
}

void
XShapeCombineRegion(Display *dpy, Window w, int kind, int x, int y, Region r, int op)
{
	UNUSED(dpy); UNUSED(w); UNUSED(kind); UNUSED(x); UNUSED(y); UNUSED(r); UNUSED(op);
}

void
XShapeCombineRectangles(Display *dpy, Window w, int kind, int x, int y,
	XRectangle *rects, int n, int op, int ordering)
{
	UNUSED(dpy); UNUSED(w); UNUSED(kind); UNUSED(x); UNUSED(y);
	UNUSED(rects); UNUSED(n); UNUSED(op); UNUSED(ordering);
}

void
XShapeCombineMask(Display *dpy, Window w, int kind, int x, int y, Pixmap mask, int op)
{
	UNUSED(dpy); UNUSED(w); UNUSED(kind); UNUSED(x); UNUSED(y); UNUSED(mask); UNUSED(op);
}

void
XShapeCombineShape(Display *dpy, Window w, int kind, int x, int y, Window src,
	int srckind, int op)
{
	UNUSED(dpy); UNUSED(w); UNUSED(kind); UNUSED(x); UNUSED(y);
	UNUSED(src); UNUSED(srckind); UNUSED(op);
}

void
XShapeOffsetShape(Display *dpy, Window w, int kind, int x, int y)
{
	UNUSED(dpy); UNUSED(w); UNUSED(kind); UNUSED(x); UNUSED(y);
}

void
XShapeSelectInput(Display *dpy, Window w, unsigned long mask)
{
	UNUSED(dpy); UNUSED(w); UNUSED(mask);
}

unsigned long
XShapeInputSelected(Display *dpy, Window w)
{
	UNUSED(dpy); UNUSED(w);
	return 0;
}

/*
 * XPM: there is no reader yet, so a file cannot be opened as one -- a real
 * failure, reported as XpmOpenFailed, which the caller handles (Xaw's
 * Pixmap.c draws without the pixmap and says which resource failed).
 */
int
XpmReadFileToPixmap(Display *dpy, Drawable d, const char *file, Pixmap *pix,
	Pixmap *mask, XpmAttributes *attr)
{
	UNUSED(dpy); UNUSED(d); UNUSED(file); UNUSED(attr);
	if(pix != NULL)
		*pix = None;
	if(mask != NULL)
		*mask = None;
	return XpmOpenFailed;
}

void
XpmFreeAttributes(XpmAttributes *attr)
{
	UNUSED(attr);
}

char*
XpmGetErrorString(int code)
{
	switch(code){
	case XpmSuccess:	return "XpmSuccess";
	case XpmColorError:	return "XpmColorError";
	case XpmOpenFailed:	return "XpmOpenFailed";
	case XpmFileInvalid:	return "XpmFileInvalid";
	case XpmNoMemory:	return "XpmNoMemory";
	case XpmColorFailed:	return "XpmColorFailed";
	}
	return "Invalid XpmError";
}
