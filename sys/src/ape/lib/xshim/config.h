/*
 * config.h for the files imported from libX11 (sys/src/external/x11).  They
 * include it, and they compile with no configuration answers: none of the
 * imported files tests a HAVE_ macro, and XTHREADS comes from X11/XlibConf.h.
 */

/* StrKeysym.c: the vendor keysym database, consulted only for a name the
 * built-in tables do not know.  The file need not exist. */
#define XKEYSYMDB "/sys/lib/X11/XKeysymDB"
