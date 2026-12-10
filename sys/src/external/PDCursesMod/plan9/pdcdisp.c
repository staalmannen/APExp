#include <curspriv.h>
#include "pdcplan9.h"

/* APExp: the ACS table is PDCursesMod's own, from common/acs_defs.h,
 * so it agrees with the letters curses.h codes ACS_* as.  This file
 * used to carry a copy of the OLD PDCurses table (VT100 letters: 'l'
 * for the upper-left corner, 'q' for a horizontal line), while
 * curses.h codes ACS_ULCORNER as 'X', ACS_HLINE as '_' and ACS_VLINE
 * as '`' -- so every box came out as the letters X W Y V, a row of
 * underscores, and DIAMONDS for its sides, which is what NetHack's
 * window borders showed.  Unicode code points, since libdraw draws
 * Runes; the default fixed/unicode.9x15 font has the box-drawing block. */
#define USE_UNICODE_ACS_CHARS 1
#include "acs_defs.h"

void PDC_gotoyx(int y, int x)
{
	chtype *ch;

	PDC_LOG(("PDC_gotoyx() - called: y %d x %d\n", y, x));
	p9setcur(SP->cursrow, SP->curscol, y, x, SP->visibility);
}


void PDC_transform_line(int y, int x, int len, const chtype * srcp)
{
	int i;

	PDC_LOG(("PDC_transform_line() - called: line %d\n", lineno));
	for (i = 0; i < len; i++)
	{
		p9putc(y, x + i, srcp[i]);
	}
}

void PDC_doupdate(void)
{
    p9napms(1);
}


