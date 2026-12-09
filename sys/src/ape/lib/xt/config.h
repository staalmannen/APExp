/*
 * Xt's config.h, hand-answered for APE on Plan 9.  The questions are the ones in
 * upstream's config.h.in (sys/src/external/xt/config.h.in); a configure run is
 * not used, as elsewhere in this tree, because its probes would answer for the
 * build host rather than for this platform.
 */

#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define STDC_HEADERS 1

/* no dlopen in APE */
#undef HAVE_DLFCN_H

#define PACKAGE "libXt"
#define PACKAGE_NAME "libXt"
#define PACKAGE_VERSION "1.2.1"
#define PACKAGE_STRING "libXt 1.2.1"
#define PACKAGE_TARNAME "libXt"
#define PACKAGE_BUGREPORT ""
#define PACKAGE_URL ""
#define PACKAGE_VERSION_MAJOR 1
#define PACKAGE_VERSION_MINOR 2
#define PACKAGE_VERSION_PATCHLEVEL 1
#define VERSION "1.2.1"

/* upstream's default: String is const char * */
#define _CONST_X_STRING 1

/* xshim has no XKB extension */
#undef XKB

/* select(), not poll(), in NextEvent.c */
#undef USE_POLL

#undef XT_GEO_TATTLER

/* no session management: xshim has no ICE or SM libraries (Shell.c) */
#define XT_NO_SM 1

/* compiling the library itself (upstream passes this as -D) */
#define LIBXT_COMPILATION 1

/* the paths upstream passes as -D; here under /sys/lib/X11 */
#define appdefaultdir "/sys/lib/X11/app-defaults"
#define ERRORDB "/sys/lib/X11/XtErrorDB"
#define XFILESEARCHPATHDEFAULT "/sys/lib/X11/%L/%T/%N%C%S:/sys/lib/X11/%l/%T/%N%C%S:/sys/lib/X11/%T/%N%C%S:/sys/lib/X11/%L/%T/%N%S:/sys/lib/X11/%l/%T/%N%S:/sys/lib/X11/%T/%N%S"
