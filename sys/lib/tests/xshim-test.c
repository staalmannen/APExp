/*
 * xshim-test.c -- the xshim Xlib subset, checked against its own contract.
 *
 * Run it in a rio window: it opens the one display, so it cannot run from a
 * bare terminal.  Every case prints PASS or FAIL and the program exits with
 * the number of failures.  It never blocks waiting for input, so it cannot
 * hang; the event cases only check what is already queued.
 *
 * The contract each case asserts is the one in the standard headers under
 * sys/include/ape/X11: the root is rio's window, and every other window is a
 * new id in its tree; a drawable that is neither a window nor a pixmap is
 * refused; a zero-size outline draws nothing and succeeds.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/xpm.h>
#include <X11/keysym.h>

static int fails;

static void
check(int ok, char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		fails++;
}

int
main(void)
{
	Display *dpy;
	Display *again;
	GC gc;
	XRectangle r[2];
	XEvent ev;
	Window w;

	dpy = XOpenDisplay(NULL);
	check(dpy != NULL, "XOpenDisplay returns a display");
	if(dpy == NULL)
		exit(1);

	again = XOpenDisplay(NULL);
	check(again == dpy, "a second XOpenDisplay returns the same display");

	check(XDisplayWidth(dpy, 0) > 0 && XDisplayHeight(dpy, 0) > 0,
		"the screen has a positive size");
	check(XDefaultRootWindow(dpy) == 1UL, "the root window id is 1UL");

	w = XCreateSimpleWindow(dpy, XDefaultRootWindow(dpy), 0, 0, 100, 100, 0, 0, 0);
	check(w != None && w != XDefaultRootWindow(dpy), "XCreateSimpleWindow returns a new window, not the root");

	{
		Window child, root, rw, cw;
		int rx, ry, wx, wy, gx, gy;
		unsigned int gw, gh, bw, dep, mask;
		Bool ok;

		child = XCreateSimpleWindow(dpy, w, 5, 6, 20, 10, 0, 0, 0);
		check(child != None && child != w, "a child window is created inside its parent");
		check(XMapWindow(dpy, child), "the child maps");
		check(XGetGeometry(dpy, child, &root, &gx, &gy, &gw, &gh, &bw, &dep)
			&& gx == 5 && gy == 6 && gw == 20 && gh == 10,
			"XGetGeometry reports the child's rectangle relative to its parent");
		check(XMoveResizeWindow(dpy, child, 7, 8, 30, 12), "XMoveResizeWindow succeeds");
		check(XRaiseWindow(dpy, child) && XLowerWindow(dpy, child), "XRaiseWindow and XLowerWindow succeed");
		{
			GC cgc = XCreateGC(dpy, child, 0, NULL);
			check(XFillRectangle(dpy, child, cgc, 0, 0, 5, 5), "drawing into a child succeeds");
			XFreeGC(dpy, cgc);
		}
		ok = XQueryPointer(dpy, w, &rw, &cw, &rx, &ry, &wx, &wy, &mask);
		check(ok == True && rw == XDefaultRootWindow(dpy), "XQueryPointer reports the root");
		check(XDestroyWindow(dpy, child) && !XDestroyWindow(dpy, child),
			"XDestroyWindow removes the child, and a second destroy fails");
		check(!XDestroyWindow(dpy, XDefaultRootWindow(dpy)), "the root cannot be destroyed");
	}
	check(XMapWindow(dpy, w) && XSelectInput(dpy, w, ExposureMask),
		"map and select on the window succeed");

	gc = XCreateGC(dpy, w, 0, NULL);
	check(gc != NULL, "XCreateGC returns a context");
	check(XSetForeground(dpy, gc, 0xFF0000) == Success, "XSetForeground succeeds");
	check(XFillRectangle(dpy, w, gc, 10, 10, 40, 20), "XFillRectangle on the window succeeds");
	check(XDrawRectangle(dpy, w, gc, 0, 0, 30, 30), "XDrawRectangle succeeds");
	check(XDrawRectangle(dpy, w, gc, 5, 5, 0, 0), "a zero-size outline draws nothing and succeeds");
	check(XDrawLine(dpy, w, gc, 0, 0, 50, 50), "XDrawLine succeeds");

	r[0].x = 1; r[0].y = 1; r[0].width = 5; r[0].height = 5;
	r[1].x = 20; r[1].y = 20; r[1].width = 5; r[1].height = 5;
	check(XFillRectangles(dpy, w, gc, r, 2), "XFillRectangles succeeds");

	check(!XFillRectangle(dpy, 99L, gc, 0, 0, 1, 1),
		"a drawable other than the window is refused");

	check(XDrawArc(dpy, w, gc, 10, 10, 60, 40, 0, 360*64), "XDrawArc (a full ellipse) succeeds");
	check(XFillArc(dpy, w, gc, 10, 10, 60, 40, 0, 90*64), "XFillArc (a pie quarter) succeeds");
	check(!XFillArc(dpy, 99L, gc, 0, 0, 1, 1, 0, 64), "XFillArc refuses a non-window drawable");

	{
		XFontStruct *fs = XLoadQueryFont(dpy, "fixed");
		check(fs != NULL && fs->ascent > 0, "XLoadQueryFont gives a font with a positive ascent");
		check(fs != NULL && XTextWidth(fs, "clock", 5) > 0, "XTextWidth of a word is positive");
		check(XDrawString(dpy, w, gc, 10, 50, "12", 2), "XDrawString succeeds");
		if(fs != NULL)
			XFreeFont(dpy, fs);
	}

	/*
	 * The native fonts (xs_xlfd.c): the list is the catalogue of
	 * /lib/font/bit under synthesized XLFD names, `fixed' and `variable'
	 * first; a listed name loads; and `variable' loads even where nothing
	 * matches, being the default font.  A family a given machine lacks is
	 * a probe and not a rule, so only these are asserted.
	 */
	{
		char **names;
		int n;
		XFontStruct *fs;

		names = XListFonts(dpy, "*", 1000, &n);
		check(names != NULL && n >= 2 && strcmp(names[0], "fixed") == 0
			&& strcmp(names[1], "variable") == 0,
			"XListFonts(\"*\") starts with fixed and variable");
		if(names != NULL && n > 2){
			printf("INFO: %d fonts, the first XLFD is %s\n", n, names[2]);
			fs = XLoadQueryFont(dpy, names[2]);
			check(fs != NULL && fs->ascent > 0, "a listed XLFD loads");
			if(fs != NULL)
				XFreeFont(dpy, fs);
		}
		if(names != NULL)
			XFreeFontNames(names);
		fs = XLoadQueryFont(dpy, "variable");
		check(fs != NULL, "variable always loads");
		if(fs != NULL)
			XFreeFont(dpy, fs);
		check(XLoadQueryFont(dpy, "-nosuch-family-medium-r-normal--99-*-*-*-*-*-*-*") == NULL,
			"an XLFD that matches nothing is refused, not substituted");
	}

	/*
	 * The keyboard (xs_key.c).  A Latin-1 capital must look up as ITSELF
	 * with no Shift: its keycode's second column was empty, Xlib's case
	 * rule supplied one, and U+00C3 came back as U+00E3 -- every capital
	 * typed into an Xaw Text widget lost its case.
	 *
	 * And XLookupString's text is LATIN-1, one byte, as Xlib's: it was
	 * UTF-8, which an 8-bit AsciiText counts as two characters.  The
	 * locale's text, UTF-8, is Xutf8LookupString's -- with an IC from the
	 * local input method, which must OPEN (Xaw reported its absence).
	 */
	{
		XKeyEvent k;
		KeySym ks;
		char buf[8];
		int len;
		XIM im;
		XIC ic;
		Status st;

		memset(&k, 0, sizeof k);
		k.type = KeyPress;
		k.display = dpy;
		k.window = w;
		k.keycode = 0xC3;
		len = XLookupString(&k, buf, sizeof buf, &ks, NULL);
		check(ks == XK_Atilde && len == 1 && (unsigned char)buf[0] == 0xC3,
			"keycode 0xC3 is A-tilde, a capital, one Latin-1 byte, with no Shift");
		im = XOpenIM(dpy, NULL, NULL, NULL);
		check(im != NULL, "XOpenIM opens the local input method");
		ic = im != NULL ? XCreateIC(im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
			XNClientWindow, w, NULL) : NULL;
		check(ic != NULL, "XCreateIC gives a context in the Root style");
		if(ic != NULL){
			len = Xutf8LookupString(ic, &k, buf, sizeof buf, &ks, &st);
			check(len == 2 && memcmp(buf, "\xc3\x83", 2) == 0 && st == XLookupBoth,
				"Xutf8LookupString gives A-tilde as UTF-8, with its keysym");
			len = Xutf8LookupString(ic, &k, buf, 1, &ks, &st);
			check(len == 0 && st == XBufferOverflow,
				"a buffer too small for the UTF-8 is XBufferOverflow, not a split character");
			XDestroyIC(ic);
		}
		if(im != NULL)
			XCloseIM(im);
		k.keycode = 'a';
		len = XLookupString(&k, buf, sizeof buf, &ks, NULL);
		check(ks == XK_a && len == 1 && buf[0] == 'a', "keycode 'a' with no Shift is a");
		k.state = ShiftMask;
		len = XLookupString(&k, buf, sizeof buf, &ks, NULL);
		check(ks == XK_A && len == 1 && buf[0] == 'A', "keycode 'a' with Shift is A");
	}

	/*
	 * Borders and the server's half of an exposure.  A window's x,y is its
	 * border's corner, so the inside starts bw further in; mapping it
	 * queues an Expose for the whole inside; destroying a mapped child
	 * exposes the part of the parent it covered.  Every event made here is
	 * drained, so the start-of-input check below still holds.
	 */
	{
		Window b, root;
		int gx, gy, tx, ty;
		unsigned int gw, gh, bw, dep;
		XWindowAttributes wa;
		XWindowChanges wc;
		XEvent e;
		int n, sawb, sawparent;

		b = XCreateSimpleWindow(dpy, w, 10, 20, 30, 15, 3, 0x000000, 0xFFFFFF);
		check(b != None, "B1: a window with a 3-pixel border is created");
		check(XGetGeometry(dpy, b, &root, &gx, &gy, &gw, &gh, &bw, &dep)
			&& gx == 10 && gy == 20 && gw == 30 && gh == 15 && bw == 3,
			"B2: XGetGeometry reports the border width, and x,y as given");
		check(XGetWindowAttributes(dpy, b, &wa) && wa.border_width == 3,
			"B3: XGetWindowAttributes reports it too");
		check(XTranslateCoordinates(dpy, b, w, 0, 0, &tx, &ty, &root)
			&& tx == 13 && ty == 23,
			"B4: the inside's origin is x+bw, y+bw in the parent");
		XSelectInput(dpy, b, ExposureMask);
		XMapWindow(dpy, b);
		n = 0;
		sawb = 0;
		while(XEventsQueued(dpy, QueuedAlready) > 0){
			XNextEvent(dpy, &e);
			if(e.type == Expose && e.xexpose.window == b
			&& e.xexpose.x == 0 && e.xexpose.y == 0
			&& e.xexpose.width == 30 && e.xexpose.height == 15)
				sawb = 1;
			n++;
		}
		check(sawb, "B5: mapping it queues an Expose for its whole inside");
		wc.border_width = 1;
		check(XConfigureWindow(dpy, b, CWBorderWidth, &wc)
			&& XGetGeometry(dpy, b, &root, &gx, &gy, &gw, &gh, &bw, &dep)
			&& bw == 1, "B6: XConfigureWindow changes the border width");
		check(XSetWindowBorder(dpy, b, 0xFF0000), "B7: XSetWindowBorder succeeds");
		while(XEventsQueued(dpy, QueuedAlready) > 0)
			XNextEvent(dpy, &e);
		XDestroyWindow(dpy, b);
		sawparent = 0;
		while(XEventsQueued(dpy, QueuedAlready) > 0){
			XNextEvent(dpy, &e);
			if(e.type == Expose && e.xexpose.window == w
			&& e.xexpose.x == 10 && e.xexpose.y == 20
			&& e.xexpose.width == 32 && e.xexpose.height == 17)
				sawparent = 1;
		}
		check(sawparent, "B8: destroying it exposes what it covered of the parent, border included");
	}

	/*
	 * Cursors: a font cursor's id names its shape, so asking twice gives
	 * the same cursor; defining one on a window and undefining it succeed;
	 * a pixmap cursor is made from depth-1 pixmaps and refused without one.
	 */
	{
		Cursor c1, c2, pc;
		Pixmap src, msk;
		XColor fg, bg;
		static char bits[] = { 0xFF, 0x81, 0x81, 0xFF };

		c1 = XCreateFontCursor(dpy, 152);	/* XC_xterm */
		c2 = XCreateFontCursor(dpy, 152);
		check(c1 != None && c1 == c2, "C1: XCreateFontCursor gives one id per shape");
		check(XCreateFontCursor(dpy, 68) != c1, "C2: another shape is another cursor");
		check(XDefineCursor(dpy, w, c1) && XUndefineCursor(dpy, w),
			"C3: XDefineCursor and XUndefineCursor succeed");
		src = XCreateBitmapFromData(dpy, w, bits, 8, 4);
		msk = XCreateBitmapFromData(dpy, w, bits, 8, 4);
		memset(&fg, 0, sizeof fg);
		memset(&bg, 0, sizeof bg);
		bg.red = bg.green = bg.blue = 0xFFFF;
		pc = XCreatePixmapCursor(dpy, src, msk, &fg, &bg, 0, 0);
		check(pc != None && pc != c1, "C4: XCreatePixmapCursor makes a new cursor");
		check(XRecolorCursor(dpy, pc, &bg, &fg), "C5: XRecolorCursor succeeds");
		check(XCreatePixmapCursor(dpy, 99L, None, &fg, &bg, 0, 0) == None,
			"C6: a pixmap cursor needs a real pixmap");
		XFreeCursor(dpy, pc);
		XFreePixmap(dpy, src);
		XFreePixmap(dpy, msk);
	}

	/*
	 * Fill styles.  Only that each draws is asserted: there is no
	 * XGetImage to read the pixels back, so whether the pattern LOOKS
	 * right is xawdemo's Dim button on 9front.  F5 is the case X defines
	 * specially -- image text ignores the fill style.
	 */
	{
		static char st[] = { 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA };
		Pixmap stip, tile;
		GC fgc;

		stip = XCreateBitmapFromData(dpy, w, st, 8, 8);
		tile = XCreatePixmapFromBitmapData(dpy, w, st, 8, 8, 0x000000, 0xFFFFFF,
			DefaultDepth(dpy, DefaultScreen(dpy)));
		fgc = XCreateGC(dpy, w, 0, NULL);
		XSetForeground(dpy, fgc, 0x0000FF);
		XSetBackground(dpy, fgc, 0xFFFF00);
		XSetTile(dpy, fgc, tile);
		XSetStipple(dpy, fgc, stip);
		XSetTSOrigin(dpy, fgc, 3, 5);
		XSetFillStyle(dpy, fgc, FillTiled);
		check(XFillRectangle(dpy, w, fgc, 2, 2, 20, 20), "F1: a tiled rectangle draws");
		XSetFillStyle(dpy, fgc, FillStippled);
		check(XFillRectangle(dpy, w, fgc, 2, 2, 20, 20)
			&& XDrawLine(dpy, w, fgc, 0, 0, 30, 9)
			&& XFillArc(dpy, w, fgc, 0, 0, 20, 20, 0, 360*64),
			"F2: stippled rectangle, line and arc draw");
		XSetFillStyle(dpy, fgc, FillOpaqueStippled);
		check(XDrawString(dpy, w, fgc, 5, 30, "grey", 4), "F3: opaque-stippled text draws");
		XSetFillStyle(dpy, fgc, FillTiled);
		check(XDrawString(dpy, w, fgc, 5, 30, "grey", 4), "F4: tiled text draws, which is Xaw's insensitive Label");
		check(XDrawImageString(dpy, w, fgc, 5, 30, "grey", 4), "F5: image text draws, solid whatever the style");
		XSetTile(dpy, fgc, None);
		check(XFillRectangle(dpy, w, fgc, 2, 2, 4, 4), "F6: FillTiled with no tile draws solid rather than failing");
		XFreeGC(dpy, fgc);
		XFreePixmap(dpy, tile);
		XFreePixmap(dpy, stip);
	}

	/*
	 * I and K: XGetImage reads back what was drawn, so drawing can be
	 * checked by its pixels.  K is clipping: a window's drawing stops at
	 * its children and at siblings stacked above it, as ClipByChildren
	 * says, and goes through them under IncludeInferiors.
	 */
	{
		Window par, kid, low, high;
		GC kg;
		XImage *im, *pi;
		Pixmap pm, bm;
		XRectangle cr;
		unsigned long got;

		par = XCreateSimpleWindow(dpy, XDefaultRootWindow(dpy), 0, 0, 60, 60, 0, 0, 0xFFFFFF);
		kid = XCreateSimpleWindow(dpy, par, 10, 10, 20, 20, 0, 0, 0x00FF00);
		XMapWindow(dpy, kid);
		XMapRaised(dpy, par);
		kg = XCreateGC(dpy, par, 0, NULL);

		XSetForeground(dpy, kg, 0xFF0000);
		XFillRectangle(dpy, par, kg, 0, 0, 60, 60);
		im = XGetImage(dpy, par, 0, 0, 60, 60, AllPlanes, ZPixmap);
		check(im != NULL && im->width == 60 && im->depth == 24,
			"I1: XGetImage of a window gives a 60x60 depth-24 image");
		check(im != NULL && (XGetPixel(im, 5, 5) & 0xFFFFFF) == 0xFF0000,
			"I2: and the pixel drawn there");
		got = im != NULL ? XGetPixel(im, 15, 15) & 0xFFFFFF : 0;
		check(got == 0x00FF00, "K1: a fill on the parent leaves its child alone");
		if(got != 0x00FF00)
			printf("	the child's pixel reads %06lx\n", got);
		if(im != NULL)
			XDestroyImage(im);

		XSetSubwindowMode(dpy, kg, IncludeInferiors);
		XSetForeground(dpy, kg, 0x0000FF);
		XFillRectangle(dpy, par, kg, 0, 0, 60, 60);
		XSetSubwindowMode(dpy, kg, ClipByChildren);
		im = XGetImage(dpy, par, 15, 15, 1, 1, AllPlanes, ZPixmap);
		check(im != NULL && (XGetPixel(im, 0, 0) & 0xFFFFFF) == 0x0000FF,
			"K2: IncludeInferiors draws through the child");
		if(im != NULL)
			XDestroyImage(im);

		XClearWindow(dpy, kid);
		XClearWindow(dpy, par);
		im = XGetImage(dpy, par, 0, 0, 60, 60, AllPlanes, ZPixmap);
		check(im != NULL && (XGetPixel(im, 5, 5) & 0xFFFFFF) == 0xFFFFFF
			&& (XGetPixel(im, 15, 15) & 0xFFFFFF) == 0x00FF00,
			"K3: clearing the parent repaints its own background and not the child");
		if(im != NULL)
			XDestroyImage(im);

		low = XCreateSimpleWindow(dpy, par, 35, 35, 20, 20, 0, 0, 0xFFFF00);
		high = XCreateSimpleWindow(dpy, par, 45, 45, 10, 10, 0, 0, 0xFF00FF);
		XMapWindow(dpy, low);
		XMapWindow(dpy, high);
		XSetForeground(dpy, kg, 0x000000);
		XFillRectangle(dpy, low, kg, 0, 0, 20, 20);
		im = XGetImage(dpy, par, 0, 0, 60, 60, AllPlanes, ZPixmap);
		check(im != NULL && (XGetPixel(im, 37, 37) & 0xFFFFFF) == 0x000000
			&& (XGetPixel(im, 50, 50) & 0xFFFFFF) == 0xFF00FF,
			"K4: a lower sibling's drawing stops at the sibling above it");
		if(im != NULL)
			XDestroyImage(im);

		cr.x = 2; cr.y = 2; cr.width = 3; cr.height = 3;
		XSetClipRectangles(dpy, kg, 0, 0, &cr, 1, Unsorted);
		XSetForeground(dpy, kg, 0x123456);
		XFillRectangle(dpy, par, kg, 0, 0, 10, 10);
		XSetClipMask(dpy, kg, None);
		im = XGetImage(dpy, par, 0, 0, 10, 10, AllPlanes, ZPixmap);
		check(im != NULL && (XGetPixel(im, 3, 3) & 0xFFFFFF) == 0x123456
			&& (XGetPixel(im, 1, 1) & 0xFFFFFF) == 0xFFFFFF
			&& (XGetPixel(im, 6, 6) & 0xFFFFFF) == 0xFFFFFF,
			"K5: the GC's clip rectangles limit a fill");
		if(im != NULL)
			XDestroyImage(im);

		/* XPutImage to a pixmap, read back */
		pm = XCreatePixmap(dpy, par, 4, 4, 24);
		im = XGetImage(dpy, par, 0, 0, 4, 4, AllPlanes, ZPixmap);
		if(im != NULL){
			XPutPixel(im, 1, 2, 0xABCDEF);
			XPutImage(dpy, pm, kg, im, 0, 0, 0, 0, 4, 4);
			pi = XGetImage(dpy, pm, 0, 0, 4, 4, AllPlanes, ZPixmap);
			check(pi != NULL && (XGetPixel(pi, 1, 2) & 0xFFFFFF) == 0xABCDEF
				&& (XGetPixel(pi, 0, 0) & 0xFFFFFF) == (XGetPixel(im, 0, 0) & 0xFFFFFF),
				"I3: XPutImage to a pixmap reads back the same pixels");
			if(pi != NULL)
				XDestroyImage(pi);
			XDestroyImage(im);
		}else
			check(0, "I3: XPutImage to a pixmap reads back the same pixels");
		XFreePixmap(dpy, pm);

		/* a bitmap: XYBitmap drawn in the GC's colours, and read as bits */
		{
			static char bits[] = { 0x05 };	/* LSB first: 1,0,1,0 */
			bm = XCreateBitmapFromData(dpy, par, bits, 4, 1);
			im = XGetImage(dpy, bm, 0, 0, 4, 1, 1, XYPixmap);
			check(im != NULL && im->depth == 1 && XGetPixel(im, 0, 0) == 1
				&& XGetPixel(im, 1, 0) == 0 && XGetPixel(im, 2, 0) == 1,
				"I4: a bitmap reads back as its bits");
			if(im != NULL){
				XSetForeground(dpy, kg, 0x00FFFF);
				XSetBackground(dpy, kg, 0x800000);
				XPutImage(dpy, par, kg, im, 0, 0, 20, 40, 4, 1);
				XDestroyImage(im);
				im = XGetImage(dpy, par, 20, 40, 4, 1, AllPlanes, ZPixmap);
				check(im != NULL && (XGetPixel(im, 0, 0) & 0xFFFFFF) == 0x00FFFF
					&& (XGetPixel(im, 1, 0) & 0xFFFFFF) == 0x800000,
					"I5: a depth-1 image is put in the GC's foreground and background");
				if(im != NULL)
					XDestroyImage(im);
			}
			XFreePixmap(dpy, bm);
		}
		check(XGetImage(dpy, par, 50, 50, 20, 20, AllPlanes, ZPixmap) == NULL,
			"I6: a rectangle outside the window is refused");

		/* the fill styles, measured: a 2x1 stipple of 1,0 */
		{
			static char st[] = { 0x01 };
			Pixmap sp;

			sp = XCreateBitmapFromData(dpy, par, st, 2, 1);
			XClearWindow(dpy, par);
			XSetForeground(dpy, kg, 0xFF0000);
			XSetBackground(dpy, kg, 0x0000FF);
			XSetStipple(dpy, kg, sp);
			XSetTSOrigin(dpy, kg, 0, 0);
			XSetFillStyle(dpy, kg, FillStippled);
			XFillRectangle(dpy, par, kg, 0, 0, 4, 1);
			XSetFillStyle(dpy, kg, FillOpaqueStippled);
			XFillRectangle(dpy, par, kg, 0, 1, 4, 1);
			XSetFillStyle(dpy, kg, FillSolid);
			im = XGetImage(dpy, par, 0, 0, 4, 2, AllPlanes, ZPixmap);
			check(im != NULL && (XGetPixel(im, 0, 0) & 0xFFFFFF) == 0xFF0000
				&& (XGetPixel(im, 1, 0) & 0xFFFFFF) == 0xFFFFFF
				&& (XGetPixel(im, 2, 0) & 0xFFFFFF) == 0xFF0000,
				"I7: FillStippled is the foreground where the stipple is 1 and untouched where 0");
			check(im != NULL && (XGetPixel(im, 0, 1) & 0xFFFFFF) == 0xFF0000
				&& (XGetPixel(im, 1, 1) & 0xFFFFFF) == 0x0000FF,
				"I8: FillOpaqueStippled puts the background where it is 0");
			if(im != NULL){
				if(!((XGetPixel(im, 1, 0) & 0xFFFFFF) == 0xFFFFFF))
					printf("	row 0 reads %06lx %06lx\n", XGetPixel(im, 0, 0) & 0xFFFFFF,
						XGetPixel(im, 1, 0) & 0xFFFFFF);
				XDestroyImage(im);
			}
			XFreePixmap(dpy, sp);
		}

		XFreeGC(dpy, kg);
		XDestroyWindow(dpy, par);
		while(XPending(dpy) > 0)
			XNextEvent(dpy, &ev);
	}

	/*
	 * P: the XPM reader.  There is no XGetImage, so the pixels are checked
	 * through what the reader allocated (XpmReturnPixels) against
	 * XAllocColor of the same colours, which on TrueColor is the colour.
	 */
	{
		static char *icon[] = {
			"4 3 3 1 1 2",
			"  c None",
			"r c red",
			"b c #0000FF",
			" rr ",
			"rbbr",
			" rr ",
		};
		static char pf[] = "/tmp/xshim-test.xpm";
		XpmAttributes xa;
		Pixmap pm, mk;
		XColor red, blue;
		FILE *f;
		int r2, okpix;
		unsigned int i;

		red.red = 0xFFFF; red.green = red.blue = 0;
		blue.red = blue.green = 0; blue.blue = 0xFFFF;
		XAllocColor(dpy, XDefaultColormap(dpy, 0), &red);
		XAllocColor(dpy, XDefaultColormap(dpy, 0), &blue);

		memset(&xa, 0, sizeof xa);
		xa.valuemask = XpmReturnPixels;
		r2 = XpmCreatePixmapFromData(dpy, w, icon, &pm, &mk, &xa);
		check(r2 == XpmSuccess && pm != None,
			"P1: XpmCreatePixmapFromData reads an XPM array");
		check(xa.width == 4 && xa.height == 3 && (xa.valuemask & XpmSize),
			"P2: the size comes back in the attributes");
		check((xa.valuemask & XpmHotspot) && xa.x_hotspot == 1 && xa.y_hotspot == 2,
			"P3: and the hot spot from the header's fifth and sixth numbers");
		check(mk != None, "P4: a None colour gives a mask");
		okpix = xa.npixels == 2;
		for(i = 0; okpix && i < xa.npixels; i++)
			okpix = xa.pixels[i] == (i == 0 ? red.pixel : blue.pixel);
		check(okpix, "P5: XpmReturnPixels gives the two real colours, None left out");
		XpmFreeAttributes(&xa);
		check(xa.pixels == NULL, "P6: XpmFreeAttributes frees them");
		if(pm != None)
			XFreePixmap(dpy, pm);
		if(mk != None)
			XFreePixmap(dpy, mk);

		/* a file, with comments and a several-word colour name */
		f = fopen(pf, "w");
		fputs("/* XPM */\n/* a comment with \"quotes\" in it */\n"
			"static char *x[] = {\n\"2 2 2 2\",\n"
			"\"aa c dark slate grey\",\n\"bb s fg c #123456 m black\",\n"
			"// another\n\"aabb\",\n\"bbaa\"};\n", f);
		fclose(f);
		memset(&xa, 0, sizeof xa);
		r2 = XpmReadFileToPixmap(dpy, w, pf, &pm, &mk, &xa);
		check(r2 == XpmSuccess && pm != None && mk == None && xa.width == 2,
			"P7: XpmReadFileToPixmap reads a file; no None, no mask");
		if(pm != None)
			XFreePixmap(dpy, pm);

		/* the colour symbol overrides the file's colour */
		{
			XpmColorSymbol sym;

			sym.name = "fg";
			sym.value = NULL;
			sym.pixel = 0x424242;
			memset(&xa, 0, sizeof xa);
			xa.valuemask = XpmColorSymbols | XpmReturnPixels;
			xa.colorsymbols = &sym;
			xa.numsymbols = 1;
			r2 = XpmReadFileToPixmap(dpy, w, pf, &pm, NULL, &xa);
			check(r2 == XpmSuccess && xa.npixels == 2 && xa.pixels[1] == 0x424242,
				"P8: XpmColorSymbols replaces a symbolic colour's pixel");
			XpmFreeAttributes(&xa);
			if(pm != None)
				XFreePixmap(dpy, pm);
		}

		f = fopen(pf, "w");
		fputs("! XPM2\n1 1 1 1\nx c nosuchcolour m white\nx\n", f);
		fclose(f);
		r2 = XpmReadFileToPixmap(dpy, w, pf, &pm, NULL, NULL);
		check(r2 == XpmColorError && pm != None,
			"P9: XPM2 reads, and a fallback colour is XpmColorError, not failure");
		if(pm != None)
			XFreePixmap(dpy, pm);

		f = fopen(pf, "w");
		fputs("/* XPM */\n\"2 2 1 1\",\n\"x c red\",\n\"xx\",\n\"x\"\n", f);
		fclose(f);
		check(XpmReadFileToPixmap(dpy, w, pf, &pm, NULL, NULL) == XpmFileInvalid
			&& pm == None, "P10: a short row is XpmFileInvalid");
		f = fopen(pf, "w");
		fputs("/* XPM */\n\"1 1 1 1\",\n\"x c nosuchcolour\",\n\"x\"\n", f);
		fclose(f);
		check(XpmReadFileToPixmap(dpy, w, pf, &pm, NULL, NULL) == XpmColorFailed,
			"P11: a colour nothing can parse is XpmColorFailed");
		remove(pf);
		check(XpmReadFileToPixmap(dpy, w, pf, &pm, NULL, NULL) == XpmOpenFailed,
			"P12: a missing file is XpmOpenFailed");
	}

	/*
	 * S: PRIMARY and CLIPBOARD are rio's snarf buffer.  xs_snarffile is
	 * pointed at a scratch file so the test leaves the real one alone;
	 * every event a case causes is already queued when it returns.
	 */
	{
		extern char *xs_snarffile;
		static char sf[] = "/tmp/xshim-test-snarf";
		Atom utf8, targets, prop, type, *al;
		int fmt, got;
		unsigned long n, after;
		unsigned char *data;
		FILE *f;
		char buf[64];
		Window req;
		Atom rprop;
		unsigned long before;

		xs_snarffile = sf;
		utf8 = XInternAtom(dpy, "UTF8_STRING", False);
		targets = XInternAtom(dpy, "TARGETS", False);
		prop = XInternAtom(dpy, "XSHIM_TEST", False);

		f = fopen(sf, "w");
		fputs("h\xc3\xa9llo\xe2\x86\x92", f);	/* héllo→ */
		fclose(f);
		XConvertSelection(dpy, XA_PRIMARY, utf8, prop, w, CurrentTime);
		got = XCheckTypedWindowEvent(dpy, w, SelectionNotify, &ev);
		check(got && ev.xselection.property == prop,
			"S1: with no owner, PRIMARY is converted from the snarf buffer");
		data = NULL;
		XGetWindowProperty(dpy, w, prop, 0, 64, True, AnyPropertyType, &type, &fmt,
			&n, &after, &data);
		check(type == utf8 && fmt == 8 && n == 9 && data != NULL
			&& memcmp(data, "h\xc3\xa9llo\xe2\x86\x92", 9) == 0,
			"S2: UTF8_STRING is the snarf buffer's bytes");
		XFree(data);

		XConvertSelection(dpy, XA_PRIMARY, XA_STRING, prop, w, CurrentTime);
		XCheckTypedWindowEvent(dpy, w, SelectionNotify, &ev);
		data = NULL;
		XGetWindowProperty(dpy, w, prop, 0, 64, True, AnyPropertyType, &type, &fmt,
			&n, &after, &data);
		check(type == XA_STRING && n == 6 && data != NULL
			&& memcmp(data, "h\xe9llo?", 6) == 0,
			"S3: STRING is Latin-1, with ? for a rune above 0xFF");
		XFree(data);

		XConvertSelection(dpy, XA_PRIMARY, targets, prop, w, CurrentTime);
		XCheckTypedWindowEvent(dpy, w, SelectionNotify, &ev);
		data = NULL;
		XGetWindowProperty(dpy, w, prop, 0, 64, True, AnyPropertyType, &type, &fmt,
			&n, &after, &data);
		al = (Atom*)data;
		check(type == XA_ATOM && fmt == 32 && n == 5 && al != NULL
			&& al[0] == targets && al[1] == utf8,
			"S4: TARGETS lists what the snarf buffer converts to");
		XFree(data);

		XConvertSelection(dpy, XA_PRIMARY, XA_INTEGER, prop, w, CurrentTime);
		got = XCheckTypedWindowEvent(dpy, w, SelectionNotify, &ev);
		check(got && ev.xselection.property == None,
			"S5: a target the snarf buffer cannot be is refused with None");

		/* copy: taking PRIMARY asks the new owner for it.  Xt notes
		 * XNextRequest first and drops a SelectionClear older than it */
		before = XNextRequest(dpy);
		XSetSelectionOwner(dpy, XA_PRIMARY, w, CurrentTime);
		got = XCheckTypedWindowEvent(dpy, w, SelectionRequest, &ev);
		check(got && ev.xselectionrequest.target == utf8
			&& ev.xselectionrequest.requestor != w,
			"S6: taking PRIMARY sends the owner a SelectionRequest for UTF8_STRING");
		if(got){
			req = ev.xselectionrequest.requestor;
			rprop = ev.xselectionrequest.property;
			XChangeProperty(dpy, req, rprop, utf8, 8,
				PropModeReplace, (unsigned char*)"copied", 6);
			memset(&ev.xselection, 0, sizeof ev.xselection);
			ev.xselection.type = SelectionNotify;
			ev.xselection.requestor = req;
			ev.xselection.selection = XA_PRIMARY;
			ev.xselection.target = utf8;
			ev.xselection.property = rprop;
			XSendEvent(dpy, req, False, 0, &ev);
		}
		memset(buf, 0, sizeof buf);
		if((f = fopen(sf, "r")) != NULL){
			fread(buf, 1, sizeof buf - 1, f);
			fclose(f);
		}
		check(strcmp(buf, "copied") == 0, "S7: the owner's answer is written to the snarf buffer, whole");
		check(!XCheckTypedEvent(dpy, SelectionNotify, &ev),
			"S8: the answer to xshim's own request is not queued for the program");
		check(XGetSelectionOwner(dpy, XA_PRIMARY) == w,
			"S9: the owner keeps PRIMARY while the snarf buffer holds its text");

		/* an outside snarf takes it away */
		f = fopen(sf, "w");
		fputs("outside", f);
		fclose(f);
		check(XGetSelectionOwner(dpy, XA_PRIMARY) == None,
			"S10: after a snarf from outside, nothing in the process owns PRIMARY");
		got = XCheckTypedWindowEvent(dpy, w, SelectionClear, &ev);
		check(got && ev.xselectionclear.serial >= before,
			"S11: and the old owner gets a SelectionClear, with a serial Xt will not drop");
		remove(sf);
		xs_snarffile = "/dev/snarf";
	}

	/*
	 * M: what Motif found.  Each case fails against the xshim before it:
	 * M1/M2 closed the display on the first XCloseDisplay (Motif's DragBS.c
	 * opens and closes a second connection), M3 reported x_root in SCREEN
	 * coordinates, M4-M6 had no masked-event calls, M7 no XKeysymToKeycode,
	 * and M8 stamped every event with time 0, which Motif's
	 * _XmIsEventUnique reads as a duplicate of the last.
	 */
	{
		Display *third;
		Window mw, rw, cw;
		int rx, ry, wx, wy;
		unsigned int mask;
		XEvent e, got;
		Time t1, t2;
		KeyCode kc;

		third = XOpenDisplay(NULL);
		check(third == dpy && XCloseDisplay(third), "M1: a third XOpenDisplay is the same display, and closes");
		mw = XCreateSimpleWindow(dpy, XDefaultRootWindow(dpy), 10, 20, 30, 30, 0, 0, 0);
		memset(&e, 0, sizeof e);
		e.xclient.type = ClientMessage;
		e.xclient.format = 32;
		XSendEvent(dpy, mw, False, 0, &e);
		memset(&got, 0, sizeof got);
		check(XCheckTypedWindowEvent(dpy, mw, ClientMessage, &got) && got.xany.display == dpy,
			"M2: after closing one of several opens, events still carry the display");

		XQueryPointer(dpy, mw, &rw, &cw, &rx, &ry, &wx, &wy, &mask);
		check(rx - wx == 10 && ry - wy == 20,
			"M3: XQueryPointer's root coordinates are relative to the root window, not the screen");

		memset(&e, 0, sizeof e);
		e.xkey.type = KeyPress;
		e.xkey.display = dpy;
		e.xkey.window = mw;
		XPutBackEvent(dpy, &e);
		check(!XCheckMaskEvent(dpy, ButtonPressMask, &got), "M4: XCheckMaskEvent passes over an event of another mask");
		check(XCheckWindowEvent(dpy, mw, KeyPressMask, &got) && got.type == KeyPress && got.xkey.window == mw,
			"M5: XCheckWindowEvent takes the KeyPress for its window and mask");
		e.xclient.type = ClientMessage;
		e.xclient.window = mw;
		XPutBackEvent(dpy, &e);
		check(!XCheckMaskEvent(dpy, ~0L, &got) && XCheckTypedEvent(dpy, ClientMessage, &got),
			"M6: a ClientMessage has no mask, so no mask selects it, and it stays queued");

		kc = XKeysymToKeycode(dpy, XK_a);
		check(kc != 0 && XKeycodeToKeysym(dpy, kc, 0) == XK_a && XKeysymToKeycode(dpy, 0x12345678) == 0,
			"M7: XKeysymToKeycode finds a keysym's code, and answers 0 for one it has not got");

		XSelectInput(dpy, mw, PropertyChangeMask);
		XChangeProperty(dpy, mw, XA_WM_NAME, XA_STRING, 8, PropModeReplace, (unsigned char*)"a", 1);
		t1 = XCheckTypedWindowEvent(dpy, mw, PropertyNotify, &got) ? got.xproperty.time : 0;
		XChangeProperty(dpy, mw, XA_WM_NAME, XA_STRING, 8, PropModeReplace, (unsigned char*)"b", 1);
		t2 = XCheckTypedWindowEvent(dpy, mw, PropertyNotify, &got) ? got.xproperty.time : 0;
		check(t1 != 0 && t2 >= t1, "M8: events carry a real, non-decreasing server time");
		XDestroyWindow(dpy, mw);
	}

	check(XFlush(dpy) && XSync(dpy, False), "XFlush and XSync succeed");

	/* nothing has been typed or moved yet, so nothing should be queued;
	 * a nonzero count here only means the mouse moved, so it is reported */
	if(XPending(dpy) != 0)
		printf("INFO: events were already queued (mouse moved?)\n");
	else
		check(1, "no events are queued at start");

	check(XFreeGC(dpy, gc) == Success, "XFreeGC succeeds");
	check(XCloseDisplay(dpy), "XCloseDisplay succeeds");

	(void)ev;
	printf("%d failure(s)\n", fails);
	return fails != 0;
}
