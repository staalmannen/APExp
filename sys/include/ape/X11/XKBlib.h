/*
 * XKBlib.h -- the two XKB calls xshim answers, for Tk's unix backend.
 *
 * xshim has no XKB extension.  XkbOpenDisplay opens the display and reports
 * success, and XkbKeycodeToKeysym reads xshim's own keymap with the level as
 * the column, which is what libX11 does when the server's map has one group.
 * Nothing else of XKB is declared, so a program that needs more fails to
 * compile rather than linking against a stub.  Xt keeps XKB off
 * (lib/xt/config.h), so it never includes this.
 */
#ifndef _X11_XKBLIB_H_
#define _X11_XKBLIB_H_

#include <X11/Xlib.h>

#define XkbMajorVersion		1
#define XkbMinorVersion		0

#define XkbOD_Success		0
#define XkbOD_BadLibraryVersion	1
#define XkbOD_ConnectionRefused	2
#define XkbOD_NonXkbServer	3
#define XkbOD_BadServerVersion	4

_XFUNCPROTOBEGIN

extern Display *XkbOpenDisplay(char *, int *, int *, int *, int *, int *);
extern KeySym XkbKeycodeToKeysym(Display *,
#if NeedWidePrototypes
	unsigned int,
#else
	KeyCode,
#endif
	int, int);

_XFUNCPROTOEND

#endif
