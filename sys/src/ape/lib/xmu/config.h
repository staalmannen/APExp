/*
 * libXmu's config.h, hand-answered for APE on Plan 9 from upstream's
 * config.h.in (sys/src/external/xmu/config.h.in), as Xt's is.
 */

#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_SOCKLEN_T 1
#define STDC_HEADERS 1

/* no dlopen in APE */
#undef HAVE_DLFCN_H

/*
 * No transport questions: xshim has no X connection, so the connection-type
 * macros GetHost.c and CvtStdSel.c test are all left unset.
 */
#undef TCPCONN
#undef UNIXCONN
#undef LOCALCONN
#undef IPv6
#undef BSD44SOCKETS

#define PACKAGE "libXmu"
#define PACKAGE_NAME "libXmu"
#define PACKAGE_VERSION "1.1.3"
#define PACKAGE_STRING "libXmu 1.1.3"
#define PACKAGE_TARNAME "libXmu"
#define PACKAGE_BUGREPORT ""
#define PACKAGE_URL ""
#define PACKAGE_VERSION_MAJOR 1
#define PACKAGE_VERSION_MINOR 1
#define PACKAGE_VERSION_PATCHLEVEL 3
#define VERSION "1.1.3"

/* upstream passes this as -D (src/Makefile.am) */
#define BITMAPDIR "/sys/lib/X11/bitmaps"
