#include <u.h>
#include <libc.h>
#include <draw.h>
#include <keyboard.h>
#include "xshim_p.h"
#include <X11/keysym.h>

/*
 * The keyboard.  Plan 9 delivers runes, not key presses, so the keyboard
 * this presents is a table built for runes: a keycode per character, with
 * two keysyms (unshifted, shifted), and the modifier a rune implies set in
 * the event's state -- ShiftMask for a capital, ControlMask for a control
 * character.  What a keycode stands for:
 *
 *	32-126	ASCII, keysym = character; 'a'-'z' carry their capital as
 *		the shifted keysym, so a capital is its letter plus ShiftMask
 *		-- and 'A'-'Z' are therefore EMPTY, as on a real keyboard.
 *		With the capital in both places XKeysymToKeycode found it on
 *		keycode 65-90 in column 0, no Shift, and the lookup's case
 *		rule then turned it back into lower case: Tk's `event
 *		generate <Key-H>' typed `h'
 *	160-255	Latin-1, keysym = character in BOTH columns, so case comes
 *		from the rune and not from Shift: with the second column
 *		empty Xlib's case rule supplied one, and an unshifted
 *		U+00C3 looked up as its lower case, U+00E3
 *	8-25, 127, 128-139
 *		the special keys below, from Plan 9's <keyboard.h> names
 *	26-31, 140-159
 *		assigned on demand to any other rune, as a Unicode keysym,
 *		round robin, again in both columns (XConvertCase knows
 *		Unicode case too); a reassignment sends MappingNotify, as a
 *		server does when the keyboard changes, so Xt rereads the table
 *
 * Modifier keys appear in the table and the modifier map (Shift_L, Control_L,
 * Alt_L as Mod1), although with runes no key press for them ever arrives.
 */

enum {
	MINKEY	= 8,
	MAXKEY	= 255,
	PER	= 2,	/* keysyms per keycode */
};

static KeySym	map[MAXKEY+1][PER];
static int	ready;

static struct {
	Rune	r;
	int	kc;
	KeySym	ks;
} specials[] = {
	{ 0x08,		8,	XK_BackSpace },
	{ '\t',		9,	XK_Tab },
	{ '\n',		10,	XK_Return },
	{ '\r',		10,	XK_Return },
	{ 0x1B,		11,	XK_Escape },
	{ Kup,		13,	XK_Up },
	{ Kdown,	14,	XK_Down },
	{ Kleft,	15,	XK_Left },
	{ Kright,	16,	XK_Right },
	{ Khome,	17,	XK_Home },
	{ Kend,		18,	XK_End },
	{ Kpgup,	19,	XK_Prior },
	{ Kpgdown,	20,	XK_Next },
	{ Kins,		21,	XK_Insert },
	{ Kprint,	22,	XK_Print },
	{ Kshift,	23,	XK_Shift_L },
	{ Kctl,		24,	XK_Control_L },
	{ Kalt,		25,	XK_Alt_L },
	{ 0x7F,		127,	XK_Delete },
};

#define FKEY	128	/* F1 is keycode 128, F12 139 */

static int	pool[] = { 26, 27, 28, 29, 30, 31,
	140, 141, 142, 143, 144, 145, 146, 147, 148, 149,
	150, 151, 152, 153, 154, 155, 156, 157, 158, 159 };
static int	poolnext;

static void
setup(void)
{
	int c, i;

	if(ready)
		return;
	ready = 1;
	for(c = 32; c <= 126; c++)
		if(c < 'A' || c > 'Z')
			map[c][0] = c;
	for(c = 'a'; c <= 'z'; c++)
		map[c][1] = c - 'a' + 'A';
	for(c = 160; c <= 255; c++)
		map[c][0] = map[c][1] = c;
	for(i = 0; i < nelem(specials); i++)
		map[specials[i].kc][0] = specials[i].ks;
	for(i = 0; i < 12; i++)
		map[FKEY + i][0] = XK_F1 + i;
}

static void
mappingnotify(int kc)
{
	XEvent xe;

	memset(&xe, 0, sizeof xe);
	xe.xmapping.type = MappingNotify;
	xe.xmapping.display = xs_xdisplay();
	xe.xmapping.window = None;
	xe.xmapping.request = MappingKeyboard;
	xe.xmapping.first_keycode = kc;
	xe.xmapping.count = 1;
	xs_event_queue(&xe);
}

/* the keycode and modifier state a rune arrives as */
void
xs_key_fromrune(Rune r, unsigned int *keycode, unsigned int *state)
{
	int i, kc;
	KeySym ks;

	setup();
	*state = 0;
	for(i = 0; i < nelem(specials); i++)
		if(specials[i].r == r){
			*keycode = specials[i].kc;
			return;
		}
	if(r >= KF+1 && r <= KF+12){
		*keycode = FKEY + r - (KF+1);
		return;
	}
	if(r >= 'A' && r <= 'Z'){
		*keycode = r - 'A' + 'a';
		*state = ShiftMask;
		return;
	}
	if(r >= 1 && r <= 26){	/* the ones not special above: ^A to ^Z */
		*keycode = r - 1 + 'a';
		*state = ControlMask;
		return;
	}
	if((r >= 32 && r <= 126) || (r >= 160 && r <= 255)){
		*keycode = r;
		return;
	}
	/* anything else: a Unicode keysym on a pool keycode */
	ks = 0x01000000 | r;
	for(i = 0; i < nelem(pool); i++)
		if(map[pool[i]][0] == ks){
			*keycode = pool[i];
			return;
		}
	kc = pool[poolnext];
	poolnext = (poolnext + 1) % nelem(pool);
	map[kc][0] = ks;
	map[kc][1] = ks;
	mappingnotify(kc);
	*keycode = kc;
}

/* the first keycode carrying the keysym in either column, or 0 */
KeyCode
XKeysymToKeycode(Display *dpy, KeySym ks)
{
	int kc, j;

	USED(dpy);
	setup();
	if(ks == NoSymbol)
		return 0;
	for(kc = MINKEY; kc <= MAXKEY; kc++)
		for(j = 0; j < PER; j++)
			if(map[kc][j] == ks)
				return kc;
	return 0;
}

/* the keysym in column index of a keycode, or NoSymbol: the inverse of the above */
KeySym
XKeycodeToKeysym(Display *dpy, unsigned int kc, int index)
{
	USED(dpy);
	setup();
	if(kc < MINKEY || kc > MAXKEY || index < 0 || index >= PER)
		return NoSymbol;
	return map[kc][index];
}

KeySym
XLookupKeysym(XKeyEvent *e, int index)
{
	/* the event's display is X's; in this file `Display' is libdraw's, and
	 * nothing here reads it */
	return XKeycodeToKeysym((Display*)e->display, e->keycode, index);
}

/* XKB with one group: the level is the column (<X11/XKBlib.h>) */
KeySym
XkbKeycodeToKeysym(Display *dpy, unsigned int kc, int group, int level)
{
	USED(group);
	return XKeycodeToKeysym(dpy, kc, level);
}

/* there is no XKB extension to negotiate, so this is XOpenDisplay */
Display*
XkbOpenDisplay(char *name, int *ev, int *err, int *major, int *minor, int *reason)
{
	Display *d;

	d = XOpenDisplay(name);
	if(ev != NULL)
		*ev = 0;
	if(err != NULL)
		*err = 0;
	if(major != NULL)
		*major = 1;
	if(minor != NULL)
		*minor = 0;
	if(reason != NULL)
		*reason = d != NULL ? 0 : 2;	/* XkbOD_Success, XkbOD_ConnectionRefused */
	return d;
}

int
XDisplayKeycodes(Display *dpy, int *min, int *max)
{
	USED(dpy);
	*min = MINKEY;
	*max = MAXKEY;
	return 1;
}

/* the keysyms of count keycodes from first, PER each, in an array for XFree */
KeySym*
XGetKeyboardMapping(Display *dpy, KeyCode first, int count, int *per)
{
	KeySym *ks;
	int i, j;

	USED(dpy);
	setup();
	*per = PER;
	if(first < MINKEY || count <= 0 || first + count - 1 > MAXKEY)
		return nil;
	ks = malloc(count * PER * sizeof *ks);
	if(ks == nil)
		return nil;
	for(i = 0; i < count; i++)
		for(j = 0; j < PER; j++)
			ks[i*PER + j] = map[first + i][j];
	return ks;
}

/* Shift, Lock, Control, Mod1..Mod5, one key each at most */
XModifierKeymap*
XGetModifierMapping(Display *dpy)
{
	XModifierKeymap *m;

	USED(dpy);
	m = malloc(sizeof *m);
	if(m == nil)
		return nil;
	m->max_keypermod = 1;
	m->modifiermap = mallocz(8, 1);
	if(m->modifiermap == nil){
		free(m);
		return nil;
	}
	m->modifiermap[ShiftMapIndex] = 23;
	m->modifiermap[ControlMapIndex] = 24;
	m->modifiermap[Mod1MapIndex] = 25;
	return m;
}

int
XFreeModifiermap(XModifierKeymap *m)
{
	if(m != nil){
		free(m->modifiermap);
		free(m);
	}
	return 1;
}

/* the table is read live by XGetKeyboardMapping, so there is nothing to refresh */
int
XRefreshKeyboardMapping(XMappingEvent *e)
{
	USED(e);
	return 1;
}

/* X's case rule for a keycode's two keysyms (Xlib, KeyBind.c) */
extern void	XConvertCase(KeySym, KeySym*, KeySym*);

static KeySym
lookup(unsigned int keycode, unsigned int state)
{
	KeySym lo, up, k0, k1;

	setup();
	if(keycode < MINKEY || keycode > MAXKEY)
		return NoSymbol;
	k0 = map[keycode][0];
	k1 = map[keycode][1];
	if(k1 == NoSymbol){
		XConvertCase(k0, &lo, &up);
		k0 = lo;
		k1 = up;
	}
	return (state & ShiftMask) ? k1 : k0;
}

/*
 * The keysym and the character of a key event.  The character of a character
 * keysym is the keysym's own (Latin-1, or the code point of a Unicode keysym),
 * with Control applied to letters; the special keys that are characters
 * (BackSpace, Tab, Return, Escape, Delete) give theirs; anything else is 0.
 * There is no compose processing: Plan 9's keyboard has composed already.
 */
Rune
xs_keyrune(XKeyEvent *e, KeySym *keysym)
{
	KeySym ks;
	Rune r;

	ks = lookup(e->keycode, e->state);
	if(keysym != nil)
		*keysym = ks;
	r = 0;
	if(ks >= 0x20 && ks <= 0xFF && ks != 0x7F)
		r = ks;
	else if((ks & 0xFF000000) == 0x01000000)
		r = ks & 0xFFFFFF;
	else switch(ks){
	case XK_BackSpace:	r = 0x08; break;
	case XK_Tab:		r = '\t'; break;
	case XK_Return:		r = '\r'; break;
	case XK_Escape:		r = 0x1B; break;
	case XK_Delete:		r = 0x7F; break;
	}
	if((e->state & ControlMask) && ((r >= 'a' && r <= 'z') || (r >= 'A' && r <= 'Z') || r == '@'))
		r &= 0x1F;
	return r;
}

/*
 * XLookupString's text is LATIN-1, one byte, as Xlib's is: a character
 * outside it gives its keysym and no text.  It was UTF-8 here until Xaw's
 * AsciiText, which counts a byte as a character (see xs_font.c's core text
 * calls); Unicode comes from XmbLookupString and friends (xs_xlib.c), which
 * is what Xaw's international mode reads with.  The status argument is not
 * used.
 */
int
XLookupString(XKeyEvent *e, char *buf, int nbuf, KeySym *keysym, void *status)
{
	Rune r;

	USED(status);
	r = xs_keyrune(e, keysym);
	if(r == 0 || r > 0xFF || nbuf < 1)
		return 0;
	buf[0] = r;
	return 1;
}
