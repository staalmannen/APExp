/*
 * fontsrv-xcheck: xshim's font catalogue with fontsrv's scalable fonts.
 *
 * Came from Tk's font-44.1/44.2 on 9front: xshim offered only bitmap
 * fonts at the sizes on disk, so {times -13} at tk scaling 0.5 came back
 * as the nearest one (14 px, 28 pt where 26 was wanted).  A real X server
 * has SCALABLE fonts (size 0 in the name, any size on request); fontsrv
 * renders a TrueType font at any pixel size, so xs_xlfd.c now offers each
 * fontsrv font as one.
 *
 * A host cross-check: it links the REAL xs_xlfd.c (which includes no
 * libdraw and no Xlib) against a fake font tree and a fake /mnt/font,
 * both built by fontsrv-xcheck.sh.  Run it through the script:
 *
 *	sh sys/lib/tests/fontsrv-xcheck.sh
 *
 * Mode "on" expects the scalable fonts; mode "off" runs with
 * XS_FONTSRV=off and is the CONTROL: the cases that need fontsrv must
 * then come out the old way, so a pass in "on" is not a catalogue that
 * answers the same whatever fontsrv says.  Exit status is the failure count.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char	*xs_fontroot;
extern char	*xs_fontpath(const char *name);
extern char	*xs_fontxlfd(const char *name);
extern char	**xs_listfonts(const char *pat, int max, int *count);

static int fails;

static void
check(const char *what, int ok, const char *got)
{
	printf("%s: %s  [%s]\n", ok ? "PASS" : "FAIL", what, got ? got : "(null)");
	if(!ok)
		fails++;
}

static int
ends(const char *s, const char *suf)
{
	size_t n, k;

	if(s == NULL)
		return 0;
	n = strlen(s);
	k = strlen(suf);
	return n >= k && strcmp(s + n - k, suf) == 0;
}

static int
listed(const char *pat, const char *want)
{
	char **v;
	int n, i, hit;

	v = xs_listfonts(pat, 1000, &n);
	hit = 0;
	for(i = 0; i < n; i++)
		if(strstr(v[i], want) != NULL)
			hit = 1;
	return hit;
}

/*
 * Mode "noto": the fake fontsrv holds exactly the names in
 * sys/lib/fonts/fontsrv.map (the script reads them out of the map), so
 * this asks whether the fonts apexp-sh serves land in the families X
 * programs ask for.  A name that derived the wrong family or the wrong
 * style would fail here and nowhere else before the VM.
 */
static int
noto(void)
{
	char *p, *x;

	p = xs_fontpath("-*-helvetica-medium-r-*-*-13-*-*-*-*-*-*-*");
	check("N1 helvetica 13 is NotoSans", ends(p, "/NotoSans/13a/font"), p);
	free(p);
	p = xs_fontpath("-*-helvetica-bold-r-*-*-13-*-*-*-*-*-*-*");
	check("N2 helvetica bold is NotoSans-Bold", ends(p, "/NotoSans-Bold/13a/font"), p);
	free(p);
	p = xs_fontpath("-*-helvetica-medium-o-*-*-13-*-*-*-*-*-*-*");
	check("N3 helvetica oblique is NotoSans-Italic", ends(p, "/NotoSans-Italic/13a/font"), p);
	free(p);
	p = xs_fontpath("-*-times-medium-r-*-*-13-*-*-*-*-*-*-*");
	check("N4 times 13 is NotoSerif", ends(p, "/NotoSerif/13a/font"), p);
	free(p);
	p = xs_fontpath("-*-times-bold-r-*-*-20-*-*-*-*-*-*-*");
	check("N5 times bold is NotoSerif-Bold", ends(p, "/NotoSerif-Bold/20a/font"), p);
	free(p);
	p = xs_fontpath("-*-courier-medium-r-*-*-15-*-*-*-*-*-*-*");
	check("N6 courier 15 (no bitmap) is NotoSansMono", ends(p, "/NotoSansMono/15a/font"), p);
	free(p);
	check("N7 courier lists a mono (spacing m)",
		listed("-*-courier-*-*-*-*-*-*-*-*-*-*-*-*", "-courier-medium-r-normal--0-0-75-75-m-"), "");
	check("N8 helvetica lists proportional (spacing p)",
		listed("-*-helvetica-*-*-*-*-*-*-*-*-*-*-*-*", "-helvetica-medium-r-normal--0-0-75-75-p-"), "");
	p = xs_fontpath("-*-times-medium-r-*-*-14-*-*-*-*-*-*-*");
	check("N9 exact bitmap times 14 still wins", ends(p, "/times/latin1.14.font"), p);
	free(p);
	/*
	 * A LATER alias family's exact bitmap still wins at its size, but
	 * the font must then be NAMED for the family asked for: Tk lists
	 * "times", picks the scalable at 12, loads that name, reads the
	 * family back from the FONT name -- and was told lucida
	 * (font-38.5, 40.2 on 9front run 11).  Run 12 tried giving such a
	 * request the scalable face instead and moved TkFixedFont and
	 * TkDefaultFont off the bitmaps: 30 more text-layout failures.
	 */
	p = xs_fontpath("-*-times-medium-r-*-*-12-*-*-*-*-*-*-*");
	check("N10 times 12 is lucida's exact 12 bitmap", ends(p, "/lucida/unicode.12.font"), p);
	free(p);
	x = xs_fontxlfd("-*-times-medium-r-*-*-12-*-*-*-*-*-*-*");
	check("N11 ... and is NAMED times", x != NULL && strstr(x, "-times-") != NULL, x ? x : "(null)");
	p = xs_fontpath("-*-courier-medium-r-*-*-13-*-*-*-*-*-*-*");
	check("N12 courier 13 is pelm's exact 13", ends(p, "/pelm/unicode.13.font"), p);
	free(p);
	x = xs_fontxlfd("-*-courier-medium-r-*-*-13-*-*-*-*-*-*-*");
	check("N13 ... and is NAMED courier", x != NULL && strstr(x, "-courier-") != NULL, x ? x : "(null)");
	x = xs_fontxlfd("-*-lucida-medium-r-*-*-12-*-*-*-*-*-*-*");
	check("N14 lucida asked by name keeps its own name", x != NULL && strstr(x, "-lucida-") != NULL, x ? x : "(null)");
	/*
	 * ...and since a font is NAMED for its alias, the alias must be a
	 * family that "font families" (XListFonts "*") can find: Tk's font
	 * chooser read "helvetica" back from TkDefaultFont and found it in
	 * no list, so OK applied nothing (fontchooser-4.2..4.4).
	 */
	check("N15 listing \"*\" offers the alias family helvetica",
		listed("*", "-helvetica-medium-r-"), "");
	check("N16 a wildcard-family XLFD offers courier",
		listed("-*-*-medium-r-*-*-*-*-*-*-*-*-*-*", "-courier-medium-r-"), "");
	printf("fontsrv-xcheck: %d failure(s)\n", fails);
	return fails;
}

int
main(int argc, char **argv)
{
	int on;
	char *p, *x;

	if(argc < 3){
		fprintf(stderr, "usage: fontsrv-xcheck fontroot on|off|noto\n");
		return 99;
	}
	xs_fontroot = argv[1];
	on = strcmp(argv[2], "on") == 0;
	printf("fontsrv-xcheck: mode %s\n", argv[2]);
	if(strcmp(argv[2], "noto") == 0)
		return noto();

	/* 1. listing a times pattern shows a scalable name (pixel size 0),
	 * under the family ASKED FOR, as an X font alias is listed */
	check("1 times pattern lists a scalable times (dejavuserif renamed)",
		listed("-*-times-*-*-*-*-*-*-*-*-*-*-*-*", "-times-medium-r-normal--0-0-") == on,
		on ? "expected listed" : "expected absent");

	/* 2. ...and still lists the nearest bitmap family */
	check("2 times pattern still lists the bitmap times",
		listed("-*-times-*-*-*-*-*-*-*-*-*-*-*-*", "-times-medium-r-normal--14-") == 1, "");

	/* 3. Tk's load of the scalable name at 13 px opens fontsrv at 13a */
	p = xs_fontpath("-plan9-dejavuserif-medium-r-normal--13-*-*-*-*-*-iso8859-1");
	check("3 scalable load opens <srv>/DejaVuSerif/13a/font",
		on ? ends(p, "/DejaVuSerif/13a/font") : (p == NULL || !ends(p, "13a/font")), p);
	free(p);

	/* 4. ...and the FONT property says 13 px, which Tk reads back */
	x = xs_fontxlfd("-plan9-dejavuserif-medium-r-normal--13-*-*-*-*-*-iso8859-1");
	check("4 its FONT name carries the size asked for",
		on ? (x != NULL && strstr(x, "--13-124-") != NULL) : 1, x);

	/* 5. an EXACT bitmap still wins: times at 14 is on disk */
	p = xs_fontpath("-*-times-medium-r-*-*-14-*-*-*-*-*-*-*");
	check("5 exact bitmap times 14 beats scalable", ends(p, "/times/latin1.14.font"), p);
	free(p);

	/* 6. a size with no exact bitmap goes scalable; the control gets 14 */
	p = xs_fontpath("-*-times-medium-r-*-*-13-*-*-*-*-*-*-*");
	check("6 times 13 (no bitmap) goes to fontsrv",
		on ? ends(p, "/DejaVuSerif/13a/font") : ends(p, "/times/latin1.14.font"), p);
	free(p);

	/* 7. the style comes from the fontsrv name */
	p = xs_fontpath("-*-times-bold-i-*-*-20-*-*-*-*-*-*-*");
	check("7 bold italic picks DejaVuSerif-BoldItalic.ttf",
		on ? ends(p, "/DejaVuSerif-BoldItalic.ttf/20a/font") : 1, p);
	free(p);

	/* 8. a family with no scalable in its chain is untouched */
	p = xs_fontpath("-*-pelm-*-*-*-*-13-*-*-*-*-*-*-*");
	check("8 pelm stays bitmap", p != NULL && strstr(p, "/pelm/") != NULL, p);
	free(p);

	/* 9. a mono fontsrv font is offered for courier, spacing m */
	check("9 courier pattern lists a scalable mono courier, spacing m",
		listed("-*-courier-*-*-*-*-*-*-*-*-*-*-*-*", "-courier-medium-r-normal--0-0-75-75-m-") == on, "");

	/* 10. loading through the alias reports the family asked for, at the size */
	x = xs_fontxlfd("-plan9-times-medium-r-normal--13-*-*-*-*-*-iso8859-1");
	check("10 times at 13 reports family times, 13 px",
		on ? (x != NULL && strstr(x, "-plan9-times-medium-r-normal--13-124-") == x) : 1, x);

	/* 11. a scalable font asked for by its own name keeps it */
	check("11 dejavuserif by name lists as dejavuserif",
		listed("-*-dejavuserif-*-*-*-*-*-*-*-*-*-*-*-*", "-dejavuserif-medium-r-normal--0-0-") == on, "");

	printf("fontsrv-xcheck: %d failure(s)\n", fails);
	return fails;
}
