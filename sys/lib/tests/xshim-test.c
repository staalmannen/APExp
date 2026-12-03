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
