#ifndef _PLAN9_SOURCE
  This header file is an extension to ANSI/POSIX
#endif

#ifndef	__CURSOR_H_
#define	__CURSOR_H_
/*
 * 9front's <cursor.h>, copied and not included: its #pragma lib names the
 * native libdraw.a, which every graphical program then opened as well, and
 * which a machine need not have for the architecture it compiles for.
 */
struct	Cursor
{
	Point	offset;
	uchar	clr[2*16];
	uchar	set[2*16];
};

#endif

