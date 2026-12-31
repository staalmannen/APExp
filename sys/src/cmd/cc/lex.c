#include	"cc.h"
#include	"y.tab.h"

#ifndef	CPP
#define	CPP	"/bin/cpp"
#endif

/*
 * known debug flags
 * flags without a description may be exclusive to certain architectures
 *	-.		Inhibit search for includes in source directory
 *	-0		R0ISZERO - qc
 *	-4
 *	-8
 *	-<

 *	-A		!B
 *	-B		non ANSI
 *	-C
 *	-D name		define
 *	-F		format specification check
 *	-G
 *	-H
 *	-I path		include
 *	-L		print every NAME symbol
 *	-M		constant multiplication
 *	-N
 *	-P		peephole
 *	-Q
 *	-R		print registerization
 *	-S		print assembly
 *	-T
 *	-V		enable void* conversion warnings
 *	-W
 *	-X		abort on error
 *	-Y
 *	-Z		pickle

 *	-a		acid declaration output
 *	-c		print const if
 *	-d		print declarations
 *	-e
 *	-f
 *	-g
 *	-h
 *	-i		print initialization
 *	-l		generate little-endian code
 *	-m		print add/sub/mul trees
 *	-n		print acid to file (%.c=%.acid) (with -a or -aa)
 *	-o file		output file
 *	-p		use standard cpp ANSI preprocessor (not on windows)
 *	-s		print structure offsets (with -a or -aa)
 *	-t		print type trees
 *	-v		verbose printing
 *	-w		print warnings
 *	-x
 *	-y
 */

void
main(int argc, char *argv[])
{
	char **defs, *p;
	int nproc, nout, status, i, c, ndef;

	memset(debug, 0, sizeof(debug));
	tinit();
	cinit();
	ginit();
	arginit();

	profileflg = 1;	/* #pragma can turn it off */
	tufield = simplet((Spec){(1L<<tfield->etype) | BUNSIGNED, 0});
	defs = 0;
	ndef = 0;
	outfile = 0;
	include[ninclude++] = ".";
	ARGBEGIN {
	default:
		c = ARGC();
		if(c >= 0 && c < sizeof(debug))
			debug[c]++;
		break;

	case 'l':			/* for little-endian mips */
		if(thechar != 'v'){
			print("can only use -l with vc");
			errorexit();
		}
		thechar = '0';
		thestring = "spim";
		break;

	case 'o':
		outfile = ARGF();
		break;

	case 'J':			/* conforming struct layout; see cc.h */
		conformalign = 1;
		/*
		 * And SAY SO to the source being compiled. A layout flag
		 * that a stale compiler silently ignores -- `pcc' drops an
		 * unnamed flag, and `6c' turns an unknown letter into
		 * debug['J'] -- produces a run indistinguishable from one
		 * where the flag worked and changed nothing. *A null result
		 * with two explanations is not a measurement*, which is the
		 * rule `_ttymark' and `_getcwdmark' already exist for; this
		 * is the same idiom for a COMPILER rather than a library.
		 *
		 * AND IT HAS TO GO IN `defs[]', NOT ONLY THROUGH
		 * dodefine(). `compile()' FORKS AN EXTERNAL cpp and hands
		 * it `-D%s' for each entry of `defs[]' (lex.c:289), so a
		 * macro defined here in `cc's own symbol table is not seen
		 * by the preprocessor that actually runs. The first version
		 * called dodefine() alone, the macro was invisible, and the
		 * test reported `-J NOT in effect' for a flag whose real
		 * state it had not measured -- *an instrument that reports
		 * the ABSENCE of a thing it never had access to*. Both, so
		 * the name is defined whichever preprocessor runs.
		 */
		if((ndef & 15) == 0)
			defs = allocn(defs, ndef*sizeof(defs[0]),
				16*sizeof(defs[0]));
		defs[ndef++] = "__APEXP_CONFORMALIGN__";
		dodefine("__APEXP_CONFORMALIGN__");
		break;

	case 'k':			/* bool, true and false are names, as in 9front's sources */
		slookup("bool")->lexical = LNAME;
		slookup("true")->lexical = LNAME;
		slookup("false")->lexical = LNAME;
		break;

	case 'C':			/* COMDAT: mark TEXT/GLOBL dupok; see cc.h */
		dupokall = 1;
		/*
		 * Both lists, for the reason spelled out under `-J' above:
		 * `compile()' FORKS an external cpp and hands it `-D%s' per
		 * entry of `defs[]', so `dodefine()' alone defines the name
		 * only in `cc's own table and the preprocessor that actually
		 * runs never sees it.
		 */
		if((ndef & 15) == 0)
			defs = allocn(defs, ndef*sizeof(defs[0]),
				16*sizeof(defs[0]));
		defs[ndef++] = "__APEXP_DUPOK__";
		dodefine("__APEXP_DUPOK__");
		break;

	case 'D':
		p = ARGF();
		if(p) {
			if((ndef & 15) == 0)
				defs = allocn(defs, ndef*sizeof(defs[0]), 16*sizeof(defs[0]));
			defs[ndef++] = p;
			dodefine(p);
		}
		break;

	case 'I':
		p = ARGF();
		if(p)
			setinclude(p);
		break;
	} ARGEND
	if(argc < 1 && outfile == 0) {
		print("usage: %Cc [-options] files\n", thechar);
		errorexit();
	}
	if(argc > 1 && systemtype(Windows)){
		print("can't compile multiple files on windows\n");
		errorexit();
	}
	if(argc > 1 && !systemtype(Windows)) {
		nproc = 1;
		/*
		 * if we're writing acid to standard output, don't compile
		 * concurrently, to avoid interleaving output.
		 */
		if(((!debug['a'] && !debug['Z']) || debug['n']) &&
		    (p = getenv("NPROC")) != nil)
			nproc = atol(p);	/* */
		c = 0;
		nout = 0;
		for(;;) {
			while(nout < nproc && argc > 0) {
				i = myfork();
				if(i < 0) {
					i = mywait(&status);
					if(i < 0) {
						print("cannot create a process\n");
						errorexit();
					}
					if(status)
						c++;
					nout--;
					continue;
				}
				if(i == 0) {
					fprint(2, "%s:\n", *argv);
					if (compile(*argv, defs, ndef))
						errorexit();
					exits(0);
				}
				nout++;
				argc--;
				argv++;
			}
			i = mywait(&status);
			if(i < 0) {
				if(c)
					errorexit();
				exits(0);
			}
			if(status)
				c++;
			nout--;
		}
	}

	if(argc == 0)
		c = compile("stdin", defs, ndef);
	else
		c = compile(argv[0], defs, ndef);

	if(c)
		errorexit();
	exits(0);
}

int
compile(char *file, char **defs, int ndef)
{
	char *ofile, *p, **av;
	int i, c, fd[2], status;
	static int first = 1;

	ofile = strdup(file);
	p = utfrrune(ofile, pathchar());
	if(p) {
		*p++ = 0;
		if(!debug['.'])
			include[0] = strdup(ofile);
	} else
		p = ofile;

	if(outfile == 0) {
		if(p) {
			outfile = p;
			if(p = utfrrune(outfile, '.'))
				if(p[1] == 'c' && p[2] == 0)
					p[0] = 0;
			if(debug['a'] && debug['n'])
				outfile = smprint("%s.acid", outfile);
			else if(debug['Z'] && debug['n'])
				outfile = smprint("%s_pickle.c", outfile);
			else
				outfile = smprint("%s.%C", outfile, thechar);
		} else
			outfile = "/dev/null";
	}

	if(p = getenv("INCLUDE")) {
		setinclude(p);
	} else {
		if(systemtype(Plan9)) {
			setinclude(smprint("/%s/include", thestring));
			setinclude("/sys/include");
		}
	}
	if (first)
		Binit(&diagbuf, 1, OWRITE);
	/*
	 * if we're writing acid to standard output, don't keep scratching
	 * outbuf.
	 */
	if((debug['a'] || debug['Z']) && !debug['n']) {
		if (first) {
			outfile = 0;
			Binit(&outbuf, dup(1, -1), OWRITE);
			dup(2, 1);
		}
	} else {
		c = mycreat(outfile, 0664 | DMTMP);
		if(c < 0) {
			diag(Z, "cannot open %s - %r", outfile);
			outfile = 0;
			errorexit();
		}
		Binit(&outbuf, c, OWRITE);
	}
	newio();
	first = 0;

	/* Use an ANSI preprocessor */
	if(debug['p']) {
		if(systemtype(Windows)) {
			diag(Z, "-p option not supported on windows");
			errorexit();
		}
		if(myaccess(file) < 0) {
			diag(Z, "%s does not exist", file);
			errorexit();
		}
		if(mypipe(fd) < 0) {
			diag(Z, "pipe failed");
			errorexit();
		}
		switch(myfork()) {
		case -1:
			diag(Z, "fork failed");
			errorexit();
		case 0:
			close(fd[0]);
			mydup(fd[1], 1);
			close(fd[1]);

			i = 8+ndef+ninclude;
			av = alloc(i*sizeof(av[0]));

			i = 0;
			av[i++] = CPP;
			av[i++] = "-+";
			if(debug['.'])
				av[i++] = "-.";
			for(c = 0; c < ndef; c++)
				av[i++] = smprint("-D%s", defs[c]);
			for(c = 0; c < ninclude; c++)
				av[i++] = smprint("-I%s", include[c]);
			if(strcmp(file, "stdin") != 0)
				av[i++] = file;
			av[i] = 0;
			if(debug['p'] > 1) {
				for(c = 0; c < i; c++)
					fprint(2, "%s ", av[c]);
				fprint(2, "\n");
			}
			myexec(av[0], av);
			fprint(2, "can't exec C preprocessor %s: %r\n", CPP);
			errorexit();
		default:
			close(fd[1]);
			newfile(file, fd[0]);
			break;
		}
	} else {
		if(strcmp(file, "stdin") == 0)
			newfile(file, 0);
		else
			newfile(file, -1);
	}
	yyparse();
	if(!debug['a'] && !debug['Z'])
		gclean();
	if(nerrors == 0 && mywait(&status) > 0 && status != 0)
		nerrors++;
	return nerrors;
}

void
errorexit(void)
{
	if(outfile)
		remove(outfile);
	exits("error");
}

void
pushio(void)
{
	Io *i;

	i = iostack;
	if(i == I) {
		yyerror("botch in pushio");
		errorexit();
	}
	i->p = fi.p;
	i->c = fi.c;
}

void
newio(void)
{
	Io *i;
	static int pushdepth = 0;

	i = iofree;
	if(i == I) {
		pushdepth++;
		if(pushdepth > 1000) {
			yyerror("macro/io expansion too deep");
			errorexit();
		}
		i = alloc(sizeof(*i));
	} else
		iofree = i->link;
	i->c = 0;
	i->f = -1;
	ionext = i;
}

void
newfile(char *s, int f)
{
	Io *i;

	if(debug['e'])
		print("%L: %s\n", lineno, s);

	i = ionext;
	i->link = iostack;
	iostack = i;
	i->f = f;
	if(f < 0)
		i->f = open(s, 0);
	if(i->f < 0) {
		yyerror("%Cc: %r: %s", thechar, s);
		errorexit();
	}
	fi.c = 0;
	linehist(s, 0);
}

Sym*
slookup(char *s)
{
	strncpy(symb, s, NSYMB);
	if(symb[NSYMB-1] != '\0'){
		yyerror("symbol too long: %s", s);
		errorexit();
	}
	return lookup();
}

Sym*
lookup(void)
{
	Sym *s;
	ulong h;
	char *p;
	int c, n;

	h = 0;
	for(p=symb; *p;) {
		h = h * 3;
		h += *p++;
	}
	n = (p - symb) + 1;
	if((long)h < 0)
		h = ~h;
	h %= NHASH;
	c = symb[0];
	for(s = hash[h]; s != S; s = s->link) {
		if(s->name[0] != c)
			continue;
		if(strcmp(s->name, symb) == 0)
			return s;
	}
	s = alloc(sizeof(*s));
	s->name = alloc(n);
	memmove(s->name, symb, n);

	s->link = hash[h];
	hash[h] = s;
	syminit(s);

	return s;
}

void
syminit(Sym *s)
{
	s->lexical = LNAME;
	s->block = 0;
	s->offset = 0;
	s->alignas_req = 0;
	s->type = T;
	s->suetag = T;
	s->class = CXXX;
	s->aused = 0;
	s->sig = SIGNONE;
}

#define	EOF	(-1)
#define	IGN	(-2)
#define	ESC	(1<<20)

enum
{
	Numdec		= 1<<0,
	Numlong		= 1<<1,
	Numuns		= 1<<2,
	Numvlong	= 1<<3,
	Numflt		= 1<<4,
};


/*
 * C99 hex floating constants: 0x h.hhh p[+-]ddd
 *
 * Plan 9's strtod does not parse these. It reads the leading "0", stops
 * at the 'x', and returns 0.0 -- so every hex float literal in the tree
 * was silently zero, with no diagnostic from anything. The lexer already
 * collects the whole literal into symb; it only ever needed a converter
 * that understands it.
 *
 * What that cost: musl's math tables are written entirely this way, so
 * exp_data.c, log_data.c, log2_data.c and pow_data.c (597 constants)
 * were all-zero, and __rem_pio2.c's pio4 threshold and
 * __rem_pio2_large.c's 0x1p24 scaling with them. It is the reason a
 * "0x1p-120f" added to a result to raise inexact is harmless while a
 * table of coefficients is not.
 *
 * The mantissa is accumulated in a uvlong and stopped at 60 bits, which
 * is more than a double can hold, so every literal short enough to be
 * exactly representable converts exactly. Longer ones truncate rather
 * than round to nearest -- half an ulp, and no constant in the tree is
 * that long.
 */
static int
hexdigit(int c)
{
	if(c >= '0' && c <= '9')
		return c - '0';
	if(c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if(c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static double
hexfloat(char *s)
{
	uvlong m;
	int frac, adj, e, esign, d, dropped;

	s += 2;				/* skip "0x" */
	m = 0;
	frac = 0;
	adj = 0;
	dropped = 0;
	for(; *s; s++) {
		if(*s == '.') {
			frac = 1;
			continue;
		}
		if(*s == 'p' || *s == 'P')
			break;
		d = hexdigit(*s);
		if(d < 0)
			break;
		if(m < ((uvlong)1 << 60)) {
			m = m*16 + d;
			if(frac)
				adj -= 4;	/* digit is below the point */
		} else {
			/*
			 * The mantissa holds more bits than a double can,
			 * so anything further only decides the rounding.
			 * Round to nearest on the first digit dropped.
			 */
			if(!dropped) {
				dropped = 1;
				if(d >= 8)
					m++;
			}
			if(!frac)
				adj += 4;	/* keep the magnitude */
		}
	}
	e = 0;
	esign = 1;
	if(*s == 'p' || *s == 'P') {
		s++;
		if(*s == '+')
			s++;
		else if(*s == '-') {
			esign = -1;
			s++;
		}
		for(; *s >= '0' && *s <= '9'; s++)
			e = e*10 + (*s - '0');
	}
	return ldexp(uv2double(m), e*esign + adj);
}

/*
 * Where an asm is: a statement, for the parser, or the name that a
 * declaration ends in, which is skipped.  yylex() below keeps this.
 */
static	int	asmprev;	/* the token before */
static	int	asmfirst;	/* the first one of the statement */
static	int	asmdepth;	/* of { } */
static	int	asmregd;	/* the statement has "register" */
static	Sym*	asmname;	/* the last name */

static int
isdecltok(int t)
{
	switch(t) {
	case LAUTO: case LCHAR: case LDOUBLE: case LEXTERN: case LFLOAT:
	case LINT: case LLONG: case LREGISTER: case LSHORT: case LSTATIC:
	case LSTRUCT: case LTYPEDEF: case LTYPESTR: case LUNION: case LUNSIGNED:
	case LVOID: case LENUM: case LSIGNED: case LCONSTNT: case LVOLATILE:
	case LRESTRICT: case LINLINE: case LNORET: case LCOMPLEX: case LIMAGINARY:
	case LCOMPLEXF: case LCOMPLEXD: case LTYPEOF: case LTYPEOF_UNQUAL:
	case LBOOL: case LALIGNAS: case LATOMIC: case LATOMICT: case LTYPE:
		return 1;
	}
	return 0;
}

static int
asmstmtpos(void)
{
	if(asmdepth == 0)
		return 0;
	switch(asmprev) {
	case ';': case '{': case '}': case ':': case LELSE: case LDO:
		return 1;
	case ')':
		return !isdecltok(asmfirst);
	}
	return 0;
}

/* plain asm, which kencc's own programs may have as a name */
static int
isplainasm(Sym *s)
{
	if(asmcalls == nil || s->type != T || strcmp(s->name, "asm") != 0)
		return 0;
	if(asmstmtpos())
		return 1;
	return asmprev == LNAME || asmprev == ']' || asmprev == ')' && isdecltok(asmfirst)
		|| asmdepth == 0 && (asmprev == ';' || asmprev == '}' || asmprev == 0);
}

static	long	yylex1(void);

long
yylex(void)
{
	long t;

	t = yylex1();
	if(asmprev == ';' || asmprev == '{' || asmprev == '}' || asmprev == ':' || asmprev == 0
	|| asmprev == LELSE || asmprev == LDO) {
		asmfirst = t;
		asmregd = 0;
	}
	if(t == '{')
		asmdepth++;
	else if(t == '}')
		asmdepth--;
	else if(t == LREGISTER)
		asmregd = 1;
	else if(t == LNAME)
		asmname = yylval.sym;
	asmprev = t;
	return t;
}

static long
yylex1(void)
{
	vlong vv;
	long c, c1, t, w;
	char *cp;
	Rune rune;
	Sym *s;
	static long lasttok;	/* previous token returned, for _Complex combining */
	static long pendtok;	/* one pending token to return before lexing */

	/*
	 * Pending token: used to re-inject a token that was already
	 * consumed as part of a _Complex combination but needs to be
	 * returned separately (e.g. if we decided not to combine).
	 */
	if(pendtok) {
		t = pendtok;
		pendtok = 0;
		lasttok = t;
		return t;
	}

	if(peekc != IGN) {
		c = peekc;
		peekc = IGN;
		goto l1;
	}
l0:
	c = GETC();

l1:
	if(c >= Runeself) {
		/*
		 * extension --
		 *	all multibyte runes are alpha
		 */
		cp = symb;
		goto talph;
	}
	if(isspace(c)) {
		if(c == '\n')
			lineno++;
		goto l0;
	}
	if(isalpha(c)) {
		cp = symb;
		if(c != 'L')
			goto talph;
		*cp++ = c;
		c = GETC();
		if(c == '\'') {
			/* L'x' */
			c = escchar('\'', 1, 0);
			if(c == EOF)
				c = '\'';
			c1 = escchar('\'', 1, 0);
			if(c1 != EOF) {
				yyerror("missing '");
				peekc = c1;
			}
			yylval.vval = convvtox(c, TRUNE);
			return LUCONST;
		}
		if(c == '"') {
			goto caselq;
		}
		goto talph;
	}
	if(isdigit(c))
		goto tnum;
	switch(c)
	{

	case EOF:
		peekc = EOF;
		return -1;

	case '_':
		cp = symb;
		goto talph;

	case '#':
		domacro();
		goto l0;

	case '.':
		c1 = GETC();
		if(c1 == '.'){
			c = GETC();
			if(c == '.')
				return LDOTDOTDOT;
			else
				yyerror(".. instead of ...");
				
		} else if(isdigit(c1)) {
			cp = symb;
			*cp++ = c;
			c = c1;
			c1 = 0;
			goto casedot;
		}
		break;

	case '"':
		strcpy(symb, "\"<string>\"");
		cp = alloc(0);
		c1 = 0;

		/* "..." */
		for(;;) {
			c = escchar('"', 0, 1);
			if(c == EOF)
				break;
			if(c & ESC) {
				cp = allocn(cp, c1, 1);
				cp[c1++] = c;
			} else {
				rune = c;
				c = runelen(rune);
				cp = allocn(cp, c1, c);
				runetochar(cp+c1, &rune);
				c1 += c;
			}
		}
		yylval.sval.l = c1;
		do {
			cp = allocn(cp, c1, 1);
			cp[c1++] = 0;
		} while(c1 & MAXALIGN);
		yylval.sval.s = cp;
		return LSTRING;

	caselq:
		/* L"..." */
		strcpy(symb, "\"L<string>\"");
		cp = alloc(0);
		c1 = 0;
		for(;;) {
			c = escchar('"', 1, 0);
			if(c == EOF)
				break;
			cp = allocn(cp, c1, sizeof(Rune));
			*(Rune*)(cp + c1) = c;
			c1 += sizeof(Rune);
		}
		yylval.sval.l = c1;
		do {
			cp = allocn(cp, c1, sizeof(Rune));
			*(Rune*)(cp + c1) = 0;
			c1 += sizeof(Rune);
		} while(c1 & MAXALIGN);
		yylval.sval.s = cp;
		return LLSTRING;

	case '\'':
		/* '.' */
		c = escchar('\'', 0, 0);
		if(c == EOF)
			c = '\'';
		c1 = escchar('\'', 0, 0);
		if(c1 != EOF) {
			yyerror("missing '");
			peekc = c1;
		}
		vv = c;
		yylval.vval = convvtox(vv, TUCHAR);
		if(yylval.vval != vv)
			yyerror("overflow in character constant: 0x%lx", c);
		else
		if(c & 0x80){
			nearln = lineno;
			warn(Z, "sign-extended character constant");
		}
		yylval.vval = convvtox(vv, TCHAR);
		return LCONST;

	case '/':
		c1 = GETC();
		if(c1 == '*') {
			for(;;) {
				c = getr();
				while(c == '*') {
					c = getr();
					if(c == '/')
						goto l0;
				}
				if(c == EOF) {
					yyerror("eof in comment");
					errorexit();
				}
			}
		}
		if(c1 == '/') {
			for(;;) {
				c = getr();
				if(c == '\n')
					goto l0;
				if(c == EOF) {
					yyerror("eof in comment");
					errorexit();
				}
			}
		}
		if(c1 == '=')
			return LDVE;
		break;

	case '*':
		c1 = GETC();
		if(c1 == '=')
			return LMLE;
		break;

	case '%':
		c1 = GETC();
		if(c1 == '=')
			return LMDE;
		break;

	case '+':
		c1 = GETC();
		if(c1 == '+')
			return LPP;
		if(c1 == '=')
			return LPE;
		break;

	case '-':
		c1 = GETC();
		if(c1 == '-')
			return LMM;
		if(c1 == '=')
			return LME;
		if(c1 == '>')
			return LMG;
		break;

	case '>':
		c1 = GETC();
		if(c1 == '>') {
			c = LRSH;
			c1 = GETC();
			if(c1 == '=')
				return LRSHE;
			break;
		}
		if(c1 == '=')
			return LGE;
		break;

	case '<':
		c1 = GETC();
		if(c1 == '<') {
			c = LLSH;
			c1 = GETC();
			if(c1 == '=')
				return LLSHE;
			break;
		}
		if(c1 == '=')
			return LLE;
		break;

	case '=':
		c1 = GETC();
		if(c1 == '=')
			return LEQ;
		break;

	case '!':
		c1 = GETC();
		if(c1 == '=')
			return LNE;
		break;

	case '&':
		c1 = GETC();
		if(c1 == '&')
			return LANDAND;
		if(c1 == '=')
			return LANDE;
		break;

	case '|':
		c1 = GETC();
		if(c1 == '|')
			return LOROR;
		if(c1 == '=')
			return LORE;
		break;

	case '^':
		c1 = GETC();
		if(c1 == '=')
			return LXORE;
		break;

	case '[':
		/*
		 * C23 [[attributes]]: if we see "[[", swallow everything
		 * up to and including the matching "]]" and re-lex.
		 * Single '[' is returned normally for array indexing.
		 */
		c1 = GETC();
		if(c1 == '[') {
			int brdepth = 1;
			for(;;) {
				c = GETC();
				if(c == EOF) {
					yyerror("unexpected EOF in [[attribute]]");
					break;
				}
				if(c == '\n')
					lineno++;
				else if(c == '[')
					brdepth++;
				else if(c == ']') {
					c = GETC();
					if(c == ']') {
						if(--brdepth == 0)
							break;
					} else {
						unget(c);
					}
				}
			}
			goto l0;	/* re-lex next real token */
		}
		peekc = c1;
		return '[';

	default:
		return c;
	}
	peekc = c1;
	return c;

talph:
	/*
	 * cp is set to symb and some
	 * prefix has been stored
	 */
	for(;;) {
		if(cp >= &symb[NSYMB-UTFmax-1])
			goto toolong;
		if(c >= Runeself) {
			for(c1=0;;) {
				cp[c1++] = c;
				if(fullrune(cp, c1))
					break;
				c = GETC();
			}
			cp += c1;
			c = GETC();
			continue;
		}
		if(!isalnum(c) && c != '_')
			break;
		*cp++ = c;
		c = GETC();
	}
	*cp = 0;
	if(debug['L'])
		print("%L: %s\n", lineno, symb);
	peekc = c;
	s = lookup();
	if(s->macro) {
		newio();
		cp = ionext->b;
		if(macexpand(s, cp, sizeof(ionext->b)-1)){
			pushio();
			ionext->link = iostack;
			iostack = ionext;
			fi.p = cp;
			fi.c = strlen(cp);
			if(peekc != IGN) {
				cp[fi.c++] = peekc;
				cp[fi.c] = 0;
				peekc = IGN;
			}
			/*
			 * We used to goto l0 here, but that could skip
			 * rescanning if peekc was set and then reset.
			 * By going to l0 and ensuring GETC() reads the buffer,
			 * we guarantee deep rescanning.
			 */
			goto l0;
		} else {
			ionext->link = iofree;
			iofree = ionext;
		}
	}
	yylval.sym = s;
	if(s->class == CTYPEDEF || s->class == CTYPESTR)
		return LTYPE;
	/*
	 * GNU __attribute__((...)), __declspec(...), __extension__:
	 * swallow the following parenthesised argument list entirely so
	 * the parser never sees it.  We peek at the next non-space char;
	 * if it is '(' we consume everything up to the matching ')'.
	 * __extension__ takes no arguments; it is simply dropped.
	 *
	 * After consuming we loop back to lex the next real token,
	 * making these constructs completely invisible to the grammar.
	 */
	if(s->lexical == LNAME && (
	    strcmp(s->name, "__attribute__") == 0 ||
	    strcmp(s->name, "__attribute")   == 0 ||
	    strcmp(s->name, "__declspec")    == 0 ||
	    strcmp(s->name, "__extension__") == 0 ||
	    strcmp(s->name, "__asm__")       == 0 ||
	    strcmp(s->name, "__asm")         == 0 ||
	    isplainasm(s))) {
		int ac, depth, asmlike, isgoto;
		char asmstr[16];

		asmlike = strcmp(s->name, "__asm__") == 0
		       || strcmp(s->name, "__asm") == 0
		       || strcmp(s->name, "asm") == 0;
		isgoto = 0;
		asmstr[0] = 0;
		/*
		 * After reading the identifier above, peekc holds the char that
		 * ended the identifier loop (e.g. the first '(' of '((...))').
		 * Consume peekc FIRST so we don't lose it; otherwise GETC reads
		 * the second '(', depth tracking finishes at the inner ')',
		 * and the outer ')' leaks to the parser as a phantom token —
		 * the parser then sees "name(args) ()" and types the function
		 * as "function returning function".
		 */
		if(peekc != IGN) {
			ac = peekc;
			peekc = IGN;
		} else {
			ac = GETC();
		}
		while(ac == ' ' || ac == '\t' || asmlike && ac == '\n') {
			if(ac == '\n')
				lineno++;
			ac = GETC();
		}
		/*
		 * ***`__asm__ __volatile__("")' IS THE COMMON SPELLING AND
		 * NOTHING HERE KNEW THE QUALIFIER.***  GNU's grammar is
		 * `asm [volatile] [inline] [goto] ( ... )', and the loop
		 * below ran straight into `__volatile__', found no `(', and
		 * handed the identifier to the parser -- which called it:
		 *
		 *	zend_gdb.c:59 function not declared: _volatile__
		 *	__jit_debug_register_code: undefined: _volatile__
		 *
		 * at php's LINK, from
		 * `ZEND_API ... __jit_debug_register_code(void)
		 * { __asm__ __volatile__(""); }'.
		 *
		 * An identifier here is not valid C in any other reading --
		 * the construct takes qualifiers and then a parenthesised
		 * argument -- so an unknown one is diagnosed rather than
		 * guessed at.
		 */
		if(asmlike && ac != '(' && (ac == '_' || isalpha(ac))) {
			char qual[32];
			int qn;

			for(;;) {
				qn = 0;
				while(qn < (int)sizeof(qual)-1 &&
				    (ac == '_' || isalnum(ac))) {
					qual[qn++] = ac;
					ac = GETC();
				}
				qual[qn] = 0;
				if(strcmp(qual, "volatile") != 0
				&& strcmp(qual, "__volatile") != 0
				&& strcmp(qual, "__volatile__") != 0
				&& strcmp(qual, "inline") != 0
				&& strcmp(qual, "__inline") != 0
				&& strcmp(qual, "__inline__") != 0
				&& strcmp(qual, "goto") != 0) {
					yyerror("unexpected \"%s\" after %s",
						qual, s->name);
					break;
				}
				if(strcmp(qual, "goto") == 0)
					isgoto = 1;
				while(ac == ' ' || ac == '\t' || ac == '\n') {
					if(ac == '\n')
						lineno++;
					ac = GETC();
				}
				if(!(ac == '_' || isalpha(ac)))
					break;
			}
		}
		if(ac == '(' && asmlike && asmcalls != nil && asmstmtpos()) {
			/* gasm.c */
			if(isgoto)
				yyerror("kencc has no asm goto");
			peekc = ac;
			lasttok = LASM;
			return LASM;
		}
		if(ac == '(') {
			/*
			 * ***SKIPPING AN `__asm__' THAT PRODUCES A VALUE IS
			 * NOT THE SAME AS HAVING NOTHING TO DO, AND IT WAS
			 * SILENT.***
			 *
			 * GNU extended asm names C objects as OUTPUT operands:
			 *
			 *	unsigned bswap(unsigned x) {
			 *		unsigned swapped_bytes;
			 *		__asm__ volatile("bswap %0"
			 *		    : "=r"(swapped_bytes) : "0"(x));
			 *		return swapped_bytes;
			 *	}
			 *
			 * Swallowing that whole leaves `swapped_bytes' never
			 * assigned, and `6c -S' emitted exactly
			 *
			 *	TEXT	bswap+0(SB),0,$16
			 *	MOVL	swapped_bytes+-4(SP),AX
			 *	RET	,
			 *
			 * -- a read of an uninitialised stack slot, returned
			 * as the answer.  **No error, and the only sign was a
			 * `used and not set' warning** in a build log, beside
			 * a `set and not used' for the input operand, which
			 * reads like ordinary dead-code noise.
			 *
			 * *This is the tree's own "a stub that does nothing is
			 * not a platform with nothing to do" family, inside the
			 * compiler.*  An asm with no outputs loses a FENCE,
			 * which is a missed guarantee; an asm with an output
			 * loses the VALUE, which is a wrong answer.  Only the
			 * second is diagnosed, so `__asm__ __volatile__("")'
			 * and `int f(void) __asm__("_f");' are untouched --
			 * neither has a `:' at all.
			 *
			 * It is reachable because **APExp itself defines
			 * `__x86_64__'** (`amd64/include/ape/_apetypes.h:59'),
			 * which is right for every architecture question and is
			 * also how a vendored package picks its x86 inline asm.
			 * libwebp's `BSwap32'/`BSwap64' are that shape, reached
			 * from `lossless.c', `bit_reader_utils.c' and
			 * `bit_writer_utils.c'.
			 *
			 * The rule is deliberately narrow: at depth 1, after
			 * the FIRST `:', a string literal beginning `=' or `+'
			 * is an output constraint.  `asm("..." :: "r"(x))' has
			 * no literal before the second `:' and is allowed.
			 */
			int sawcolon = 0, outseen = 0;

			depth = 1;
			while(depth > 0) {
				ac = GETC();
				if(ac == EOF) {
					/*
					 * The construct's own name, not
					 * `__attribute__' for all six: this
					 * message said `__attribute__' for an
					 * `__asm__' and so named something
					 * the file did not contain.
					 */
					yyerror("unexpected EOF in %s", s->name);
					break;
				}
				if(ac == '\n') {
					lineno++;
					continue;
				}
				if(asmlike && depth == 1 && ac == ':')
					sawcolon++;
				/*
				 * ***A STRING OR CHARACTER LITERAL IS SKIPPED
				 * WHOLE, AND COUNTING PARENS INSIDE ONE IS
				 * WHAT THIS LOOP USED TO DO.***  php's
				 * `main/debug_gdb_scripts.c' is one `__asm__'
				 * holding 1680 lines of `.ascii' directives --
				 * gdb's own python, inlined into a
				 * `.debug_gdb_scripts' section -- and the text
				 * has ONE unmatched `(' in it, so `depth' never
				 * came back to 0 and the whole file was
				 * consumed:
				 *
				 *	<eof> unexpected EOF in __attribute__
				 *
				 * The same hazard is an `__attribute__((
				 * section("a)b") ))' or a `'('' anywhere in an
				 * attribute argument.  *Not php's bug and not
				 * the asm's*: a C scanner may not count
				 * delimiters inside a literal.
				 */
				if(ac == '"' || ac == '\'') {
					int q = ac, first = 1, an = asmstr[0] == 0? 0: -1;

					for(;;) {
						ac = GETC();
						if(an >= 0 && an < (int)sizeof(asmstr)-1 && ac != q && ac != EOF) {
							asmstr[an++] = ac;
							asmstr[an] = 0;
						}
						/*
						 * The constraint's first
						 * character is what says
						 * whether the operand is
						 * written: `=' plain output,
						 * `+' read-write.  Only
						 * between the first and
						 * second `:', which is the
						 * output section.
						 */
						if(first && q == '"'){
							first = 0;
							if(asmlike && depth == 1
							&& sawcolon == 1
							&& (ac == '=' || ac == '+'))
								outseen = 1;
						}
						if(ac == EOF) {
							yyerror("unexpected EOF in %s", s->name);
							break;
						}
						if(ac == '\n') {
							lineno++;
							continue;
						}
						if(ac == '\\') {
							/* the escaped char,
							 * whatever it is, is
							 * not a delimiter */
							ac = GETC();
							if(ac == EOF) {
								yyerror("unexpected EOF in %s", s->name);
								break;
							}
							if(ac == '\n')
								lineno++;
							continue;
						}
						if(ac == q)
							break;
					}
					if(ac == EOF)
						break;
					continue;
				}
				if(ac == '(') depth++;
				else if(ac == ')') depth--;
			}
			/*
			 * Loud, and at the site.  A package reaching this
			 * wants a non-asm arm selected -- every one of these
			 * in the wild has a portable `#else', because the asm
			 * is an optimisation.  See the block above `depth = 1'
			 * for why a warning would not do.
			 */
			if(outseen)
				yyerror("%s with an output operand: kencc does "
				    "not implement GNU extended asm, and "
				    "skipping it would leave the operand unset",
				    s->name);
			/* register long n asm("r10"): for the operands of an asm */
			if(asmlike && asmcalls != nil && asmregd && asmname != S && asmstr[0] != 0) {
				asmname->asmreg = alloc(strlen(asmstr)+1);
				strcpy(asmname->asmreg, asmstr);
				asmname->asmblock = autobn;
			}
			/* Do NOT reset lasttok here: the swallowed keyword is
			 * invisible to the parser, so the previous type keyword
			 * (e.g. LDOUBLE before __asm__("sym") _Complex) must
			 * still be visible for _Complex combining. */
			goto l0;	/* fetch next real token */
		}
		/*
		 * No argument list -- a bare `__extension__'.
		 *
		 * ***THIS USED TO BE `unget(ac); goto l0;' AND THAT LOSES THE
		 * CHARACTER.***  `unget' only sets `peekc', and `l0' is BELOW
		 * the `if(peekc != IGN)' test at the top of `yylex', so the
		 * next `GETC' reads straight past it.  **`__extension__ int
		 * yy;' compiled as `nt yy;'** -- `6c -S' emitted
		 * `GLOBL nt+0(SB)' -- so `__extension__' has been eating the
		 * first character of whatever follows it for as long as it has
		 * been swallowed here.  *Nothing in the tree had used it where
		 * the result was not also a syntax error*, which is why it
		 * surfaced only beside the `__volatile__' fault above.
		 *
		 * `l1' is the same entry point one step later: it lexes the
		 * character already in hand instead of fetching another, which
		 * is the idiom the `__func__' case below already uses.
		 */
		c = ac;
		goto l1;
	}
	/*
	 * C99 __func__ and GCC __FUNCTION__: predefined string literal
	 * containing the current function name. kencc has no tracking of the
	 * current function name at the lex level, so we return an empty string.
	 * This satisfies type-checking (const char[]) without the expense of
	 * tracking function names through the lexer.
	 */
	if(s->lexical == LNAME && (
	    strcmp(s->name, "__func__")     == 0 ||
	    strcmp(s->name, "__FUNCTION__") == 0 ||
	    strcmp(s->name, "__PRETTY_FUNCTION__") == 0)) {
		char *cp;
		int c1;
		cp = alloc(0);
		c1 = 0;
		yylval.sval.l = c1;
		do {
			cp = allocn(cp, c1, 1);
			cp[c1++] = 0;
		} while(c1 & MAXALIGN);
		yylval.sval.s = cp;
		strcpy(symb, "\"\"");
		return LSTRING;
	}
	/*
	 * `_Atomic(' is a type, any other _Atomic a qualifier.
	 * __builtin_* and __atomic_* are names here; see builtin.c.
	 */
	if(s->lexical == LATOMIC) {
		int ac;

		ac = peekc;
		peekc = IGN;
		if(ac == IGN)
			ac = GETC();
		while(ac == ' ' || ac == '\t' || ac == '\n') {
			if(ac == '\n')
				lineno++;
			ac = GETC();
		}
		peekc = ac;
		lasttok = ac == '('? LATOMICT: LATOMIC;
		return lasttok;
	}

	/*
	 * GNU/C11 storage class and visibility qualifiers that Plan 9 ignores.
	 * Drop silently and re-lex the next token.
	 * Reset lasttok so a dropped qualifier cannot spuriously trigger
	 * _Complex combining on the next token.
	 *
	 * "__hidden"/"__visible" and the double-underscore variants are C-reserved
	 * identifiers — always swallow them.  Plain "hidden"/"visible" are common
	 * English words used as struct member names and variable declarators, so
	 * only swallow them in declaration-specifier position: skip the swallow
	 * when the previous token was a type-specifier keyword (char, int, ...),
	 * a typedef/variable name (LNAME), a member-access operator (. or ->),
	 * or a pointer star — all positions where the next identifier is a name,
	 * not an attribute.
	 *
	 * ***THE LIST HAS TO HOLD EVERY TYPE SPECIFIER THAT CAN STAND
	 * IMMEDIATELY BEFORE A DECLARATOR, AND LBOOL WAS MISSING.***
	 * `bool visible;' had `lasttok == LBOOL', which is not in the
	 * list, so `visible' was swallowed as an attribute and the
	 * declaration declared nothing:
	 *
	 *	php_reflection.c:3896 name not declared: visible
	 *
	 * -- php's `ReflectionMethod::setAccessible', whose whole body
	 * is `bool visible;' and a `zend_parse_parameters' of it.  The
	 * same shape in a struct answers `unnamed structure element
	 * must be struct/union', so it is always LOUD; `bool vis;'
	 * compiles, which is what makes the message read as being about
	 * the name rather than the type before it.
	 *
	 * LBOOL is in the grammar's `complex' rule beside LSTRUCT,
	 * LUNION, LENUM and LTYPE -- all four of which ARE listed -- so
	 * the omission was of one member of a set the list already
	 * covered.  LCOMPLEX, LIMAGINARY and the two internal
	 * LCOMPLEXF/LCOMPLEXD that `float _Complex' combines to are the
	 * rest of that set; `_Complex visible;' is exotic and was added
	 * from the same reading rather than from a failure.
	 *
	 * ***AND A NAME THAT IS ALREADY DECLARED IS NEVER AN ATTRIBUTE.***
	 * `lasttok' is only updated for identifiers and keywords, never
	 * for punctuation, so the '(' '=' ... entries above are dead and
	 * every EXPRESSION use was swallowed: Xaw's Text.c has
	 * `Boolean visible;' (declared, LTYPE before it) and then
	 * `if ((visible = ...))' -- lasttok LIF -- and `return (visible);'
	 * -- lasttok LRETURN -- answering `syntax error, last name:
	 * visible'.  `s->type != T' means the name has a declaration in
	 * scope, which no GNU attribute ever has, so it is a name.
	 */
#define indeclname(t) \
	((t)=='.' || (t)==LMG || (t)=='*' || (t)==',' || (t)=='(' || (t)==')' || \
	 (t)=='[' || (t)=='=' || (t)=='&' || (t)=='|' || (t)=='^' || \
	 (t)==LCHAR || (t)==LINT || (t)==LFLOAT || (t)==LDOUBLE || \
	 (t)==LLONG || (t)==LSHORT || (t)==LUNSIGNED || (t)==LSIGNED || \
	 (t)==LVOID || (t)==LTYPE || (t)==LTYPESTR || (t)==LSTRUCT || \
	 (t)==LUNION || (t)==LENUM || (t)==LNAME || (t)==LBOOL || \
	 (t)==LCOMPLEX || (t)==LIMAGINARY || (t)==LCOMPLEXF || \
	 (t)==LCOMPLEXD)
	/*
	 * There is no thread-local storage here.  Dropping the word made one
	 * variable that all threads share, and nothing said so.  gcc makes it an
	 * error for such a target, which is also what a configure has to see.
	 * A program that has one thread can be built with -D__thread= .
	 */
	if(s->lexical == LNAME && (
	    strcmp(s->name, "__thread")      == 0 ||
	    strcmp(s->name, "_Thread_local") == 0)) {
		yyerror("no thread-local storage: %s (all threads would share it)", s->name);
		lasttok = 0;
		if(peekc != IGN) {
			c = peekc;
			peekc = IGN;
			goto l1;
		}
		goto l0;
	}
	if(s->lexical == LNAME && (
	    strcmp(s->name, "__hidden")      == 0 ||
	    strcmp(s->name, "__visible")     == 0 ||
	    strcmp(s->name, "__used")        == 0 ||
	    strcmp(s->name, "__leaf__")      == 0 ||
	    strcmp(s->name, "__pure__")      == 0 ||
	    strcmp(s->name, "__nonnull__")   == 0 ||
	    (!indeclname(lasttok) && s->type == T && (
	        strcmp(s->name, "hidden")    == 0 ||
	        strcmp(s->name, "visible")   == 0)))) {
#undef indeclname
		lasttok = 0;
		/*
		 * talph set peekc to the first char after the identifier.
		 * goto l0 bypasses the peekc check at the top of yylex,
		 * which would lose that character.  Consume it via l1 instead.
		 */
		if(peekc != IGN) {
			c = peekc;
			peekc = IGN;
			goto l1;
		}
		goto l0;
	}
	/*
	 * _Complex combining: when we see LCOMPLEX or LIMAGINARY, check what
	 * the previous token was.  If it was a float/double/long type keyword,
	 * combine them into a single LCOMPLEXF or LCOMPLEXD token, consuming
	 * the _Complex keyword silently.  This avoids multi-token grammar rules
	 * like "LLONG LDOUBLE LCOMPLEX" which cause shift/reduce conflicts.
	 *
	 * Cases handled:
	 *   float _Complex        -> LCOMPLEXF  (lasttok == LFLOAT)
	 *   double _Complex       -> LCOMPLEXD  (lasttok == LDOUBLE)
	 *   long _Complex         -> LCOMPLEXD  (lasttok == LLONG)
	 *   long double _Complex  -> LCOMPLEXD  (lasttok == LDOUBLE, before that LLONG)
	 *                           The "long double" -> LDOUBLE path via simplet()
	 *                           means lasttok will be LDOUBLE when _Complex arrives.
	 *
	 * For "_Complex float" / "_Complex double" (prefix form), the grammar
	 * rules "LCOMPLEX LFLOAT" / "LCOMPLEX LDOUBLE" handle them; we do not
	 * combine those here (lasttok won't be a type keyword when _Complex is first).
	 */
	if(s->lexical == LCOMPLEX || s->lexical == LIMAGINARY) {
		if(lasttok == LFLOAT) {
			lasttok = LCOMPLEXF;
			return LCOMPLEXF;
		}
		if(lasttok == LDOUBLE || lasttok == LLONG) {
			lasttok = LCOMPLEXD;
			return LCOMPLEXD;
		}
		/* prefix form: _Complex appears before the type word; return as-is */
		lasttok = s->lexical;
		return s->lexical;
	}
	/*
	 * C23 `true' and `false' are the only keywords whose token
	 * carries a VALUE, and the keyword table has nowhere to put one
	 * (see the note beside them in itab). Supply it here, or the
	 * grammar reads whatever `yylval.sym = s' left in the union
	 * above -- which is a pointer, not 0 or 1.
	 *
	 * WHAT THAT COST, because it was silent and it was not small:
	 * libvterm's VT parser clears its escape flag with
	 * `vt->parser.in_esc = false;' in one place and
	 * `vt->parser.in_esc = 0;' in another. The second worked and the
	 * first did not, so the parser never left escape state after
	 * `ESC [' -- every CSI sequence consumed exactly three bytes and
	 * printed the rest, and a terminal under vts showed `2004h' on
	 * screen instead of turning on bracketed paste. Measured by
	 * sys/src/cmd2/vts/test/vtparse-probe.c (nine sequences) and
	 * localised to this one store by vtlayout-probe.c.
	 *
	 * NOT bit-field-specific and NOT libvterm-specific: every
	 * `x = false', `return true;' and `== false' in every NATIVE C23
	 * program had the same junk. APE code was unaffected only
	 * because APE's <stdbool.h> #defines them to 1 and 0, so the
	 * preprocessor answered before the lexer could get it wrong --
	 * which is also why no test under sys/lib/tests could catch it.
	 */
	if(s->lexical == LCONST){
		yylval.vval = strcmp(s->name, "true") == 0;
		if(s->name[0] == '_')
			yylval.vval = atomorder(s->name);
		lasttok = LCONST;
		return LCONST;
	}
	lasttok = s->lexical;
	return s->lexical;

tnum:
	c1 = 0;
	cp = symb;
	vv = 0;
	if(c != '0') {
		c1 |= Numdec;
		for(;;) {
			if(c == '\'') { c = GETC(); continue; }	/* C23 digit separator */
			if(!isdigit(c))
				goto dc;

			vv = vv*10 + c-'0';
			if(cp >= &symb[NSYMB-1])
				goto toolong;
			*cp++ = c;
			c = GETC();
		}
	}
	*cp++ = c;
	c = GETC();
	if(c == 'x' || c == 'X')
		for(;;) {
			if(cp >= &symb[NSYMB-1])
				goto toolong;
			*cp++ = c;
			c = GETC();
			if(c == '\'') continue;			/* C23 digit separator */
			if(isdigit(c)){
				vv = vv*16 + c-'0';
				continue;
			}
			if(c >= 'a' && c <= 'f'){
				vv = vv*16 + c + 10 - 'a';
				continue;
			}
			if(c >= 'A' && c <= 'F'){
				vv = vv*16 + c + 10 - 'A';
				continue;
			}
			if(cp == symb+2)
				yyerror("malformed hex constant");
			if(c == '.')
				goto casedothex;
			if(c == 'p' || c == 'P')
				goto casep;
			goto ncu;
		}
	if(c == 'b' || c == 'B')
		for(;;) {
			if(cp >= &symb[NSYMB-1])
				goto toolong;
			*cp++ = c;
			c = GETC();
			if(c == '\'') continue;			/* C23 digit separator */
			if(c == '0' || c == '1'){
				vv = vv*2 + c-'0';
				continue;
			}
			if(cp == symb+2)
				yyerror("malformed binary constant");
			goto ncu;
		}
	if(c < '0' || c > '7')
		goto dc;
	for(;;) {
		if(c == '\'') { c = GETC(); continue; }	/* C23 digit separator */
		if(c < '0' || c > '7')
			goto ncu;

		vv = vv*8 + c-'0';
		if(cp >= &symb[NSYMB-1])
			goto toolong;
		*cp++ = c;
		c = GETC();
	}

dc:
	if(c == '.')
		goto casedot;
	if(c == 'e' || c == 'E')
		goto casee;

ncu:
	if((c == 'U' || c == 'u') && !(c1 & Numuns)) {
		c = GETC();
		c1 |= Numuns;
		goto ncu;
	}
	if((c == 'L' || c == 'l') && !(c1 & Numvlong)) {
		c = GETC();
		if(c1 & Numlong)
			c1 |= Numvlong;
		c1 |= Numlong;
		goto ncu;
	}
	*cp = 0;
	peekc = c;

	/*
	 * c99 is silly: decimal constants stay signed,
	 * hex and octal go unsigned before widening.
	 */
	w = 32;
	if((c1 & (Numdec|Numuns)) == Numdec)
		w = 31;
	/*
	 * A SINGLE `L' DOES NOT CAP THE WIDTH.  C99 6.4.4.1 says a
	 * constant suffixed `l'/`L' has the first of long, unsigned
	 * long, long long, unsigned long long IN WHICH ITS VALUE CAN BE
	 * REPRESENTED -- so `L' is a floor on the type, not a ceiling.
	 * This used to widen only when no `L' was written, so an
	 * L-suffixed constant too big for a 32-bit long was silently
	 * truncated (with a warning nobody reads in a 2000-line header).
	 *
	 * It bites here and not on a unix because kencc's long is 32
	 * bits with 64-bit pointers: upstream code written for LP64
	 * spells its 64-bit constants with one L, which is correct
	 * there and arrives here as a value to truncate.  CHICKEN's
	 * chicken.h is where it was found -- `C_STRING_TYPE' and its
	 * thirteen neighbours are 0x0n00000000000000L -- and every one
	 * of them became 0, so runtime.c's two literal-decoding
	 * switches reported `duplicate cases in switch 0'.  The value
	 * in that message is the evidence: all the labels were 0.
	 *
	 * The threshold is the same `w' as for an unsuffixed constant
	 * because long and int are both 32 bits here.
	 */
	if(c1 & Numvlong || (uvlong)vv >= 1ULL<<w){
		if((c1&(Numdec|Numlong|Numvlong)) == Numdec && vv < 1ULL<<32)
			warn(Z, "int constant widened to vlong: %s", symb);
		if((c1 & Numuns) || convvtox(vv, TVLONG) < 0) {
			c = LUVLCONST;
			t = TUVLONG;
			goto nret;
		}
		c = LVLCONST;
		t = TVLONG;
		goto nret;
	}
	if(c1 & Numlong) {
		if((c1 & Numuns) || convvtox(vv, TLONG) < 0) {
			c = LULCONST;
			t = TULONG;
			goto nret;
		}
		c = LLCONST;
		t = TLONG;
		goto nret;
	}
	if((c1 & Numuns) || convvtox(vv, TINT) < 0) {
		c = LUCONST;
		t = TUINT;
		goto nret;
	}
	c = LCONST;
	t = TINT;
	goto nret;

nret:
	yylval.vval = convvtox(vv, t);
	if(yylval.vval != vv){
		nearln = lineno;
		warn(Z, "truncated constant: %T %s", types[t], symb);
	}
	return c;

casedothex:
	/* collect optional hex fractional digits after '.' in a hex float */
	for(;;) {
		if(cp >= &symb[NSYMB-1])
			goto toolong;
		*cp++ = c;
		c = GETC();
		if(c == '\'') { c = GETC(); continue; }	/* C23 digit separator */
		if(!isdigit(c) && !(c >= 'a' && c <= 'f') && !(c >= 'A' && c <= 'F'))
			break;
	}
	if(c != 'p' && c != 'P')
		yyerror("hex float constant requires binary exponent (p or P)");

casep:
	/* binary exponent for C99 hex float: p[+-]?[0-9]+ */
	if(cp >= &symb[NSYMB-2])
		goto toolong;
	*cp++ = 'p';
	c = GETC();
	if(c == '+' || c == '-') {
		if(cp >= &symb[NSYMB-1])
			goto toolong;
		*cp++ = c;
		c = GETC();
	}
	if(!isdigit(c))
		yyerror("malformed hex float constant exponent");
	while(isdigit(c)) {
		if(c == '\'') { c = GETC(); continue; }	/* C23 digit separator */
		if(cp >= &symb[NSYMB-1])
			goto toolong;
		*cp++ = c;
		c = GETC();
	}
	goto caseout;

casedot:
	for(;;) {
		if(cp >= &symb[NSYMB-1])
			goto toolong;
		*cp++ = c;
		c = GETC();
		if(c == '\'') { c = GETC(); continue; }	/* C23 digit separator */
		if(!isdigit(c))
			break;
	}
	if(c != 'e' && c != 'E')
		goto caseout;

casee:
	if(cp >= &symb[NSYMB-2])
		goto toolong;
	*cp++ = 'e';
	c = GETC();
	if(c == '+' || c == '-') {
		*cp++ = c;
		c = GETC();
	}
	if(!isdigit(c))
		yyerror("malformed fp constant exponent");
	while(isdigit(c)) {
		if(c == '\'') { c = GETC(); continue; }	/* C23 digit separator */
		if(cp >= &symb[NSYMB-1])
			goto toolong;
		*cp++ = c;
		c = GETC();
	}

caseout:
	if(c == 'L' || c == 'l') {
		c = GETC();
		c1 |= Numlong;
	} else
	if(c == 'F' || c == 'f') {
		c = GETC();
		c1 |= Numflt;
	}
	*cp = 0;
	peekc = c;
	if(symb[0] == '0' && (symb[1] == 'x' || symb[1] == 'X'))
		yylval.dval = hexfloat(symb);
	else
		yylval.dval = strtod(symb, nil);
	if(isInf(yylval.dval, 1) || isInf(yylval.dval, -1)) {
		yyerror("overflow in float constant");
		yylval.dval = 0;
	}
	if(c1 & Numflt)
		return LFCONST;
	return LDCONST;

toolong:
	yyerror("token too long: %.*s...", utfnlen(symb, cp-symb), symb);
	errorexit();
	return -1;
}

int
getc(void)
{
	int c;

	if(peekc != IGN) {
		c = peekc;
		peekc = IGN;
	} else
		c = GETC();
	if(c == '\n')
		lineno++;
	if(c == EOF) {
		yyerror("End of file");
		errorexit();
	}
	return c;
}

long
getr(void)
{
	int c, i;
	char str[UTFmax+1];
	Rune rune;


	c = getc();
	if(c < Runeself)
		return c;
	i = 0;
	str[i++] = c;

loop:
	c = getc();
	str[i++] = c;
	if(!fullrune(str, i))
		goto loop;
	c = chartorune(&rune, str);
	if(rune == Runeerror && c == 1) {
		nearln = lineno;
		diag(Z, "illegal rune in string");
		for(c=0; c<i; c++)
			print(" %.2x", *(uchar*)(str+c));
		print("\n");
	}
	return rune;
}

int
getnsc(void)
{
	int c;

	if(peekc != IGN) {
		c = peekc;
		peekc = IGN;
	} else
		c = GETC();
	for(;;) {
		if(c >= Runeself || !isspace(c))
			return c;
		if(c == '\n') {
			lineno++;
			return c;
		}
		c = GETC();
	}
}

void
unget(int c)
{

	peekc = c;
	if(c == '\n')
		lineno--;
}

long
escchar(long e, int longflg, int escflg)
{
	long c, l;
	int i;

loop:
	c = getr();
	if(c == '\n') {
		yyerror("newline in string");
		return EOF;
	}
	if(c != '\\') {
		if(c == e)
			c = EOF;
		return c;
	}
	c = getr();
	if(c == 'x') {
		/*
		 * note this is not ansi,
		 * supposed to only accept 2 hex
		 */
		i = 2;
		if(longflg)
			i = 6;
		l = 0;
		for(; i>0; i--) {
			c = getc();
			if(c >= '0' && c <= '9') {
				l = l*16 + c-'0';
				continue;
			}
			if(c >= 'a' && c <= 'f') {
				l = l*16 + c-'a' + 10;
				continue;
			}
			if(c >= 'A' && c <= 'F') {
				l = l*16 + c-'A' + 10;
				continue;
			}
			unget(c);
			break;
		}
		if(escflg)
			l |= ESC;
		return l;
	}
	if(c >= '0' && c <= '7') {
		/*
		 * note this is not ansi,
		 * supposed to only accept 3 oct
		 */
		i = 2;
		if(longflg)
			i = 6;
		l = c - '0';
		for(; i>0; i--) {
			c = getc();
			if(c >= '0' && c <= '7') {
				l = l*8 + c-'0';
				continue;
			}
			unget(c);
		}
		if(escflg)
			l |= ESC;
		return l;
	}
	switch(c)
	{
	case '\n':	goto loop;
	case 'n':	return '\n';
	case 't':	return '\t';
	case 'b':	return '\b';
	case 'r':	return '\r';
	case 'f':	return '\f';
	case 'a':	return '\a';
	case 'v':	return '\v';
	case 'e':	/* GNU: ESC. It was the letter, and php counted every e */
	case 'E':	return 033;
	case 'u':
	case 'U':
		/*
		 * C99 §6.4.3 universal character names: \uXXXX and \UXXXXXXXX.
		 * Read exactly 4 (u) or 8 (U) mandatory hex digits.
		 * The resulting code point is returned as a Rune; the caller's
		 * runetochar() encodes it as UTF-8 (Plan9 is natively UTF-8).
		 */
		{
			int ndigs = (c == 'u') ? 4 : 8;
			long cp = 0;
			for(i = 0; i < ndigs; i++) {
				c = GETC();
				if(c >= '0' && c <= '9')
					cp = cp*16 + c-'0';
				else if(c >= 'a' && c <= 'f')
					cp = cp*16 + c-'a'+10;
				else if(c >= 'A' && c <= 'F')
					cp = cp*16 + c-'A'+10;
				else {
					yyerror("invalid universal character name");
					unget(c);
					return Runeerror;
				}
			}
			/* C99: \u0000-\u009F (except \u0024, \u0040, \u0060) are
			 * reserved; reject surrogates and code points > U+10FFFF. */
			if(cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
				yyerror("universal character name out of range");
				return Runeerror;
			}
			return cp;
		}
	}
return c;
}

struct
{
	char	*name;
	ushort	lexical;
	ushort	type;
} itab[] =
{
	"auto",		LAUTO,		0,
	"break",	LBREAK,		0,
	"case",		LCASE,		0,
	"char",		LCHAR,		TCHAR,
	"const",	LCONSTNT,	0,
	"continue",	LCONTINUE,	0,
	"default",	LDEFAULT,	0,
	"do",		LDO,		0,
	"double",	LDOUBLE,	TDOUBLE,
	"else",		LELSE,		0,
	"enum",		LENUM,		0,
	"extern",	LEXTERN,	0,
	"float",	LFLOAT,		TFLOAT,
	"for",		LFOR,		0,
	"goto",		LGOTO,		0,
	"if",		LIF,		0,
	"inline",	LINLINE,	0,
	"int",		LINT,		TINT,
	"long",		LLONG,		TLONG,
	"_Noreturn",	LNORET,		0,
	"register",	LREGISTER,	0,
	"restrict",	LRESTRICT,	0,
	"return",	LRETURN,	0,
	"SET",		LSET,		0,
	"short",	LSHORT,		TSHORT,
	"signed",	LSIGNED,	0,
	"signof",	LSIGNOF,	0,
	"sizeof",	LSIZEOF,	0,
	"static",	LSTATIC,	0,
	"struct",	LSTRUCT,	0,
	"switch",	LSWITCH,	0,
	"typedef",	LTYPEDEF,	0,
	"typestr",	LTYPESTR,	0,
	"union",	LUNION,		0,
	"unsigned",	LUNSIGNED,	0,
	"USED",		LUSED,		0,
	"void",		LVOID,		TVOID,
	"volatile",	LVOLATILE,	0,
	"while",	LWHILE,		0,

	/*
	 * GNU / C99 compatibility aliases.
	 * Double-underscore spellings map to the same token as their
	 * standard counterparts so the grammar needs no changes.
	 */

	/* restrict aliases */
	"__restrict",		LRESTRICT,	0,
	"__restrict__",		LRESTRICT,	0,

	/* inline aliases */
	"__inline",		LINLINE,	0,
	"__inline__",		LINLINE,	0,

	/* C11 _Generic type-generic selection expression */
	"_Generic",		LGENERIC,	0,
	"_Atomic",		LATOMIC,	0,
	"__ATOMIC_RELAXED",	LCONST,		0,	/* atomorder() */
	"__ATOMIC_CONSUME",	LCONST,		0,
	"__ATOMIC_ACQUIRE",	LCONST,		0,
	"__ATOMIC_RELEASE",	LCONST,		0,
	"__ATOMIC_ACQ_REL",	LCONST,		0,
	"__ATOMIC_SEQ_CST",	LCONST,		0,
	"__builtin_types_compatible_p",	LBCOMPAT,	0,
	"__builtin_offsetof",	LBOFFSETOF,	0,

	/* C23 nullptr: null pointer constant — proper token, handled in cc.y pexpr */
	"nullptr",		LNULLPTR,	0,

	/* C11 _Static_assert / C23 static_assert */
	"_Static_assert",	LSTATICASSERT,	0,
	"static_assert",	LSTATICASSERT,	0,

	"__noreturn__",		LNORET,		0,

	/* const/volatile/signed aliases - map to existing qualifier tokens */
	"__const",		LCONSTNT,	0,
	"__const__",		LCONSTNT,	0,
	"__volatile",		LVOLATILE,	0,
	"__volatile__",		LVOLATILE,	0,
	"__signed",		LSIGNED,	0,
	"__signed__",		LSIGNED,	0,

	/*
	 * _Bool (C99) and bool (C23). Its own token rather than LCHAR:
	 * the grammar's "tname: LCHAR" yields BCHAR, so these used to
	 * declare a plain signed char, and a conversion to one truncates
	 * where C99 6.3.1.2 requires a comparison against zero. LBOOL
	 * reduces to typebool, and com.c normalises conversions to it.
	 */
	"_Bool",		LBOOL,		0,
	"bool",			LBOOL,		0,

	/*
	 * C23 true and false. THEIR VALUE CANNOT LIVE IN THIS TABLE --
	 * the third column is `ushort type', an index into types[] that
	 * lexinit() applies as `s->type = types[...]'. It is not a value
	 * and never was.
	 *
	 * They were written here as `1' and `0' as though it were one.
	 * `true' therefore set s->type = types[1] (nonsense, though
	 * harmless on a keyword symbol) and `false' set nothing, and
	 * NEITHER set yylval.vval -- which is what the grammar reads for
	 * LCONST (cc.y: `$$->vconst = $1'). yylex had already done
	 * `yylval.sym = s', and sym and vval are the same union member,
	 * so both keywords arrived carrying junk.
	 *
	 * The value is supplied in yylex() instead; see the LCONST arm
	 * there. Zero here means "no type", which is correct.
	 */
	"true",			LCONST,		0,
	"false",		LCONST,		0,

	/*
	 * __attribute__((...)) and __declspec(...):
	 * These are registered as LNAME so lookup() returns them as
	 * ordinary identifiers.  The yylex() function detects them by
	 * name after lookup and swallows the following argument list,
	 * making them completely transparent to the parser.
	 *
	 * __extension__ is a no-op marker; same treatment.
	 */
	"__attribute__",	LNAME,		0,
	"__attribute",		LNAME,		0,
	"__declspec",		LNAME,		0,
	"__extension__",	LNAME,		0,

	/*
	 * __asm__ / __asm: inline assembly specifier used as a
	 * function or variable qualifier, e.g.:
	 *   int foo(void) __asm__("_foo");
	 *   extern int errno __asm__("errno");
	 * Registered as LNAME; yylex() swallows the argument list.
	 * Note: bare "asm" is NOT listed here — it may be used as an
	 * identifier in C89 code and must not be treated as a keyword.
	 */
	"__asm",		LNAME,		0,
	"__asm__",		LNAME,		0,

	/*
	 * __thread / _Thread_local: thread-local storage class.
	 * There is none: yylex() reports it.
	 */
	"__thread",		LNAME,		0,
	"_Thread_local",	LNAME,		0,

	/*
	 * typeof / __typeof__ / __typeof: C23/GCC type-of extension.
	 * Returns LTYPEOF token; the grammar handles the argument list.
	 * "typeof" is the C23 standard spelling.
	 * "__typeof__" / "__typeof" are the GCC spellings.
	 * Previously these were swallowed as LNAME (broken); now properly parsed.
	 */
	"typeof",		LTYPEOF,	0,
	"typeof_unqual",	LTYPEOF_UNQUAL,	0,	/* C23: like typeof but strips qualifiers */
	"__typeof",		LTYPEOF,	0,
	"__typeof__",		LTYPEOF,	0,

	/*
	 * _Alignof / __alignof__ / __alignof: C11/GCC alignment query.
	 * Returns LALIGNOF token; grammar produces compile-time constant.
	 * Previously swallowed (broken); now properly parsed.
	 * "alignof" is the C23 standard spelling (no underscore).
	 */
	"_Alignof",		LALIGNOF,	0,
	"alignof",		LALIGNOF,	0,
	"__alignof__",		LALIGNOF,	0,
	"__alignof",		LALIGNOF,	0,

	/* _Alignas / alignas: C11/C23 alignment specifier.  Layout effect. */
	"_Alignas",		LALIGNAS,	0,
	"alignas",		LALIGNAS,	0,

	/*
	 * GNU visibility / linkage hints.
	 * These appear as function/variable attributes.  When used as
	 * plain identifiers (not inside __attribute__) they are harmless
	 * LNAME tokens the parser ignores in declaration-specifier position.
	 */
	"hidden",		LNAME,		0,
	"visible",		LNAME,		0,
	"__hidden",		LNAME,		0,
	"__visible",		LNAME,		0,
	"__used",		LNAME,		0,
	"__leaf__",		LNAME,		0,
	"__pure__",		LNAME,		0,
	"__nonnull__",		LNAME,		0,

	/*
	 * C99 _Complex and _Imaginary.
	 * Also accept GCC's __complex__ spelling.
	 */
	"_Complex",		LCOMPLEX,	0,
	"__complex__",		LCOMPLEX,	0,
	"_Imaginary",		LIMAGINARY,	0,

	0
};

void
cinit(void)
{
	Sym *s;
	int i;
	Type *t;

	nerrors = 0;
	lineno = 1;
	iostack = I;
	iofree = I;
	peekc = IGN;

	types[TXXX] = T;
	types[TCHAR] = typ(TCHAR, T);
	types[TUCHAR] = typ(TUCHAR, T);
	types[TSHORT] = typ(TSHORT, T);
	types[TUSHORT] = typ(TUSHORT, T);
	types[TINT] = typ(TINT, T);
	types[TUINT] = typ(TUINT, T);
	types[TLONG] = typ(TLONG, T);
	types[TULONG] = typ(TULONG, T);
	types[TVLONG] = typ(TVLONG, T);
	types[TUVLONG] = typ(TUVLONG, T);
	types[TFLOAT] = typ(TFLOAT, T);
	types[TDOUBLE] = typ(TDOUBLE, T);
	types[TVOID] = typ(TVOID, T);
	types[TENUM] = typ(TENUM, T);
	types[TFUNC] = typ(TFUNC, types[TINT]);
	types[TIND] = typ(TIND, types[TVOID]);

	/*
	 * bool has unsigned char's representation, width and alignment,
	 * but is a distinct Type object: see the note in cc.h.
	 */
	typebool = typ(TUCHAR, T);
	typebool->isbool = 1;

	for(i=0; i<NHASH; i++)
		hash[i] = S;
	for(i=0; itab[i].name; i++) {
		s = slookup(itab[i].name);
		s->lexical = itab[i].lexical;
		if(itab[i].type != 0)
			s->type = types[itab[i].type];
	}
	blockno = 0;
	autobn = 0;
	autoffset = 0;

	t = typ(TARRAY, types[TCHAR]);
	t->width = 0;
	symstring = slookup(".string");
	symstring->class = CSTATIC;
	symstring->type = t;

	t = typ(TARRAY, types[TCHAR]);
	t->width = 0;

	nodproto = new(OPROTO, Z, Z);
	dclstack = D;

	pathname = allocn(pathname, 0, 100);
	if(mygetwd(pathname, 99) == 0) {
		pathname = allocn(pathname, 100, 900);
		if(mygetwd(pathname, 999) == 0)
			strcpy(pathname, "/???");
	}

	fmtinstall('O', Oconv);
	fmtinstall('T', Tconv);
	fmtinstall('F', FNconv);
	fmtinstall('L', Lconv);
	fmtinstall('Q', Qconv);
	fmtinstall('|', VBconv);
}

int
filbuf(void)
{
	Io *i;

loop:
	i = iostack;
	if(i == I)
		return EOF;
	if(i->f < 0)
		goto pop;
	fi.c = read(i->f, i->b, BUFSIZ) - 1;
	if(fi.c < 0) {
		close(i->f);
		linehist(0, 0);
		goto pop;
	}
	fi.p = i->b + 1;
	return i->b[0] & 0xff;

pop:
	iostack = i->link;
	i->link = iofree;
	iofree = i;
	i = iostack;
	if(i == I)
		return EOF;
	fi.p = i->p;
	fi.c = i->c;
	if(--fi.c < 0)
		goto loop;
	return *fi.p++ & 0xff;
}

int
Oconv(Fmt *fp)
{
	int a;

	a = va_arg(fp->args, int);
	if(a < OXXX || a > OEND)
		return fmtprint(fp, "***badO %d***", a);

	return fmtstrcpy(fp, onames[a]);
}

int
Lconv(Fmt *fp)
{
	Hist *h;
	struct
	{
		Hist*	incl;	/* start of this include file */
		long	idel;	/* delta line number to apply to include */
		Hist*	line;	/* start of this #line directive */
		long	ldel;	/* delta line number to apply to #line */
	} a[HISTSZ];
	long l, d;
	int i, n;

	l = va_arg(fp->args, long);
	n = 0;
	for(h = hist; h != H; h = h->link) {
		if(l < h->line)
			break;
		if(h->name) {
			if(h->offset != 0) {		/* #line directive, not #pragma */
				if(n > 0 && n < HISTSZ && h->offset >= 0) {
					a[n-1].line = h;
					a[n-1].ldel = h->line - h->offset + 1;
				}
			} else {
				if(n < HISTSZ) {	/* beginning of file */
					a[n].incl = h;
					a[n].idel = h->line;
					a[n].line = 0;
				}
				n++;
			}
			continue;
		}
		n--;
		if(n > 0 && n < HISTSZ) {
			d = h->line - a[n].incl->line;
			a[n-1].ldel += d;
			a[n-1].idel += d;
		}
	}
	if(n > HISTSZ)
		n = HISTSZ;
	if(n == 0)
		return fmtprint(fp, "<eof>");
	for(i=n-1; i>=0; i--) {
		if(i != n-1) {
			if(fp->flags & ~(FmtWidth|FmtPrec))	/* BUG ROB - was f3 */
				break;
			fmtrune(fp, ' ');
		}
		if(a[i].line)
			fmtprint(fp, "%s:%ld[%s:%ld]",
				a[i].line->name, l-a[i].ldel+1,
				a[i].incl->name, l-a[i].idel+1);
		else
			fmtprint(fp, "%s:%ld",
				a[i].incl->name, l-a[i].idel+1);
		l = a[i].incl->line - 1;	/* now print out start of this file */
	}
	return 0;
}

int
Tconv(Fmt *fp)
{
	Type *t, *t1;
	int et;
	long n;

	t = va_arg(fp->args, Type*);
	while(t != T) {
		if(t->garb&GATOMIC)
			fmtprint(fp, "ATOMIC ");
		if(t->garb&~(GINCOMPLETE|GATOMIC))
			fmtprint(fp, "%s ", gnames[t->garb&~(GINCOMPLETE|GATOMIC)]);
		et = t->etype;
		fmtprint(fp, "%s", tnames[et]);
		if(et == TFUNC && (t1 = t->down) != T) {
			fmtprint(fp, "(%T", t1);
			while((t1 = t1->down) != T)
				fmtprint(fp, ", %T", t1);
			fmtprint(fp, ")");
		}
		if(et == TARRAY) {
			n = t->width;
			if(t->link != T && t->link->width)
				n /= t->link->width;
			fmtprint(fp, "[%ld]", n);
		}
		if(t->nbits)
			fmtprint(fp, " %d:%d", t->shift, t->nbits);
		if(typesu[et]) {
			fmtprint(fp, " %s", t->tag? t->tag->name: "{}");
			break;
		}
		if((t = t->link) == T)
			break;
		fmtrune(fp, ' ');
	}
	return 0;
}

int
FNconv(Fmt *fp)
{
	char *str;
	Node *n;

	n = va_arg(fp->args, Node*);
	str = "<indirect>";
	if(n != Z && (n->op == ONAME || n->op == ODOT || n->op == OELEM))
		str = n->sym->name;
	return fmtstrcpy(fp, str);
}

int
Qconv(Fmt *fp)
{
	Spec s;
	long t, c;
	int i;

	s = va_arg(fp->args, Spec);
	t = s.type;
	c = s.class;
	while(c) {
		i = bitno(c);
		c &= ~(1L << i);
		fmtprint(fp, "%s%s", qcnames[i], (t || c)? " ": "");
	}
	while(t) {
		i = bitno(t);
		t &= ~(1L << i);
		fmtprint(fp, "%s%s", qtnames[i], t? " ": "");
	}
	return 0;
}

int
VBconv(Fmt *fp)
{
	int n, t, pc;

	n = va_arg(fp->args, int);
	pc = 0;	/* BUG: was printcol */
	while(pc < n) {
		t = (pc+4) & ~3;
		if(t <= n) {
			fmtrune(fp, '\t');
			pc = t;
		} else {
			fmtrune(fp, ' ');
			pc++;
		}
	}
	return 0;
}

void
setinclude(char *p)
{
	int i;
	char *e;

	while(*p != 0) {
		e = strchr(p, ' ');
		if(e != 0)
			*e = '\0';

		for(i=1; i < ninclude; i++)
			if(strcmp(p, include[i]) == 0)
				break;

		if(i >= ninclude){
			if(ninclude >= nelem(include)) {
				diag(Z, "ninclude too small %d", nelem(include));
				exits("ninclude");
			}
			include[ninclude++] = p;
		}

		if(e == 0)
			break;
		p = e+1;
	}
}
