/*
 * APExp: the XINERAMA extension's client interface, written for xshim
 * rather than imported (libXinerama's Xinerama.h).  The names, the
 * structure and its member order are the library's.
 *
 * xshim has one screen and it is the rio window, so the extension is
 * ABSENT: XineramaIsActive and XineramaQueryExtension answer False, and
 * XineramaQueryScreens answers NULL with a count of 0, which is what
 * libXinerama itself returns when the server has no Xinerama.  Every
 * client asks XineramaIsActive first and falls back to the Screen's own
 * size (xfile's get_screen_size does exactly that).
 */
#ifndef _APEXP_XINERAMA_H_
#define _APEXP_XINERAMA_H_

#include <X11/Xlib.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	int	screen_number;
	short	x_org;
	short	y_org;
	short	width;
	short	height;
} XineramaScreenInfo;

Bool	XineramaQueryExtension(Display *dpy, int *event_base, int *error_base);
Status	XineramaQueryVersion(Display *dpy, int *major_versionp, int *minor_versionp);
Bool	XineramaIsActive(Display *dpy);
XineramaScreenInfo *XineramaQueryScreens(Display *dpy, int *number);

#ifdef __cplusplus
}
#endif

#endif
