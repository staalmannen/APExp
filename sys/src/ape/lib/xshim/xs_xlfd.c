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
 */

char	*xs_fontroot = "/lib/font/bit";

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
static char *aliases[][5] = {
	{ "helvetica", "helvetica", "lucidasans", "dejavusans", NULL },
	{ "times", "times", "lucida", "dejavuserif", NULL },
	{ "new century schoolbook", "times", "lucida", NULL },
	{ "courier", "courier", "pelm", "lucm", "fixed" },
	{ "lucidatypewriter", "lucm", "pelm", "courier", "fixed" },
	{ "lucida", "lucida", "lucidasans", NULL },
	{ "fixed", "fixed", "pelm", "lucm", "courier" },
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

	if(scanned)
		return;
	scanned = 1;
	root = opendir(xs_fontroot);
	if(root == NULL)
		return;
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

static void	families(const char*, const char*[6]);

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
	const char *fams[6];
	int i, k;

	if(strchr(xfam, '*') != NULL || strchr(xfam, '?') != NULL || strcasecmp(xfam, fam) == 0)
		return 0;	/* a pattern, or the name itself: glob decides */
	families(xfam, fams);
	for(i = 0; fams[i] != NULL; i++)
		for(k = 0; k < nfents; k++)
			if(strcasecmp(fents[k].family, fams[i]) == 0)
				return strcasecmp(fams[i], fam) == 0;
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
		d = px > 0 ? abs(e->height - px) : 0;
		score = d * 2L;	/* a pixel of size is worth less than a style */
		if(bold >= 0 && e->bold != bold)
			score += 3;
		if(italic >= 0 && e->italic != italic)
			score += 3;
		/* among equals, the plainest file: unicode.* before the rest */
		if(strncmp(e->file, "unicode.", 8) != 0)
			score += 1;
		if(b == NULL || score < bs){
			b = e;
			bs = score;
		}
	}
	return b;
}

/* the native families to try for an X family name, NULL-terminated */
static void
families(const char *xfam, const char *out[6])
{
	int i, k, n;

	n = 0;
	for(i = 0; aliases[i][0] != NULL; i++)
		if(strcasecmp(aliases[i][0], xfam) == 0){
			for(k = 1; k < 5 && aliases[i][k] != NULL; k++)
				out[n++] = aliases[i][k];
			break;
		}
	if(n == 0)
		out[n++] = xfam;
	out[n] = NULL;
}

static Fent*
fromxlfd(const char *name)
{
	char f[NFIELD][64];
	const char *fams[6];
	Fent *e;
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
	if(f[1][0] != '\0' && strchr(f[1], '*') == NULL && strchr(f[1], '?') == NULL){
		families(f[1], fams);
		for(i = 0; fams[i] != NULL; i++)
			if((e = best(fams[i], px, bold, italic)) != NULL)
				return e;
		return NULL;
	}
	/* a pattern family: the nearest of everything that matches it */
	e = NULL;
	for(i = 0; i < nfents; i++)
		if(matches(name, &fents[i])
		&& (e == NULL || abs(fents[i].height - px) < abs(e->height - px)))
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
	return e != NULL ? strdup(e->path) : NULL;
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

/*
 * XListFonts: the synthesized names that match, at most max.  "fixed" and
 * "variable" are listed too when they match the pattern and resolve, as X's
 * own aliases are.  The list is one malloc'd block of pointers, each string
 * its own allocation, freed by xs_freefontnames.
 */
char**
xs_listfonts(const char *pat, int max, int *count)
{
	char **v;
	int n, i;
	static char *coreal[] = { "fixed", "variable", NULL };

	*count = 0;
	if(pat == NULL || max <= 0)
		return NULL;
	scan();
	v = malloc((2 * nfents + 3) * sizeof *v);
	if(v == NULL)
		return NULL;
	n = 0;
	for(i = 0; coreal[i] != NULL && n < max; i++)
		if(glob(pat, coreal[i]) && lookup(coreal[i]) != NULL)
			v[n++] = strdup(coreal[i]);
	for(i = 0; i < nfents && n < max; i++)
		if(matches(pat, &fents[i])){
			if(charsetok(pat, fents[i].xlfd))
				v[n++] = strdup(fents[i].xlfd);
			if(n < max && charsetok(pat, fents[i].xlfd16))
				v[n++] = strdup(fents[i].xlfd16);
		}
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
	char f[NFIELD][64];

	if(name == NULL)
		return NULL;
	e = lookup(name);
	if(e == NULL)
		return NULL;
	if(fields(name, f) && strncasecmp(f[NFIELD-2], "iso10646", 8) == 0)
		return e->xlfd16;
	return e->xlfd;
}
