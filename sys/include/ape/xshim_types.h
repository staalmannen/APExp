/*
 * xshim_types.h -- the X types the shim shares between its public header
 * and its implementation.  It names struct _XDisplay only as a tag, so it can be
 * included beside libdraw's own Display type without a clash.
 */
#ifndef _XSHIM_TYPES_H_
#define _XSHIM_TYPES_H_

typedef unsigned long XID;
typedef XID Window;
typedef XID Drawable;
typedef unsigned long Time;
typedef unsigned long Atom;
typedef XID Pixmap;

/* regions: a bounding box, see xs_region.c */
typedef struct _XRegion *Region;
#define RectangleOut	0
#define RectangleIn	1
#define RectanglePart	2

/* the predefined atoms are 1..68, as in X11 */
#define XA_LAST_PREDEFINED ((Atom) 68)
#define XA_STRING ((Atom) 31)
#define XA_WM_NAME ((Atom) 39)
/* for the window-manager policy (window.c); spelled character for character
 * as <X11/Xatom.h> spells it, since a TU may see both and cpp refuses a
 * redefinition whose white space differs -- the three above did, which
 * stopped window.c including Xatom.h; they match it now too */
#ifndef XA_WM_TRANSIENT_FOR
#define XA_WM_TRANSIENT_FOR ((Atom) 68)
#endif
typedef int Bool;
typedef int Status;

#define True	1
#define False	0
#define None	0L

/* the ids this library hands out */
#define XSHIM_ROOT	1L
#define CurrentTime	0L
#define XSHIM_WINDOW	2L

/* GC functions: only GXcopy is implemented */
#define GXcopy	3

/* GC value mask bits, as in Xlib */
#define GCFunction	(1L<<0)
#define GCPlaneMask	(1L<<1)
#define GCForeground	(1L<<2)
#define GCBackground	(1L<<3)
#define GCLineWidth	(1L<<4)
#define GCLineStyle	(1L<<5)
#define GCCapStyle	(1L<<6)
#define GCJoinStyle	(1L<<7)
#define GCFillStyle	(1L<<8)
#define GCFillRule	(1L<<9)
#define GCTile	(1L<<10)
#define GCStipple	(1L<<11)
#define GCTileStipXOrigin	(1L<<12)
#define GCTileStipYOrigin	(1L<<13)
#define GCFont	(1L<<14)
#define GCSubwindowMode	(1L<<15)
#define GCGraphicsExposures	(1L<<16)
#define GCClipXOrigin	(1L<<17)
#define GCClipYOrigin	(1L<<18)
#define GCClipMask	(1L<<19)
#define GCDashOffset	(1L<<20)
#define GCDashList	(1L<<21)
#define GCArcMode	(1L<<22)

/* event masks, accepted and ignored: the shim delivers every event it has */
#define KeyPressMask		(1L<<0)
#define ButtonPressMask		(1L<<2)
#define ButtonReleaseMask	(1L<<3)
#define PointerMotionMask	(1L<<6)
#define ExposureMask		(1L<<15)
#ifndef EnterWindowMask
#define EnterWindowMask		(1L<<4)
#define LeaveWindowMask		(1L<<5)
#define Button1MotionMask	(1L<<8)
#define ButtonMotionMask	(1L<<13)
#define EnterNotify		7
#define LeaveNotify		8
#define NotifyNormal		0
#define NotifyGrab		1
#define NotifyUngrab		2
#define NotifyAncestor		0
#define NotifyVirtual		1
#define NotifyInferior		2
#define NotifyNonlinear		3
#define NotifyNonlinearVirtual	4
#define Button1Mask		(1<<8)
#endif

/* event types, with Xlib's numbers */
#define KeyPress		2
#define ButtonPress		4
#define ButtonRelease		5
#define MotionNotify		6
#define Expose			12

/* the standard X11 definition, verbatim: clients and the library share its layout */
typedef XID Colormap;
#define CWBackPixel	(1L<<1)
#define CWBorderPixel	(1L<<3)
#define CWOverrideRedirect	(1L<<9)
#define CWEventMask	(1L<<11)
#define InputOutput	1
#define PointerRoot	1
typedef struct {
    XID background_pixmap;	/* background or None or ParentRelative */
    unsigned long background_pixel;	/* background pixel */
    XID border_pixmap;	/* border of the window */
    unsigned long border_pixel;	/* border pixel value */
    int bit_gravity;		/* one of bit gravity values */
    int win_gravity;		/* one of the window gravity values */
    int backing_store;		/* NotUseful, WhenMapped, Always */
    unsigned long backing_planes;/* planes to be preserved if possible */
    unsigned long backing_pixel;/* value to use in restoring planes */
    Bool save_under;		/* should bits under be saved? (popups) */
    long event_mask;		/* set of events that should be saved */
    long do_not_propagate_mask;	/* set of events that should not propagate */
    Bool override_redirect;	/* boolean value for override-redirect */
    Colormap colormap;		/* color map to be associated with window */
    XID cursor;		/* a Cursor; typed XID here because libdraw owns the name Cursor */
} XSetWindowAttributes;

typedef struct { short x, y; } XPoint;
typedef struct { short x, y; unsigned short width, height; } XRectangle;
typedef struct { short x1, y1, x2, y2; } XSegment;
typedef struct { short x, y; unsigned short width, height; short angle1, angle2; } XArc;


/* Tk's layout, copied verbatim: a GC is this record, and Tk reads its fields. */
typedef struct {
	int function;		/* logical operation */
	unsigned long plane_mask;/* plane mask */
	unsigned long foreground;/* foreground pixel */
	unsigned long background;/* background pixel */
	int line_width;		/* line width */
	int line_style;	 	/* LineSolid, LineOnOffDash, LineDoubleDash */
	int cap_style;	  	/* CapNotLast, CapButt,
				   CapRound, CapProjecting */
	int join_style;	 	/* JoinMiter, JoinRound, JoinBevel */
	int fill_style;	 	/* FillSolid, FillTiled,
				   FillStippled, FillOpaqueStippled */
	int fill_rule;	  	/* EvenOddRule, WindingRule */
	int arc_mode;		/* ArcChord, ArcPieSlice */
	Pixmap tile;		/* tile pixmap for tiling operations */
	Pixmap stipple;		/* stipple 1 plane pixmap for stippling */
	int ts_x_origin;	/* offset for tile or stipple operations */
	int ts_y_origin;
        XID font;	/* an X Font; typed XID here because libdraw owns the name Font */        /* default text font for text operations */
	int subwindow_mode;     /* ClipByChildren, IncludeInferiors */
	Bool graphics_exposures;/* boolean, should exposures be generated */
	int clip_x_origin;	/* origin for clipping */
	int clip_y_origin;
	Pixmap clip_mask;	/* bitmap clipping; other calls for rects */
	int dash_offset;	/* patterned/dashed line information */
	char dashes;
} XGCValues;
typedef XGCValues *GC;

#define Success	0
#define LineSolid	0
#define LineOnOffDash	1
#define LineDoubleDash	2
#define CapNotLast	0
#define CapButt	1
#define CapRound	2
#define CapProjecting	3
#define JoinMiter	0
#define JoinRound	1
#define JoinBevel	2
#define FillSolid	0
#define FillTiled	1
#define FillStippled	2
#define FillOpaqueStippled	3
#define EvenOddRule	0
#define WindingRule	1
#define ArcChord	0
#define ArcPieSlice	1
#define ClipByChildren	0
#define IncludeInferiors	1

typedef struct {
	int type;
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;
} XAnyEvent;

typedef struct {
	int type;
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int x_root, y_root;
	unsigned int state;
	unsigned int keycode;	/* the rune typed, for now */
	Bool same_screen;
} XKeyEvent;

typedef struct {
	int type;
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int x_root, y_root;
	unsigned int state;
	unsigned int button;
	Bool same_screen;
} XButtonEvent;

typedef struct {
	int type;
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int x_root, y_root;
	unsigned int state;
	unsigned int is_hint;
	Bool same_screen;
} XMotionEvent;

/* the standard X11 definition, verbatim */
typedef struct {
	int type;		/* EnterNotify or LeaveNotify */
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;		/* the window it is reported on */
	Window root;
	Window subwindow;	/* the child on the pointer's path, or None */
	Time time;
	int x, y;
	int x_root, y_root;
	int mode;		/* NotifyNormal, NotifyGrab, NotifyUngrab */
	int detail;		/* NotifyAncestor ... NotifyNonlinearVirtual */
	Bool same_screen;
	Bool focus;
	unsigned int state;
} XCrossingEvent;

/* the standard X11 definition, verbatim: FocusIn and FocusOut (event.c,
 * focuscheck) */
#ifndef FocusIn
#define FocusIn			9
#define FocusOut		10
#endif
#ifndef FocusChangeMask
#define FocusChangeMask		(1L<<21)
#endif
typedef struct {
	int type;		/* FocusIn or FocusOut */
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;		/* the window it is reported on */
	int mode;		/* NotifyNormal, NotifyWhileGrabbed, NotifyGrab,
				 * NotifyUngrab */
	int detail;		/* NotifyAncestor ... NotifyDetailNone */
} XFocusChangeEvent;

/* the standard X11 definitions, verbatim (event.c, xs_event_copyexpose) */
#ifndef GraphicsExpose
#define GraphicsExpose		13
#define NoExpose		14
#endif
typedef struct {
	int type;		/* GraphicsExpose */
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Drawable drawable;
	int x, y;
	int width, height;
	int count;		/* how many more follow */
	int major_code;		/* X_CopyArea or X_CopyPlane */
	int minor_code;
} XGraphicsExposeEvent;
typedef struct {
	int type;		/* NoExpose */
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Drawable drawable;
	int major_code;
	int minor_code;
} XNoExposeEvent;

/* the standard X11 definition, verbatim (event.c, xs_event_visibility) */
#ifndef VisibilityNotify
#define VisibilityNotify	15
#endif
#ifndef VisibilityChangeMask
#define VisibilityChangeMask	(1L<<16)
#endif
#ifndef VisibilityUnobscured
#define VisibilityUnobscured	0
#endif
typedef struct {
	int type;		/* VisibilityNotify */
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;
	int state;		/* VisibilityUnobscured ... VisibilityFullyObscured */
} XVisibilityEvent;

typedef struct {
	int type;
	unsigned long serial;
	Bool send_event;
	struct _XDisplay *display;
	Window window;
	int x, y;
	int width, height;
	int count;
} XExposeEvent;

/* property and selection events, verbatim from the standard Xlib.h */
#define PropertyNotify		28
#define SelectionClear		29
#define SelectionRequest	30
#define SelectionNotify		31
#define PropertyChangeMask	(1L<<22)
#define PropertyNewValue	0
#define PropertyDelete		1
#define PropModeReplace		0
#define PropModePrepend		1
#define PropModeAppend		2
#define AnyPropertyType		0L
#define GrabSuccess		0
#define NoEventMask		0L
typedef char *XPointer;
#define QueuedAlready		0
#define QueuedAfterReading	1
#define QueuedAfterFlush	2

typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window window;
	Atom atom;
	Time time;
	int state;		/* NewValue, Deleted */
} XPropertyEvent;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window window;
	Atom selection;
	Time time;
} XSelectionClearEvent;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window owner;
	Window requestor;
	Atom selection;
	Atom target;
	Atom property;
	Time time;
} XSelectionRequestEvent;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window requestor;
	Atom selection;
	Atom target;
	Atom property;		/* ATOM or None */
	Time time;
} XSelectionEvent;

/* XConfigureWindow, verbatim */
#define CWX		(1<<0)
#define CWY		(1<<1)
#define CWWidth		(1<<2)
#define CWHeight	(1<<3)
#define CWBorderWidth	(1<<4)
#define CWSibling	(1<<5)
#define CWStackMode	(1<<6)
#define Above		0
#define Below		1
typedef struct {
    int x, y;
    int width, height;
    int border_width;
    Window sibling;
    int stack_mode;
} XWindowChanges;

#ifndef DestroyNotify
#define DestroyNotify	17
#endif
#ifndef UnmapNotify
#define UnmapNotify	18
#endif
#ifndef MapNotify
#define MapNotify	19
#endif
#ifndef ConfigureNotify
#define ConfigureNotify	22
#endif
#ifndef StructureNotifyMask
#define StructureNotifyMask	(1L<<17)
#endif
#ifndef SubstructureNotifyMask
#define SubstructureNotifyMask	(1L<<19)
#endif
#ifndef IsUnmapped
#define IsUnmapped	0
#endif
#ifndef IsUnviewable
#define IsUnviewable	1
#endif
#ifndef IsViewable
#define IsViewable	2
#endif
#ifndef InputOutput
#define InputOutput	1
#endif
#ifndef InputOnly
#define InputOnly	2
#endif
#ifndef CopyFromParent
#define CopyFromParent	0L
#endif
#ifndef RevertToPointerRoot
#define RevertToPointerRoot	1
#endif
#ifndef ParentRelative
#define ParentRelative	1L
#endif
#ifndef CWBackPixmap
#define CWBackPixmap	(1L<<0)
#endif
#ifndef CWBackPixel
#define CWBackPixel	(1L<<1)
#endif
#ifndef CWBorderPixmap
#define CWBorderPixmap	(1L<<2)
#endif
#ifndef CWBorderPixel
#define CWBorderPixel	(1L<<3)
#endif
#ifndef CWBitGravity
#define CWBitGravity	(1L<<4)
#endif
#ifndef CWWinGravity
#define CWWinGravity	(1L<<5)
#endif
#ifndef CWBackingStore
#define CWBackingStore	(1L<<6)
#endif
#ifndef CWBackingPlanes
#define CWBackingPlanes	(1L<<7)
#endif
#ifndef CWBackingPixel
#define CWBackingPixel	(1L<<8)
#endif
#ifndef CWOverrideRedirect
#define CWOverrideRedirect	(1L<<9)
#endif
#ifndef CWSaveUnder
#define CWSaveUnder	(1L<<10)
#endif
#ifndef CWEventMask
#define CWEventMask	(1L<<11)
#endif
#ifndef CWDontPropagate
#define CWDontPropagate	(1L<<12)
#endif
#ifndef CWColormap
#define CWColormap	(1L<<13)
#endif
#ifndef CWCursor
#define CWCursor	(1L<<14)
#endif

/* structure events, verbatim */
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window event;
	Window window;
} XDestroyWindowEvent;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window event;
	Window window;
	Bool from_configure;
} XUnmapEvent;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window event;
	Window window;
	Bool override_redirect;	/* boolean, is override set... */
} XMapEvent;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window event;
	Window window;
	int x, y;
	int width, height;
	int border_width;
	Window above;
	Bool override_redirect;
} XConfigureEvent;

/* the keyboard, verbatim */
typedef XID KeySym;
typedef unsigned char KeyCode;
#ifndef NoSymbol
#define NoSymbol	0L
#endif
#ifndef ShiftMask
#define ShiftMask	(1<<0)
#endif
#ifndef LockMask
#define LockMask	(1<<1)
#endif
#ifndef ControlMask
#define ControlMask	(1<<2)
#endif
#ifndef Mod1Mask
#define Mod1Mask	(1<<3)
#endif
#ifndef Mod2Mask
#define Mod2Mask	(1<<4)
#endif
#ifndef Mod3Mask
#define Mod3Mask	(1<<5)
#endif
#ifndef Mod4Mask
#define Mod4Mask	(1<<6)
#endif
#ifndef Mod5Mask
#define Mod5Mask	(1<<7)
#endif
#ifndef KeyRelease
#define KeyRelease	3
#endif
#ifndef KeyReleaseMask
#define KeyReleaseMask	(1L<<1)
#endif
#ifndef MappingNotify
#define MappingNotify	34
#endif
#ifndef MappingModifier
#define MappingModifier	0
#endif
#ifndef MappingKeyboard
#define MappingKeyboard	1
#endif
#ifndef MappingPointer
#define MappingPointer	2
#endif
#ifndef ShiftMapIndex
#define ShiftMapIndex	0
#endif
#ifndef LockMapIndex
#define LockMapIndex	1
#endif
#ifndef ControlMapIndex
#define ControlMapIndex	2
#endif
#ifndef Mod1MapIndex
#define Mod1MapIndex	3
#endif
#ifndef Mod2MapIndex
#define Mod2MapIndex	4
#endif
#ifndef Mod3MapIndex
#define Mod3MapIndex	5
#endif
#ifndef Mod4MapIndex
#define Mod4MapIndex	6
#endif
#ifndef Mod5MapIndex
#define Mod5MapIndex	7
#endif
typedef struct {
 	int max_keypermod;	/* The server's max # of keys per modifier */
 	KeyCode *modifiermap;	/* An 8 by max_keypermod array of modifiers */
} XModifierKeymap;
typedef struct {
	int type;
	unsigned long serial;	/* # of last request processed by server */
	Bool send_event;	/* true if this came from a SendEvent request */
	struct _XDisplay *display;	/* Display the event was read from */
	Window window;		/* unused */
	int request;		/* one of MappingModifier, MappingKeyboard,
				   MappingPointer */
	int first_keycode;	/* first keycode */
	int count;		/* defines range of change w. first_keycode*/
} XMappingEvent;

typedef union {
	int type;
	XAnyEvent xany;
	XKeyEvent xkey;
	XButtonEvent xbutton;
	XMotionEvent xmotion;
	XCrossingEvent xcrossing;
	XFocusChangeEvent xfocus;
	XVisibilityEvent xvisibility;
	XGraphicsExposeEvent xgraphicsexpose;
	XNoExposeEvent xnoexpose;
	XExposeEvent xexpose;
	XPropertyEvent xproperty;
	XSelectionClearEvent xselectionclear;
	XSelectionRequestEvent xselectionrequest;
	XSelectionEvent xselection;
	XDestroyWindowEvent xdestroywindow;
	XUnmapEvent xunmap;
	XMapEvent xmap;
	XConfigureEvent xconfigure;
	XMappingEvent xmapping;
	long pad[24];
} XEvent;


#endif /* _XSHIM_TYPES_H_ */
