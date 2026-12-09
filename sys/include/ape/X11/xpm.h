/*
 * APExp: the part of libXpm's interface xshim answers, written for xshim
 * rather than imported.  The names and values are libXpm 3.5's; the
 * attribute structure keeps libXpm's member NAMES and ORDER for the members
 * it has, and stops there -- a client is compiled against this header, so
 * nothing depends on the members it lacks.
 *
 * The reader is xshim's own (xs_xpm.c): XPM3 and XPM2, from a file or from
 * the C array, into a pixmap and a depth-1 mask.  There is no writer and no
 * XImage interface.
 */
#ifndef _APEXP_XPM_H_
#define _APEXP_XPM_H_

#include <X11/Xlib.h>
#include <X11/Xutil.h>

/* Xt defines Pixel; without Xt, libXpm defines it the same way */
#ifndef _XtIntrinsic_h
typedef unsigned long Pixel;
#endif

#define XpmFormat	3
#define XpmVersion	4
#define XpmRevision	11
#define XpmIncludeVersion ((XpmFormat * 100 + XpmVersion) * 100 + XpmRevision)

#define XpmColorError	1
#define XpmSuccess	0
#define XpmOpenFailed	-1
#define XpmFileInvalid	-2
#define XpmNoMemory	-3
#define XpmColorFailed	-4

#define XpmVisual	(1L<<0)
#define XpmColormap	(1L<<1)
#define XpmDepth	(1L<<2)
#define XpmSize		(1L<<3)
#define XpmHotspot	(1L<<4)
#define XpmCharsPerPixel (1L<<5)
#define XpmColorSymbols	(1L<<6)
#define XpmRgbFilename	(1L<<7)
#define XpmInfos	(1L<<8)
#define XpmReturnInfos	XpmInfos
#define XpmReturnPixels	(1L<<9)
#define XpmExtensions	(1L<<10)
#define XpmReturnExtensions XpmExtensions
#define XpmExactColors	(1L<<11)
#define XpmCloseness	(1L<<12)

typedef struct {
	char	*name;
	char	*value;
	Pixel	pixel;
} XpmColorSymbol;

typedef struct {
	unsigned long	valuemask;
	Visual		*visual;
	Colormap	colormap;
	unsigned int	depth;
	unsigned int	width;
	unsigned int	height;
	unsigned int	x_hotspot;
	unsigned int	y_hotspot;
	unsigned int	cpp;
	Pixel		*pixels;
	unsigned int	npixels;
	XpmColorSymbol	*colorsymbols;
	unsigned int	numsymbols;
	char		*rgb_fname;
	unsigned int	nextensions;
	void		*extensions;
	unsigned int	ncolors;
	void		*colorTable;
	char		*hints_cmt;
	char		*colors_cmt;
	char		*pixels_cmt;
	unsigned int	mask_pixel;
	Bool		exactColors;
	unsigned int	closeness;
	unsigned int	red_closeness;
	unsigned int	green_closeness;
	unsigned int	blue_closeness;
	int		color_key;
} XpmAttributes;

_XFUNCPROTOBEGIN

extern int	XpmReadFileToPixmap(Display*, Drawable, const char*, Pixmap*, Pixmap*, XpmAttributes*);
extern int	XpmCreatePixmapFromData(Display*, Drawable, char**, Pixmap*, Pixmap*, XpmAttributes*);
extern void	XpmFreeAttributes(XpmAttributes*);
extern char	*XpmGetErrorString(int);

_XFUNCPROTOEND

#endif
