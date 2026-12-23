#include <sys/types.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/*
 * X font names to native Plan 9 fonts.  This file includes no libdraw and no
 * Xlib, so it can be compiled and tested on any host (xlfd-xcheck).
 *
 * The CATALOGUE is every font file under xs_fontroot (/lib/font/bit), read once
 * on first use: <family>/<name>.font, where a font file's first line is its
 * height and ascent, so every size here is MEASURED rather than parsed out of a
 * file name.  Each entry is offered to X under TWO synthesized XLFD names,
 *	-plan9-<family>-<weight>-<slant>-normal--<px>-<pt>-75-75-<spacing>-0-iso8859-1
 *	-plan9-<family>-<weight>-<slant>-normal--<px>-<pt>-75-75-<spacing>-0-iso10646-1
 * so XListFonts can show what exists and a client can ask for it back by name.
 * They are one font described two ways, as an X server describes a Unicode
 * font: the first is ONE-byte (the 256 code points of Latin-1, what XTextWidth
 * and XDrawString draw) and the second TWO-byte (XChar2b, the BMP, what the
 * *16 calls draw) -- xs_xdisplay.c builds the structure to match.  Only the
 * iso10646 name existed until Tk's stock X11 backend, which believes what the
 * name says: an iso10646-1 font is ucs-2be to it, two bytes a character, and a
 * structure saying one byte (max_byte1 0) put every character's high byte
 * outside the font, so Tk measured all text as nothing.  Tk asks for iso8859-1
 * first and takes the iso10646 name for what Latin-1 lacks; Xt, Xaw and Motif
 * get the one-byte form whenever they do not ask by name, since the aliases
 * and the FONT property of anything else resolve to it -- and Motif draws a
 * font whose max_byte1 is not 0 with XDrawString16, so a two-byte default
 * would garble every string it shows.
 *
 * Resolving a name (xs_fontpath), in order:
 *	a path ('/' or './' first)	used as it is
 *	"WxH" ("6x13")			a font whose file name carries WxH
 *	"fixed", "variable"		the X core aliases: fixed is 6x13 or the
 *					nearest monospaced font, variable 13px
 *	an XLFD (14 fields)		family (through an alias table for the
 *					families X programs ask for), then the
 *					nearest pixel size, then weight and slant
 *	anything else			matched as a pattern against the names
 * The registry and encoding fields are IGNORED in matching: every libdraw font
 * is Unicode, a superset of the ISO8859-1 that X programs mostly ask for, and
 * refusing "-*-*-*-R-*-*-*-120-*-*-*-*-ISO8859-*" (Xt's XtDefaultFont) because
 * the catalogue says iso10646 would turn a font that can draw the text into no
 * font at all.  A name that resolves to nothing gives NULL; the caller then uses
 * the display's default font, which is also libdraw's.
 *
 * SCALABLE FONTS come from fontsrv, when it is mounted (xs_fontsrv,
 * /mnt/font, or $XS_FONTSRV; "off" disables it).  Each font it serves is
 * offered as an X scalable font -- pixel and point size 0 in the name,
 * which is how X says "any size" -- and a name asking for N pixels of it
 * opens <xs_fontsrv>/<font>/<N>a/font, which fontsrv renders at exactly
 * that size.  The family is the fontsrv name lower-cased with its style
 * suffix ("-Bold", "-Italic", ...) and any '-' or ' ' removed, so
 * "DejaVuSerif-Bold" is family dejavuserif, bold.  WHY: with bitmap fonts
 * alone every size is the nearest one on disk, and a client that asks for
 * 13 pixels and is told 14 computes every point size from the 14 -- Tk's
 * font-44.x; a real X server has scalable fonts and gives what is asked.
 * When an X family's alias list (below) reaches a scalable family, that
 * family is used unless a bitmap font of the EXACT size exists earlier in
 * the list, so an exact bitmap still wins, as it does in Tk's own scoring.
 */

char	*xs_fontroot = "/lib/font/bit";
char	*xs_fontsrv = "/mnt/font";

typedef struct Fent Fent;
struct Fent {
	char	*path;
	char	*family;
	char	*file;		/* the file name, for WxH */
	int	height;
	int	ascent;
	int	bold;
	int	italic;
	int	mono;
	char	*xlfd;		/* the iso8859-1 name, one byte a character */
	char	*xlfd16;	/* the iso10646-1 name, two */
	int	scalable;	/* a fontsrv font: path is its directory */
};

static Fent	*fents;
static int	nfents;
static int	scanned;

/*
 * The families that are monospaced by design.  A font file does not say, so
 * this is the one table of guesses here; it only decides the spacing field of
 * a synthesized name and which font "fixed" prefers.
 */
static char *monofam[] = {
	"fixed", "pelm", "lucm", "courier", "vga", "terminus", "unifont",
	"dejavusansmono", "go-mono", "mono", NULL
};

/* what X programs ask for, and the native families to try for each, in order */
#define NALIAS	14
#ifndef nelem
#define nelem(x)	(sizeof(x)/sizeof((x)[0]))
#endif
static char *aliases[][NALIAS] = {
	{ "helvetica", "helvetica", "lucidasans", "dejavusans", "liberationsans",
	  "notosans", "arial", "goregular", "go", NULL },
	{ "times", "times", "lucida", "dejavuserif", "liberationserif",
	  "notoserif", "timesnewroman", "tinos", NULL },
	{ "new century schoolbook", "times", "lucida", "dejavuserif",
	  "liberationserif", "notoserif", NULL },
	{ "courier", "courier", "pelm", "lucm", "fixed", "dejavusansmono",
	  "liberationmono", "notosansmono", "couriernew", "gomono", NULL },
	{ "lucidatypewriter", "lucm", "pelm", "courier", "fixed",
	  "dejavusansmono", "gomono", NULL },
	{ "lucida", "lucida", "lucidasans", "dejavusans", NULL },
	{ "fixed", "fixed", "pelm", "lucm", "courier", NULL },
	{ "misc", "fixed", NULL },
	{ NULL }
};

static int
contains(char *s, char *sub)
{
	size_t n;

	n = strlen(sub);
	for(; *s != '\0'; s++)
		if(strncasecmp(s, sub, n) == 0)
			return 1;
	return 0;
}

static int
ismono(char *family)
{
	int i;

	for(i = 0; monofam[i] != NULL; i++)
		if(strcasecmp(family, monofam[i]) == 0)
			return 1;
	return 0;
}

/* a font file's first line: "height ascent" */
static int
readhead(char *path, int *height, int *ascent)
{
	FILE *f;
	int h, a;

	f = fopen(path, "r");
	if(f == NULL)
		return 0;
	h = a = 0;
	if(fscanf(f, "%d %d", &h, &a) != 2 || h <= 0 || a < 0 || a > h){
		fclose(f);
		return 0;
	}
	fclose(f);
	*height = h;
	*ascent = a;
	return 1;
}

static void
addentry(char *family, char *file, char *path, int height, int ascent)
{
	Fent *t, *e;
	char buf[512];

	t = realloc(fents, (nfents + 1) * sizeof *t);
	if(t == NULL)
		return;
	fents = t;
	e = &fents[nfents];
	memset(e, 0, sizeof *e);
	e->path = strdup(path);
	e->family = strdup(family);
	e->file = strdup(file);
	e->height = height;
	e->ascent = ascent;
	e->bold = contains(file, "bold");
	e->italic = contains(file, "italic") || contains(file, "oblique");
	e->mono = ismono(family);
	snprintf(buf, sizeof buf, "-plan9-%s-%s-%s-normal--%d-%d-75-75-%c-0-iso10646-1",
		family, e->bold ? "bold" : "medium", e->italic ? "i" : "r",
		height, height * 720 / 75, e->mono ? 'c' : 'p');
	e->xlfd16 = strdup(buf);
	strcpy(buf + strlen(buf) - strlen("iso10646-1"), "iso8859-1");
	e->xlfd = strdup(buf);
	if(e->path == NULL || e->family == NULL || e->file == NULL || e->xlfd == NULL
	|| e->xlfd16 == NULL)
		return;
	nfents++;
}

/* the style words a fontsrv name may end in, longest first */
static char *styles[] = {
	"bolditalic", "boldoblique", "semibolditalic", "semibold", "extrabold",
	"bold", "italic", "oblique", "regular", "book", "roman", "medium",
	"normal", NULL
};

/*
 * A fontsrv font as a scalable entry: "DejaVuSerif-BoldItalic.ttf" is
 * family dejavuserif, bold and italic.  The name may still carry the file's
 * extension (fontsrv names a map line without a name after the file).
 */
static void
addscalable(char *srvname)
{
	Fent *t, *e;
	char fam[128], low[128], buf[512], *p;
	int i, k, n, changed;

	snprintf(low, sizeof low, "%s", srvname);
	if((p = strrchr(low, '.')) != NULL && (strcasecmp(p, ".ttf") == 0
	|| strcasecmp(p, ".otf") == 0 || strcasecmp(p, ".ttc") == 0 || strcasecmp(p, ".pfb") == 0))
		*p = '\0';
	for(p = low; *p != '\0'; p++)
		*p = tolower((unsigned char)*p);
	/* strip trailing style words, with the '-' or ' ' before them */
	do{
		changed = 0;
		n = strlen(low);
		for(i = 0; styles[i] != NULL; i++){
			k = strlen(styles[i]);
			if(n > k && strcmp(low + n - k, styles[i]) == 0
			&& (low[n-k-1] == '-' || low[n-k-1] == ' ' || low[n-k-1] == '_')){
				low[n-k-1] = '\0';
				changed = 1;
				break;
			}
		}
	}while(changed);
	for(i = k = 0; low[i] != '\0' && k < (int)sizeof fam - 1; i++)
		if(isalnum((unsigned char)low[i]))
			fam[k++] = low[i];
	fam[k] = '\0';
	if(k == 0)
		return;
	t = realloc(fents, (nfents + 1) * sizeof *t);
	if(t == NULL)
		return;
	fents = t;
	e = &fents[nfents];
	memset(e, 0, sizeof *e);
	snprintf(buf, sizeof buf, "%s/%s", xs_fontsrv, srvname);
	e->path = strdup(buf);
	e->family = strdup(fam);
	e->file = strdup(srvname);
	e->scalable = 1;
	e->bold = contains(srvname, "bold") || contains(srvname, "black");
	e->italic = contains(srvname, "italic") || contains(srvname, "oblique");
	e->mono = ismono(fam) || contains(fam, "mono");
	snprintf(buf, sizeof buf, "-plan9-%s-%s-%s-normal--0-0-75-75-%c-0-iso10646-1",
		fam, e->bold ? "bold" : "medium", e->italic ? "i" : "r", e->mono ? 'm' : 'p');
	e->xlfd16 = strdup(buf);
	strcpy(buf + strlen(buf) - strlen("iso10646-1"), "iso8859-1");
	e->xlfd = strdup(buf);
	if(e->path == NULL || e->family == NULL || e->file == NULL || e->xlfd == NULL
	|| e->xlfd16 == NULL)
		return;
	nfents++;
}

static int
fentcmp(const void *a, const void *b)
{
	const Fent *x = a, *y = b;
	int c;

	if((c = strcmp(x->family, y->family)) != 0)
		return c;
	if(x->height != y->height)
		return x->height - y->height;
	return strcmp(x->file, y->file);
}

static void
scan(void)
{
	DIR *root, *d;
	struct dirent *fam, *ent;
	char dir[512], path[1024];
	size_t n;
	int h, a;
	char *p;

	if(scanned)
		return;
	scanned = 1;
	root = opendir(xs_fontroot);
	if(root == NULL)
		goto scalables;
	while((fam = readdir(root)) != NULL){
		if(fam->d_name[0] == '.')
			continue;
		snprintf(dir, sizeof dir, "%s/%s", xs_fontroot, fam->d_name);
		d = opendir(dir);
		if(d == NULL)
			continue;
		while((ent = readdir(d)) != NULL){
			n = strlen(ent->d_name);
			if(n <= 5 || strcmp(ent->d_name + n - 5, ".font") != 0)
				continue;
			snprintf(path, sizeof path, "%s/%s", dir, ent->d_name);
			if(readhead(path, &h, &a))
				addentry(fam->d_name, ent->d_name, path, h, a);
		}
		closedir(d);
	}
	closedir(root);
scalables:
	if((p = getenv("XS_FONTSRV")) != NULL)
		xs_fontsrv = p;
	if(xs_fontsrv[0] != '\0' && strcmp(xs_fontsrv, "off") != 0
	&& (root = opendir(xs_fontsrv)) != NULL){
		while((fam = readdir(root)) != NULL)
			if(fam->d_name[0] != '.')
				addscalable(fam->d_name);
		closedir(root);
	}
	qsort(fents, nfents, sizeof *fents, fentcmp);
}

/* X's pattern match: '*' any run, '?' one character, case ignored */
static int
glob(const char *p, const char *s)
{
	for(; *p != '\0'; p++, s++){
		if(*p == '*'){
			while(p[1] == '*')
				p++;
			if(p[1] == '\0')
				return 1;
			for(; *s != '\0'; s++)
				if(glob(p + 1, s))
					return 1;
			return 0;
		}
		if(*s == '\0')
			return 0;
		if(*p != '?' && tolower((unsigned char)*p) != tolower((unsigned char)*s))
			return 0;
	}
	return *s == '\0';
}

/* split an XLFD into its 14 fields; 0 if it is not one.  f[i] is a copy. */
#define NFIELD	14
static int
fields(const char *name, char f[NFIELD][64])
{
	int i, k;
	const char *s;

	if(name[0] != '-')
		return 0;
	s = name + 1;
	for(i = 0; i < NFIELD; i++){
		for(k = 0; *s != '\0' && *s != '-'; s++)
			if(k < 63)
				f[i][k++] = *s;
		f[i][k] = '\0';
		if(i < NFIELD - 1){
			/* a name cut short by a final '*' (X's '*' spans fields):
			 * the fields it covers are all '*' */
			if(*s == '\0' && strcmp(f[i], "*") == 0){
				for(i++; i < NFIELD; i++)
					strcpy(f[i], "*");
				return 1;
			}
			if(*s != '-')
				return 0;
			s++;
		}
	}
	return *s == '\0';
}

static void	families(const char*, const char*[NALIAS+1]);

/*
 * Is native family 'fam' what X family 'xfam' resolves to?  A literal family
 * in a pattern LISTS what the same name would LOAD, the first family of its
 * alias list that the catalogue has: Tk asks XListFonts for
 * "-*-Helvetica-*-...", never loads a name it was not shown, and with no
 * helvetica here it fell all the way back to "fixed".  It is told
 * lucidasans, which is what XLoadFont of a helvetica name gives anyway.
 */
static int
aliased(const char *xfam, const char *fam)
{
	const char *fams[NALIAS+1];
	int i, k, plain, scal;

	if(strchr(xfam, '*') != NULL || strchr(xfam, '?') != NULL || strcasecmp(xfam, fam) == 0)
		return 0;	/* a pattern, or the name itself: glob decides */
	/*
	 * Two families can answer: the first the catalogue has, and the first
	 * that is scalable -- so a client that scores sizes itself (Tk) sees
	 * both a nearest bitmap and an exact scalable font, as on X.
	 */
	families(xfam, fams);
	plain = scal = 0;
	for(i = 0; fams[i] != NULL; i++)
		for(k = 0; k < nfents; k++)
			if(strcasecmp(fents[k].family, fams[i]) == 0){
				if(!plain && !fents[k].scalable){
					plain = 1;
					if(strcasecmp(fams[i], fam) == 0)
						return 1;
				}
				if(!scal && fents[k].scalable){
					scal = 1;
					if(strcasecmp(fams[i], fam) == 0)
						return 1;
				}
			}
	return 0;
}

/*
 * Does an entry's name match a pattern?  An XLFD-shaped pattern is matched
 * field by field so that registry and encoding can be ignored (see the top);
 * anything else is matched against the whole name.
 */
static int
matches(const char *pat, Fent *e)
{
	char pf[NFIELD][64], ef[NFIELD][64];
	int i;

	if(fields(pat, pf) && fields(e->xlfd, ef)){
		for(i = 0; i < NFIELD - 2; i++){
			if(i == 1 && aliased(pf[1], ef[1]))
				continue;
			if(!glob(pf[i], ef[i]))
				return 0;
		}
		return 1;
	}
	return glob(pat, e->xlfd) || glob(pat, e->path);
}

static int
numeric(const char *s)
{
	if(*s == '\0')
		return 0;
	for(; *s != '\0'; s++)
		if(!isdigit((unsigned char)*s))
			return 0;
	return 1;
}

/* the entry of family 'fam' nearest 'px' pixels, preferring weight and slant */
static Fent*
best(const char *fam, int px, int bold, int italic)
{
	Fent *e, *b;
	long score, bs;
	int d;

	b = NULL;
	bs = 0;
	for(e = fents; e < fents + nfents; e++){
		if(fam != NULL && strcasecmp(e->family, fam) != 0)
			continue;
		d = px > 0 && !e->scalable ? abs(e->height - px) : 0;
		score = d * 2L;	/* a pixel of size is worth less than a style */
		if(bold >= 0 && e->bold != bold)
			score += 3;
		if(italic >= 0 && e->italic != italic)
			score += 3;
		/* among equals, the plainest file: unicode.* before the rest */
		if(strncmp(e->file, "unicode.", 8) != 0 && !e->scalable)
			score += 1;
		if(e->scalable)
			score += 1;	/* an exact bitmap first, as X clients score it */
		if(b == NULL || score < bs){
			b = e;
			bs = score;
		}
	}
	return b;
}

/* the native families to try for an X family name, NULL-terminated */
static void
families(const char *xfam, const char *out[NALIAS+1])
{
	int i, k, n;

	n = 0;
	for(i = 0; aliases[i][0] != NULL; i++)
		if(strcasecmp(aliases[i][0], xfam) == 0){
			for(k = 1; k < NALIAS && aliases[i][k] != NULL; k++)
				out[n++] = aliases[i][k];
			break;
		}
	if(n == 0)
		out[n++] = xfam;
	out[n] = NULL;
}

static int	lookpx;	/* the pixel size the last lookup asked for, 0 if none */

/* how far an entry is from a size: a scalable one is exact, behind an exact bitmap */
static int
sizedist(Fent *e, int px)
{
	if(e->scalable)
		return 1;
	return 2 * abs(e->height - px);
}

static Fent*
fromxlfd(const char *name)
{
	char f[NFIELD][64];
	const char *fams[NALIAS+1];
	Fent *e, *first, *scal;
	int px, bold, italic, i, res;

	if(!fields(name, f))
		return NULL;
	/* the size: pixels, else decipoints at the stated (or 75) dpi */
	px = 0;
	if(numeric(f[6]))
		px = atoi(f[6]);
	else if(numeric(f[7])){
		res = numeric(f[9]) ? atoi(f[9]) : 75;
		px = (atoi(f[7]) * res + 360) / 720;
	}
	bold = (strchr(f[2], '*') || strchr(f[2], '?')) ? -1
		: (contains(f[2], "bold") || contains(f[2], "black") || contains(f[2], "demi"));
	italic = (strchr(f[3], '*') || strchr(f[3], '?')) ? -1
		: (f[3][0] == 'i' || f[3][0] == 'I' || f[3][0] == 'o' || f[3][0] == 'O');
	/* a named family, through the alias table, the first that exists */
	lookpx = px;
	if(f[1][0] != '\0' && strchr(f[1], '*') == NULL && strchr(f[1], '?') == NULL){
		/*
		 * The first family the catalogue has, unless it is a bitmap of
		 * the wrong size and a scalable family follows in the list.
		 * A later family's EXACT bitmap still wins over a scalable
		 * face (the bitmaps are what Tk's suite and every Plan 9
		 * eye are tuned to); what keeps that consistent with the list
		 * is that the font is then NAMED for the family asked for, as
		 * an X server's alias is (xs_fontxlfd) -- Tk loads "times" at
		 * the size it chose and must not be told lucida (font-38.5).
		 */
		families(f[1], fams);
		first = scal = NULL;
		for(i = 0; fams[i] != NULL; i++)
			if((e = best(fams[i], px, bold, italic)) != NULL){
				if(first == NULL)
					first = e;
				if(e->scalable){
					scal = e;
					break;
				}
				if(px <= 0 || e->height == px)
					return e;
			}
		return scal != NULL ? scal : first;
	}
	/* a pattern family: the nearest of everything that matches it */
	e = NULL;
	for(i = 0; i < nfents; i++)
		if(matches(name, &fents[i])
		&& (e == NULL || sizedist(&fents[i], px) < sizedist(e, px)))
			e = &fents[i];
	if(e == NULL)	/* nothing matches the other fields: the size still counts */
		e = best(NULL, px, bold, italic);
	return e;
}

static Fent*
lookup(const char *name)
{
	Fent *e;
	char wh[32];
	int i, w, h;
	char c;

	scan();
	lookpx = 0;
	if(sscanf(name, "%dx%d%c", &w, &h, &c) == 2 && w > 0 && h > 0){
		snprintf(wh, sizeof wh, ".%dx%d.", w, h);
		for(i = 0; i < nfents; i++)
			if(contains(fents[i].file, wh))
				return &fents[i];
		return NULL;
	}
	if(strcasecmp(name, "fixed") == 0){
		for(i = 0; i < nfents; i++)
			if(contains(fents[i].file, ".6x13."))
				return &fents[i];
		if((e = best("fixed", 13, 0, 0)) != NULL)
			return e;
		for(i = 0; monofam[i] != NULL; i++)
			if((e = best(monofam[i], 13, 0, 0)) != NULL)
				return e;
		return NULL;
	}
	if(strcasecmp(name, "variable") == 0){
		if((e = best("lucidasans", 13, -1, 0)) != NULL)
			return e;
		return best(NULL, 13, -1, 0);
	}
	if((e = fromxlfd(name)) != NULL)
		return e;
	for(i = 0; i < nfents; i++)
		if(matches(name, &fents[i]))
			return &fents[i];
	return NULL;
}

/* the Plan 9 font file for an X font name, or NULL; the caller frees it */
char*
xs_fontpath(const char *name)
{
	Fent *e;

	if(name == NULL || *name == '\0')
		return NULL;
	if(name[0] == '/' || strncmp(name, "./", 2) == 0)
		return strdup(name);
	e = lookup(name);
	if(e == NULL)
		return NULL;
	if(e->scalable){
		char buf[1024];

		snprintf(buf, sizeof buf, "%s/%da/font", e->path, lookpx > 0 ? lookpx : 13);
		return strdup(buf);
	}
	return strdup(e->path);
}

/*
 * Put X family 'fam' in place of a name's family field.  A scalable font
 * reached through the alias table is offered under the family the client
 * asked for, as an X server's font alias is: Tk penalises a family that
 * differs from the one it asked for above any size difference, so a
 * scalable dejavuserif listed as itself loses to a bitmap times of the
 * wrong size -- and "font actual {times ...} -family" would say
 * dejavuserif.  The bitmap aliases keep their own names (see aliased).
 */
static void
renamed(char *buf, const char *fam)
{
	char tmp[512], *a, *b;

	a = strchr(buf + 1, '-');		/* end of foundry */
	if(a == NULL || (b = strchr(a + 1, '-')) == NULL)
		return;
	snprintf(tmp, sizeof tmp, "%.*s%s%s", (int)(a + 1 - buf), buf, fam, b);
	strcpy(buf, tmp);
}

/* the X family a name asks for literally, or NULL */
static const char*
literalfamily(const char *name, char f[NFIELD][64])
{
	if(!fields(name, f) || f[1][0] == '\0' || strchr(f[1], '*') != NULL || strchr(f[1], '?') != NULL)
		return NULL;
	return f[1];
}

/*
 * A scalable entry's name at the size it was opened: the pixel and point
 * fields filled in, which is what a client reads its actual size from.
 * Kept for the life of the process, as the bitmap entries' names are.
 */
static char*
sizedname(const char *xlfd, int px, const char *fam)
{
	static char **made;
	static int nmade;
	char buf[512], **t;
	const char *z;
	int i;

	z = strstr(xlfd, "--0-0-");
	if(z == NULL && fam == NULL)
		return (char*)xlfd;
	if(z == NULL)
		snprintf(buf, sizeof buf, "%s", xlfd);	/* a bitmap: renamed only */
	else if(px > 0)
		snprintf(buf, sizeof buf, "%.*s--%d-%d-%s", (int)(z - xlfd), xlfd,
			px, px * 720 / 75, z + 6);
	else
		snprintf(buf, sizeof buf, "%s", xlfd);
	if(fam != NULL)
		renamed(buf, fam);
	for(i = 0; i < nmade; i++)
		if(strcmp(made[i], buf) == 0)
			return made[i];
	t = realloc(made, (nmade + 1) * sizeof *t);
	if(t == NULL)
		return (char*)xlfd;
	made = t;
	if((made[nmade] = strdup(buf)) == NULL)
		return (char*)xlfd;
	return made[nmade++];
}

/*
 * Which of an entry's two names a LIST shows: those whose registry and
 * encoding the pattern's match.  Resolving a name ignores the two fields (see
 * the top) and listing does not, because a client that lists by charset then
 * encodes its text for the charset it was given -- Tk asking for koi8-r and
 * told iso10646 would be right, told koi8-r for a font that is not would draw
 * mojibake.  A pattern that is not an XLFD is matched against the whole name.
 */
static int
charsetok(const char *pat, const char *name)
{
	char pf[NFIELD][64], nf[NFIELD][64];

	if(fields(pat, pf) && fields(name, nf))
		return glob(pf[NFIELD-2], nf[NFIELD-2]) && glob(pf[NFIELD-1], nf[NFIELD-1]);
	return glob(pat, name);
}

/* does a NAME (not an entry) match a pattern, as matches() asks of an entry */
static int
namematches(const char *pat, const char *name)
{
	char pf[NFIELD][64], nf[NFIELD][64];
	int i;

	if(fields(pat, pf) && fields(name, nf)){
		for(i = 0; i < NFIELD - 2; i++)
			if(!glob(pf[i], nf[i]))
				return 0;
		return charsetok(pat, name);
	}
	return glob(pat, name);
}

/*
 * A pattern whose family is a WILDCARD lists the X alias families too, as
 * an X server lists adobe-helvetica beside whatever it really holds: the
 * font an alias resolves to is NAMED for it (xs_fontxlfd), so a client
 * that reads a family back and then looks for it in "font families" --
 * Tk's font chooser, given TkDefaultFont -- must find "helvetica" there.
 * Each alias offers what aliased() would show for it, under its own name;
 * a family the catalogue holds natively is already listed as itself.
 */
static int
aliasnames(const char *pat, char **v, int n, int max)
{
	char pf[NFIELD][64], buf[512];
	const char *xfam;
	int i, k, w, dup;

	if(fields(pat, pf) && strchr(pf[1], '*') == NULL && strchr(pf[1], '?') == NULL)
		return n;	/* a literal family: listed above, through aliased() */
	for(i = 0; aliases[i][0] != NULL && n < max; i++){
		xfam = aliases[i][0];
		for(k = 0; k < nfents; k++)
			if(strcasecmp(fents[k].family, xfam) == 0)
				break;
		if(k < nfents)
			continue;
		for(k = 0; k < nfents && n < max; k++){
			if(!aliased(xfam, fents[k].family))
				continue;
			for(w = 0; w < 2 && n < max; w++){	/* both charsets, as above */
				snprintf(buf, sizeof buf, "%s", w ? fents[k].xlfd16 : fents[k].xlfd);
				renamed(buf, xfam);
				if(!namematches(pat, buf))
					continue;
				for(dup = 0; dup < n; dup++)
					if(strcmp(v[dup], buf) == 0)
						break;
				if(dup == n)
					v[n++] = strdup(buf);
			}
		}
	}
	return n;
}

/*
 * XListFonts: the synthesized names that match, at most max.  "fixed" and
 * "variable" are listed too when they match the pattern and resolve, as X's
 * own aliases are.  The list is one malloc'd block of pointers, each string
 * its own allocation, freed by xs_freefontnames.
 */
char**
xs_listfonts(const char *pat, int max, int *count)
{
	char **v, buf[512], pf[NFIELD][64];
	const char *xfam;
	int n, i;
	static char *coreal[] = { "fixed", "variable", NULL };

	*count = 0;
	if(pat == NULL || max <= 0)
		return NULL;
	scan();
	/* room for each entry's two names, the core aliases, and each X
	 * alias family's renamed entries (aliasnames) */
	v = malloc(((2 + nelem(aliases)) * nfents + 3) * sizeof *v);
	if(v == NULL)
		return NULL;
	n = 0;
	for(i = 0; coreal[i] != NULL && n < max; i++)
		if(glob(pat, coreal[i]) && lookup(coreal[i]) != NULL)
			v[n++] = strdup(coreal[i]);
	for(i = 0; i < nfents && n < max; i++)
		if(matches(pat, &fents[i])){
			xfam = NULL;
			if(fents[i].scalable && (xfam = literalfamily(pat, pf)) != NULL
			&& strcasecmp(xfam, fents[i].family) == 0)
				xfam = NULL;
			if(charsetok(pat, fents[i].xlfd)){
				snprintf(buf, sizeof buf, "%s", fents[i].xlfd);
				if(xfam != NULL)
					renamed(buf, xfam);
				v[n++] = strdup(buf);
			}
			if(n < max && charsetok(pat, fents[i].xlfd16)){
				snprintf(buf, sizeof buf, "%s", fents[i].xlfd16);
				if(xfam != NULL)
					renamed(buf, xfam);
				v[n++] = strdup(buf);
			}
		}
	n = aliasnames(pat, v, n, max);
	if(n == 0){
		free(v);
		return NULL;
	}
	v[n] = NULL;
	*count = n;
	return v;
}

void
xs_freefontnames(char **v)
{
	int i;

	if(v == NULL)
		return;
	for(i = 0; v[i] != NULL; i++)
		free(v[i]);
	free(v);
}

/*
 * The synthesized name of the font a name resolves to, for the FONT property:
 * the iso10646 one only when that is what was asked for by name, since it is
 * the property's charset that tells a client how many bytes a character takes
 * (xs_xdisplay.c's xs_newfont reads it back for the same reason).
 */
char*
xs_fontxlfd(const char *name)
{
	Fent *e;
	char f[NFIELD][64], g[NFIELD][64];
	const char *xfam;
	int px;

	if(name == NULL)
		return NULL;
	e = lookup(name);
	if(e == NULL)
		return NULL;
	px = lookpx > 0 ? lookpx : 13;
	/*
	 * Reached through the alias table, a font is named for the family
	 * asked for, bitmap or scalable: Tk reads its actual family back
	 * from here, so "times" answered by a lucida bitmap must say times.
	 */
	if((xfam = literalfamily(name, g)) != NULL && strcasecmp(xfam, e->family) == 0)
		xfam = NULL;
	if(xfam != NULL)
		return sizedname(fields(name, f) && strncasecmp(f[NFIELD-2], "iso10646", 8) == 0
			? e->xlfd16 : e->xlfd, px, xfam);
	if(fields(name, f) && strncasecmp(f[NFIELD-2], "iso10646", 8) == 0)
		return e->scalable ? sizedname(e->xlfd16, px, xfam) : e->xlfd16;
	return e->scalable ? sizedname(e->xlfd, px, xfam) : e->xlfd;
}
