#define _LOCK_EXTENSION
#define _QLOCK_EXTENSION
#define _PLAN9_SOURCE
#define _RESEARCH_SOURCE
#include <sys/types.h>
#include <lock.h>
#include <qlock.h>
#include <lib9.h>
#include <stdlib.h>
#include <string.h>
#include <bsd.h>
#include <unistd.h>
#include <fcntl.h>
#include <assert.h>
#include <utf.h>
#include <fmt.h>
#include <signal.h>
#include <select.h>
#include <sys/time.h>

#define border curborder
#include <curspriv.h>
#undef border       /* conflicts with draw.h */
#include <draw.h>
#include <event.h>
#include <keyboard.h>
#include "pdcplan9.h"

/*
 * APExp: the window follows rio -- black ink on white paper -- instead
 * of a black console.  Curses has a mechanism for exactly this, the
 * terminal's "original" colours: PDC_scr_open (pdcscrn.c) reports Cink
 * and Cpaper as orig_fore/orig_back, so pair 0 of a program that never
 * calls start_color(), and every -1 colour of a program that calls
 * use_default_colors() (NetHack does), lands on them.  A program that
 * asks for COLOR_WHITE on COLOR_BLACK still gets exactly that, as under
 * ncurses.  They sit above COLORS (16), so init_pair() cannot name them.
 *
 * The 16-colour palette was chosen for black, so on paper a foreground
 * is drawn from rgbalight[] instead: the bright colours darkened, and
 * "bright white" -- invisible on white -- drawn as ink.
 *
 * APEXP_CURSES_DARK set in the environment restores the old look.
 */
enum {
	Ncurses = 16,		/* the colours a program can name */
	Cink = 16,
	Cpaper = 17,
	Ccursor1 = 18,
	Ccursor2 = 19,
	Ncolors = 20,
	Eresized = 3,
};

int p9darkmode;

uint rgbalight[Ncurses] = {
	0x000000FF,		/* black */
	0x0000CCFF,		/* blue */
	0x007700FF,		/* green */
	0x007777FF,		/* cyan */
	0xAA0000FF,		/* red */
	0x990099FF,		/* purple */
	0x884400FF,		/* brown */
	0x444444FF,		/* white: ordinary text */
	0x888888FF,		/* light black aka grey */
	0x3333FFFF,		/* light blue */
	0x00AA00FF,		/* light green */
	0x009999FF,		/* light cyan */
	0xDD2222FF,		/* light red */
	0xCC00CCFF,		/* light purple */
	0x997700FF,		/* light brown aka yellow */
	0x000000FF,		/* light grey aka white: the strongest text */
};

uint rgbacolors[Ncolors] = {
	0x000000FF,		/* black */
	0x0000FFFF,		/* blue */
	0x00AA00FF,		/* green */
	0x00AAAAFF,		/* cyan */
	0xAA0000FF,		/* red */
	0xAA00AAFF,		/* purple */
	0xFF5500FF,		/* brown */
	0x7F7F7FFF,		/* white */
	0x555555FF,		/* light black aka grey */
	0x5555FFFF,		/* light blue */
	0x55FF55FF,		/* light green */
	0x55FFFFFF,		/* light cyan */
	0xFF5555FF,		/* light red */
	0xFF55FFFF,		/* light purple */
	0xFFFF55FF,		/* light brown aka yellow */
	0xFFFFFFFF,		/* light grey aka white */
	0x000000FF,		/* ink */
	0xFFFFFFFF,		/* paper */
	0x9EEEEFF,		/* cursor */
	0x9EE9EFF,		/* block cursor */
};

static Image *colors[Ncolors];
static Image *light[Ncurses];

static void fatal(char *s)
{
	fprint(2, "curses: %s: %r\n", s);
	abort();
}


void p9napms(int ms)
{
    _SLEEP(ms);
}


void p9setlabel(char *s)
{
	int fd;

	fd = open("/dev/label", 1);
	if (fd >= 0)
	{
		fprint(fd, "%s", s);
		close(fd);
	}
}


void p9resize(int nl, int nc)
{
	int fd;

	fd = open("/dev/wctl", 1);
	if (fd >= 0)
	{
		fprint(fd, "resize -dx %d -dy %d",
		       nc * stringwidth(font, "0") + 8, nl * font->height + 8);
		close(fd);
	}
}


int p9getrows(void)
{
	return Dy(screen->r) / font->height;
}


int p9getcols(void)
{
	return Dx(screen->r) / stringwidth(font, "0");
}


#define ms SP->mouse_status
static void setms(Mouse m)
{
	static uint clickmsec;
	MOUSE_STATUS oldms;
	int but, b, x, y;

	oldms = ms;
	memset(&ms, 0, sizeof(ms));
	ms.x = (m.xy.x - screen->r.min.x) / stringwidth(font, "0");
	ms.y = (m.xy.y - screen->r.min.y) / font->height;
	if (ms.x != oldms.x || ms.y != oldms.y)
		ms.changes |= PDC_MOUSE_MOVED;

	/*scroll wheel */
	if (m.buttons & (8 | 16))
	{
		if (m.buttons & 8)
			ms.changes |= PDC_MOUSE_WHEEL_UP;
		else
			ms.changes |= PDC_MOUSE_WHEEL_DOWN;
		return;
	}
	but = 0;
	if (m.buttons & 1)
		but = 1;
	else if (m.buttons & 2)
		but = 2;
	else if (m.buttons & 4)
		but = 3;

	if (but == 0)
		return;

	b = m.buttons;
	if (m.msec - clickmsec < 500)
	{
		ms.button[but - 1] = BUTTON_DOUBLE_CLICKED;
		x = m.xy.x;
		y = m.xy.y;
		/* stay here until something interesting happens */
		do
			m = emouse();
		while (m.buttons == b && abs(m.xy.x - x) < 3
		       && abs(m.xy.y - y) < 3);
	}
	if (m.buttons == b)
	{
		uint msec = m.msec;
		do
			m = emouse();
		while (m.buttons == b);
		if (m.msec - msec < 250)
			ms.button[but - 1] = BUTTON_CLICKED;
		else
			ms.button[but - 1] = BUTTON_PRESSED;
	}
	if (oldms.x == ms.x && oldms.y == ms.y)
	{
		if (m.msec - clickmsec < 500)
			ms.button[but - 1] = BUTTON_DOUBLE_CLICKED;
		else
			clickmsec = m.msec;
	}
	/* choording should be here */
	while (m.buttons == b)
		m = emouse();

	ms.changes |= 1 << (but - 1);
}
#undef ms


static int transk(Rune k)
{
	switch (k)
	{
	case Khome:
		return KEY_HOME;
	case Kup:
		return KEY_UP;
	case Kpgup:
		return KEY_PPAGE;
	case Kprint:
		return KEY_PRINT;
	case Kleft:
		return KEY_LEFT;
	case Kright:
		return KEY_RIGHT;
	case Kdown:
		return KEY_DOWN;
	case Kpgdown:
		return KEY_NPAGE;
	case Kins:
		return KEY_IC;
	case Kend:
		return KEY_END;
	default:
		return k;
	}
}

static int resized;

/* APExp: called by libdraw's eresized through _eresizedhook.  It was eresized
 * itself, which xshim also had, so nothing could use curses and X11 at once. */
static void curses_eresized(int)
{
	if (getwindow(display, Refnone) < 0)
		fatal("can't reattach to window");

	draw(screen, screen->r, colors[Cpaper], nil, ZP);
	resized = TRUE;
}


int p9ecan(void)
{
	return ecanread(Ekeyboard | Emouse);
}


/*
 * APExp: the Emouse case used to FALL THROUGH into Ekeyboard, so every
 * mouse event -- including plain motion over the window -- returned
 * transk(e.kbdc), and libevent never writes kbdc for a mouse event.
 * `e' sits in the same stack slot on every call, so what it held was
 * usually the PREVIOUS keystroke: moving the mouse re-typed the last
 * key.  That is the "sticky keys" in NetHack, and the y/n prompt
 * printed again on a fresh line for each phantom key it rejected.
 *
 * -1 is the core's "no key yet, loop back" (pdcurses/getch.c), so an
 * event that is not a key says that instead of inventing one, and
 * _mouse_key() does the filtering of motion and unrequested buttons
 * it already does for every other backend.  KEY_RESIZE is returned
 * at once: it used to be set and then overwritten by the next event.
 */
int p9eget(void)
{
	Event e;

	if (resized)
	{
		resized = FALSE;
		SP->resized = TRUE;
		return KEY_RESIZE;
	}
	switch (event(&e))
	{
	case Emouse:
		setms(e.mouse);
		return SP->mouse_status.changes ? KEY_MOUSE : -1;
	case Ekeyboard:
		if (e.kbdc == Kdel)
			raise(SIGINT);
		return transk(e.kbdc);
	}
	return -1;
}

void p9init(void)
{
	int i;
	char *fontname;

	/* APExp: $APEXP_CURSES_FONT picks the font, e.g.
	 * /lib/font/bit/vga/unicode.font for the 8x16 PC console look.
	 * It must be FIXED-WIDTH: the grid is sized by the width of "0",
	 * so a proportional font draws every cell at a different width.
	 * A font that will not open falls back to the default rather than
	 * failing, since a typo in a variable should not cost the window. */
	fontname = getenv("APEXP_CURSES_FONT");
	if (fontname == nil || *fontname == '\0'
	    || initdraw(0, fontname, "curses") < 0)
		if (initdraw(0, "/lib/font/bit/fixed/unicode.9x15.font",
			     "curses") < 0)
			fatal("can't open display");

	p9darkmode = getenv("APEXP_CURSES_DARK") != nil;
	if (p9darkmode)
	{
		rgbacolors[Cink] = rgbacolors[COLOR_WHITE];
		rgbacolors[Cpaper] = rgbacolors[COLOR_BLACK];
	}
	else
	{
		/* the cursor colours were chosen for black too */
		rgbacolors[Ccursor1] = 0x0077AAFF;
		rgbacolors[Ccursor2] = 0x007744FF;
	}
	for (i = 0; i < Ncolors; i++)
	{
		colors[i] =
		    allocimage(display, Rect(0, 0, 1, 1), screen->chan, 1,
			       rgbacolors[i]);
		if (colors[i] == nil)
			fatal("can't allocate image");
	}
	for (i = 0; i < Ncurses; i++)
	{
		light[i] =
		    allocimage(display, Rect(0, 0, 1, 1), screen->chan, 1,
			       rgbalight[i]);
		if (light[i] == nil)
			fatal("can't allocate image");
	}
	draw(screen, screen->r, colors[Cpaper], nil, ZP);
	_eresizedhook = curses_eresized;
	einit(Ekeyboard | Emouse);
}

static Point getcur(int y, int x)
{
	Point p;

	p.x = screen->r.min.x + stringwidth(font, "0") * x;
	p.y = screen->r.min.y + font->height * y;

	return p;
}


void p9putc(int y, int x, chtype ch)
{
	chtype attr;
	int c, t;
	int fg, bg;
	Image *fgi;
	Point p0, p1;
	Rune buf[1];

	attr = ch & A_ATTRIBUTES;
	/* extended_: plain pair_content() returns short and is the same */
	if (extended_pair_content(PAIR_NUMBER(attr), &fg, &bg) == ERR
	    || fg < 0 || fg >= Ncolors || bg < 0 || bg >= Ncolors)
	{
		fg = Cink;
		bg = Cpaper;
	}

	/* ink and paper have no bright form */
	if (fg < Ncurses)
		fg |= attr & A_BOLD ? 8 : 0;
	if (bg < Ncurses)
		bg |= attr & A_BLINK ? 8 : 0;
	if (attr & A_REVERSE)
	{
		t = fg;
		fg = bg;
		bg = t;
	}
	if( _is_altcharset( ch))
		ch = acs_map[ch & 0x7f];

	c = ch & A_CHARTEXT;

	buf[0] = c;
	p0 = getcur(y, x);
	fgi = colors[fg];
	if (bg == Cpaper && fg < Ncurses && !p9darkmode)
		fgi = light[fg];
	runestringnbg(screen, p0, fgi, ZP, font, buf, 1, colors[bg], ZP);
	if (attr & A_UNDERLINE)
	{
		p1 = p0;
		p1.x += runestringnwidth(font, buf, 1);
		line(screen, p0, p1, Enddisc, Enddisc, 0, fgi, ZP);
	}
}


void p9setcur(int oy, int ox, int y, int x, int vis)
{
	Image *c;
	chtype *ch;
	Point p;

	ch = curscr->_y[oy] + ox;
	p9putc(oy, ox, *ch);
	if (vis == 0)
		return;

	if (vis == 1)
		c = colors[Ccursor1];
	else
		c = colors[Ccursor2];

	p = getcur(y, x);
	draw(screen,
	     Rect(p.x, p.y + font->height - 2, p.x + stringwidth(font, "0"),
		  p.y + font->height), c, nil, ZP);

	flushimage(display, 1);
}

void PDC_beep(void)
{
	PDC_LOG(("PDC_beep() - called\n"));
}


void PDC_napms(int ms)
{
	PDC_LOG(("PDC_napms() - called\n"));
	p9napms(ms);
}


const char *PDC_sysname(void)
{
	PDC_LOG(("PDC_sysname() - called\n"));

	return "PLAN9";
}

enum PDC_port PDC_port_val = PDC_PORT_PLAN9;


