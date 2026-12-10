/*
 * Motif 2.3.8's config.h, hand-answered for APE on Plan 9 from upstream's
 * config.h.in (sys/src/external/motif/include/config.h.in), as Xt's and
 * Xaw's are.  Off: Xft/fontconfig/freetype, Xrender, the Xp print
 * extension, JPEG and PNG icons, editres, message catalogs and Xthreads.
 */

#define STDC_HEADERS 1
#define HAVE_DIRENT_H 1
#define HAVE_FCNTL_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_LIMITS_H 1
#define HAVE_MEMORY_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_FILE_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_WAIT_H 1
#define HAVE_UNISTD_H 1
#define HAVE_WCHAR_H 1
#define HAVE_WCTYPE_H 1
#define TIME_WITH_SYS_TIME 1

#define HAVE_FORK 1
#define HAVE_WORKING_FORK 1
#define vfork fork
#define HAVE_GETCWD 1
#define HAVE_GETTIMEOFDAY 1
#define HAVE_MEMMOVE 1
#define HAVE_MKDIR 1
#define HAVE_PUTENV 1
#define HAVE_REGCOMP 1
#define HAVE_SELECT 1
#define HAVE_STRCASECMP 1
#define HAVE_STRCOLL 1
#define HAVE_STRCSPN 1
#define HAVE_STRDUP 1
#define HAVE_STRERROR 1
#define HAVE_STRFTIME 1
#define HAVE_STRSTR 1
#define HAVE_STRTOD 1
#define HAVE_STRTOL 1
#define HAVE_UNAME 1
#define HAVE_VPRINTF 1
#define HAVE_WCSCAT 1
#define HAVE_WCSCHR 1
#define HAVE_WCSCPY 1
#define HAVE_WCSLEN 1
#define HAVE_WCSNCAT 1
#define HAVE_WCSNCPY 1
#define HAS_WIDECHAR_FUNCTIONS 1

#define NO_MESSAGE_CATALOG 1
#define RETSIGTYPE void
#define SETPGRP_VOID 1
#define UTF8_SUPPORTED 1

#undef HAVE_ALLOCA
#undef HAVE_ALLOCA_H
#undef HAVE_DLFCN_H
#undef HAVE_MALLOC_H
#undef HAVE_SYS_MALLOC_H
#undef HAVE_VFORK
#undef HAVE_VFORK_H
#undef HAVE_WORKING_VFORK
#undef HAVE_LIBXMU
#undef HAVE_LIBXP
#undef HAVE_X11_EXTENSIONS_PRINT_H
#undef HAVE_X11_EXTENSIONS_XRENDER_H
#undef HAVE_X11_XMU_EDITRES_H
#undef HAVE_XRENDER
#undef HAVE_FONTCONFIG
#undef HAVE_FREETYPE
#undef USE_XFT
#undef HAVE_JPEGLIB_H
#undef HAVE_PNG_H
#undef JPEG_SUPPORTED
#undef PNG_SUPPORTED
#undef PRINTING_SUPPORTED
#undef XTHREADS
#undef XUSE_MTSAFE_API
#undef USE_XMTHEMES

#define PACKAGE_NAME "motif"
#define PACKAGE_TARNAME "motif"
#define PACKAGE_VERSION "2.3.8"
#define PACKAGE_STRING "motif 2.3.8"
#define PACKAGE_BUGREPORT ""
#define PACKAGE_URL ""
#define VERSION "2.3.8"
#define LIBDIR "/sys/lib/X11"
#define INCDIR "/sys/include/ape/X11"
#define XMBINDDIR_FALLBACK "/sys/lib/X11/bindings"
