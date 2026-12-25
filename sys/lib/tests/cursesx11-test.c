/*
 * cursesx11-test -- one program with both curses and X11, which is what
 * NetHack is with both window systems built in.
 *
 *	pcc -o cursesx11-test cursesx11-test.c && ./cursesx11-test
 *
 * The first result is whether it LINKS.  PDCurses and xshim each defined
 * libdraw's eresized, so 6l said `redefinition: eresized'; and xshim had no
 * XSetIOErrorHandler.  Libraries set _eresizedhook now, and a program may still
 * define eresized itself: the second build,
 *
 *	pcc -DOWN_ERESIZED -o cursesx11-test cursesx11-test.c
 *
 * must link too.  It opens no window, so it runs anywhere.
 */
#include <stdio.h>
#include <X11/Xlib.h>

/* not <curses.h>: it and Xlib.h share names, and NetHack keeps them in
 * different files as well */
#pragma lib "/$M/lib/ape/libcurses.a"
extern void	*initscr(void);	/* endwin is a macro there */

static int	fails;

static void
check(int ok, char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		fails++;
}

static int
handler(Display *d)
{
	return d == NULL;
}

#ifdef OWN_ERESIZED
int	resizes;

void
eresized(int new)
{
	resizes += new;
}
#endif

int
main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("cursesx11-test: starting\n");

	/* never true: these are here so that both libraries are linked in */
	if(argc > 100){
		initscr();
		XOpenDisplay(argv[1]);
	}

	check(XSetIOErrorHandler(handler) == NULL, "no I/O error handler at first");
	check(XSetIOErrorHandler(NULL) == handler, "the old handler comes back");
	check(XSetIOErrorHandler(NULL) == NULL, "and is gone after NULL");
	printf("%d failure(s)\n", fails);
	return fails;
}
