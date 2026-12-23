/*
 * libXaw's config.h, hand-answered for APE on Plan 9 from upstream's
 * config.h.in (sys/src/external/xaw/config.h.in), as Xt's is.
 */

#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGS_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_WCHAR_H 1
#define HAVE_WCTYPE_H 1
#define HAVE_ISWALNUM 1
#define HAVE_GETPAGESIZE 1
#define STDC_HEADERS 1

#undef HAVE_DLFCN_H
#undef HAVE_MALLOC_H
#undef HAVE_MALLOC_USABLE_SIZE
#undef HAVE_WIDEC_H
#undef HAVE_LIBWS2_32

#define PACKAGE "libXaw"
#define PACKAGE_NAME "libXaw"
#define PACKAGE_VERSION "1.0.16"
#define PACKAGE_STRING "libXaw 1.0.16"
#define PACKAGE_TARNAME "libXaw"
#define PACKAGE_BUGREPORT ""
#define PACKAGE_URL ""
#define PACKAGE_VERSION_MAJOR 1
#define PACKAGE_VERSION_MINOR 0
#define PACKAGE_VERSION_PATCHLEVEL 16
#define VERSION "1.0.16"

/* upstream's default: String is const char * */
#define _CONST_X_STRING 1

/* Xaw7, the version every current Xaw client expects (src/Makefile.am) */
#define XAW7 1
#define PROJECT_ROOT "/sys/lib/X11"
