/*
 * APExp: the SHAPE extension's client interface, written for xshim rather
 * than imported (libXext's shape.h plus xorgproto's shapeconst.h).  The names
 * and values are the protocol's.
 *
 * xshim's windows are rectangles in a software window tree, so the extension
 * is ABSENT: XShapeQueryExtension answers False, which is what a client asks
 * before shaping anything (Xaw's Command does).  The combine calls exist for
 * the clients that shape without asking (Xaw's Pixmap.c, Xmu's ShapeWidg.c)
 * and change nothing: the window keeps its bounding rectangle.
 */
#ifndef _APEXP_SHAPE_H_
#define _APEXP_SHAPE_H_

#include <X11/Xlib.h>
#include <X11/Xutil.h>

#define SHAPENAME		"SHAPE"
#define SHAPE_MAJOR_VERSION	1
#define SHAPE_MINOR_VERSION	1

#define ShapeSet		0
#define ShapeUnion		1
#define ShapeIntersect		2
#define ShapeSubtract		3
#define ShapeInvert		4

#define ShapeBounding		0
#define ShapeClip		1
#define ShapeInput		2

#define ShapeNotifyMask		(1L << 0)
#define ShapeNotify		0
#define ShapeNumberEvents	(ShapeNotify + 1)

_XFUNCPROTOBEGIN

extern Bool	XShapeQueryExtension(Display*, int*, int*);
extern Status	XShapeQueryVersion(Display*, int*, int*);
extern void	XShapeCombineRegion(Display*, Window, int, int, int, Region, int);
extern void	XShapeCombineRectangles(Display*, Window, int, int, int, XRectangle*, int, int, int);
extern void	XShapeCombineMask(Display*, Window, int, int, int, Pixmap, int);
extern void	XShapeCombineShape(Display*, Window, int, int, int, Window, int, int);
extern void	XShapeOffsetShape(Display*, Window, int, int, int);
extern void	XShapeSelectInput(Display*, Window, unsigned long);
extern unsigned long	XShapeInputSelected(Display*, Window);

_XFUNCPROTOEND

#endif
