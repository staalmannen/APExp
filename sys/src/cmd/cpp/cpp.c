#include <u.h>
#include <libc.h>
#include <stdio.h>
#include "cpp.h"

#define	OUTS	16384
char	outbuf[OUTS];
char	*outp = outbuf;
Source	*cursource;
int	nerrs;
struct	token nltoken = { NL, 0, 0, 0, 1, (uchar*)"\n" };
char	*curtime;
int	incdepth;
int	ifdepth;
int	ifsatisfied[NIF];
int	skipping;

int
main(int argc, char **argv)
{
	Tokenrow tr;
	long t;
	char ebuf[BUFSIZ];

	setbuf(stderr, ebuf);
	t = time(NULL);
	curtime = ctime(t);
	maketokenrow(3, &tr);
	expandlex();
	setup(argc, argv);
	iniths();
	genline();
	process(&tr);
	flushout();
	fflush(stderr);
	if (depfile && deptarget && nerrs==0)
		writedeps();
	exits(nerrs? "errors" : 0);
	return 0;
}

void
process(Tokenrow *trp)
{
	int anymacros = 0;

	for (;;) {
		if (trp->tp >= trp->lp) {
			trp->tp = trp->lp = trp->bp;
			outp = outbuf;
			anymacros |= gettokens(trp, 1);
			trp->tp = trp->bp;
		}
		if (trp->tp->type == END) {
			if (--incdepth>=0) {
				if (cursource->ifdepth)
					error(ERROR,
					 "Unterminated conditional in #include");
				unsetsource();
				cursource->line += cursource->lineinc;
				trp->tp = trp->lp;
				genline();
				continue;
			}
			if (ifdepth)
				error(ERROR, "Unterminated #if/#ifdef/#ifndef");
			break;
		}
		if (trp->tp->type==SHARP) {
			trp->tp += 1;
			control(trp);
		} else if (!skipping && anymacros)
			expandrow(trp, NULL);
		if (skipping)
			setempty(trp);
		puttokens(trp);
		anymacros = 0;
		cursource->line += cursource->lineinc;
		if (cursource->lineinc>1) {
			genline();
		}
	}
}
	
void
control(Tokenrow *trp)
{
	Nlist *np;
	Token *tp;
	Dir *d;
	Once n;

	tp = trp->tp;
	if (tp->type!=NAME) {
		if (tp->type==NUMBER)
			goto kline;
		if (tp->type != NL)
			error(ERROR, "Unidentifiable control line");
		return;			/* else empty line */
	}
	if ((np = lookup(tp, 0))==NULL || (np->flag&ISKW)==0 && !skipping) {
		error(WARNING, "Unknown preprocessor control %t", tp);
		return;
	}
	if (skipping) {
		if ((np->flag&ISKW)==0)
			return;
		switch (np->val) {
		case KENDIF:
			if (--ifdepth<skipping)
				skipping = 0;
			--cursource->ifdepth;
			setempty(trp);
			return;

		case KIFDEF:
		case KIFNDEF:
		case KIF:
			if (++ifdepth >= NIF)
				error(FATAL, "#if too deeply nested");
			++cursource->ifdepth;
			return;

		case KELIF:
		case KELIFDEF:
		case KELIFNDEF:
		case KELSE:
			if (ifdepth<=skipping)
				break;
			return;

		default:
			return;
		}
	}
	switch (np->val) {
	case KDEFINE:
		dodefine(trp);
		break;

	case KUNDEF:
		tp += 1;
		if (tp->type!=NAME || trp->lp - trp->bp != 4) {
			error(ERROR, "Syntax error in #undef");
			break;
		}
		if ((np = lookup(tp, 0))) {
			if (np->flag&ISUNCHANGE) {
				error(ERROR, "#defined token %t can't be undefined", tp);
				return;
			}
			np->flag &= ~ISDEFINED;
		}
		break;

	case KPRAGMA:
		tp += 1;
		if (tp->type!=NAME || tp->len < 4 || memcmp(tp->t, "once", 4) != 0)
			return;
		if (nblocked >= NONCE)
			error(FATAL, "#pragma once list max length exceeded");
		d = dirfstat(cursource->fd);
		if (d == nil)
			error(FATAL, "Out of memory from dirfstat");
		n.qid = d->qid;
		n.type = d->type;
		n.dev = d->dev;
		incblocked[nblocked++] = n;
		free(d);
		break;

	case KIFDEF:
	case KIFNDEF:
	case KIF:
		if (++ifdepth >= NIF)
			error(FATAL, "#if too deeply nested");
		++cursource->ifdepth;
		ifsatisfied[ifdepth] = 0;
		if (eval(trp, np->val))
			ifsatisfied[ifdepth] = 1;
		else
			skipping = ifdepth;
		break;

	case KELIF:
		if (ifdepth==0) {
			error(ERROR, "#elif with no #if");
			return;
		}
		if (ifsatisfied[ifdepth]==2)
			error(ERROR, "#elif after #else");
		/*
		 * Once a group has been selected, the conditions of the
		 * remaining #elif directives are not evaluated (C11
		 * 6.10.1p6). We used to evaluate anyway and discard the
		 * result, which is not merely wasted work: eval()
		 * diagnoses what it reads, so an arm the standard says
		 * is dead still spoke up. c-ctype.h picks ASCII in the
		 * #if and holds the EBCDIC test in the #elif, whose
		 * '\xf0', '\xc1' and friends drew a warning apiece:
		 *
		 *   Character constant taken as not signed
		 *
		 * Reached here with ifsatisfied set means either the
		 * live group is ending (skipping==0) or an earlier arm
		 * already won and we are skipping the rest; both want
		 * skipping and no evaluation.
		 */
		if (ifsatisfied[ifdepth]) {
			skipping = ifdepth;
			break;
		}
		if (eval(trp, np->val)) {
			skipping = 0;
			ifsatisfied[ifdepth] = 1;
		} else
			skipping = ifdepth;
		break;

	case KELIFDEF:
	case KELIFNDEF:
		/* C23 #elifdef/#elifndef: like #elif defined(X)/#elif !defined(X) */
		if (ifdepth==0) {
			error(ERROR, "#elifdef/#elifndef with no #if");
			return;
		}
		if (ifsatisfied[ifdepth]==2)
			error(ERROR, "#elifdef/#elifndef after #else");
		/* dead arm: not evaluated, as for #elif above */
		if (ifsatisfied[ifdepth]) {
			skipping = ifdepth;
			break;
		}
		{
			Nlist *dp;
			int defined;
			trp->tp++;
			if (trp->lp - trp->bp != 4 || trp->tp->type!=NAME) {
				error(ERROR, "Syntax error in #elifdef/#elifndef");
				break;
			}
			dp = lookup(trp->tp, 0);
			defined = dp && (dp->flag&(ISDEFINED|ISMAC));
			if ((np->val==KELIFDEF) == defined) {
				skipping = 0;
				ifsatisfied[ifdepth] = 1;
			} else
				skipping = ifdepth;
		}
		break;

	case KELSE:
		if (ifdepth==0 || cursource->ifdepth==0) {
			error(ERROR, "#else with no #if");
			return;
		}
		if (ifsatisfied[ifdepth]==2)
			error(ERROR, "#else after #else");
		if (trp->lp - trp->bp != 3)
			error(ERROR, "Syntax error in #else");
		skipping = ifsatisfied[ifdepth]? ifdepth: 0;
		ifsatisfied[ifdepth] = 2;
		break;

	case KENDIF:
		if (ifdepth==0 || cursource->ifdepth==0) {
			error(ERROR, "#endif with no #if");
			return;
		}
		--ifdepth;
		--cursource->ifdepth;
		if (trp->lp - trp->bp != 3)
			error(WARNING, "Syntax error in #endif");
		break;

	case KERROR:
		trp->tp = tp+1;
		error(ERROR, "#error directive: %r", trp);
		break;

	case KWARNING:
		trp->tp = tp+1;
		error(WARNING, "#warning directive: %r", trp);
		break;

	case KLINE:
		trp->tp = tp+1;
		expandrow(trp, "<line>");
		tp = trp->bp+2;
	kline:
		/*
		 * ***TRAILING FLAGS ARE GNU LINEMARKERS AND THEY ARE
		 * ACCEPTED NOW.***  The old test was
		 *
		 *	tp+3<trp->lp || (tp+3==trp->lp && (tp+1)->type!=STRING)
		 *
		 * which rejects ANY token after the file name -- so
		 * `# 123 "f.h" 3', what gcc writes when it enters a system
		 * header, was a hard error.  **EDG's C back end writes
		 * exactly that**: `c_gen_be.c:782' starts from the literal
		 * `"#line "', sets `buf[1]' to a SPACE for a gcc-or-clang
		 * target so the directive becomes `# N', and then appends
		 * the system-header flag after the name.  cpfe's output
		 * could not be preprocessed at all, every header switch
		 * costing one error.
		 *
		 * *The flags carry nothing this preprocessor needs* -- 1
		 * enter, 2 return, 3 system header, 4 extern "C" -- so they
		 * are skipped rather than acted on, which is what a
		 * compiler that is not gcc should do with them.
		 *
		 * **The `L' test is kept and is not the precedence slip it
		 * looks like.**  Written out, the old condition was
		 * `(A && B) || C' where C is `*(tp+1)->t=='L'', evaluated
		 * whatever A said; it reads like a misplaced paren and the
		 * EFFECT was right, since a wide string `L"f.h"' is not a
		 * file name in any form of this directive.  It is explicit
		 * below rather than left to be re-read as a bug.
		 *
		 * Measured with `cpp-xcheck/', which builds this cpp with
		 * gcc on the host: before, the four plain forms were
		 * accepted and every flagged one refused; after, all eight.
		 */
		if (tp+1>=trp->lp || tp->type!=NUMBER){
			error(ERROR, "Syntax error in #line");
			return;
		}
		if (tp+2<trp->lp){		/* a file name follows */
			Token *ftp = tp+1;

			if (ftp->type!=STRING || *ftp->t=='L'){
				error(ERROR, "Syntax error in #line");
				return;
			}
			ftp++;
			while (ftp+1<trp->lp && ftp->type==NUMBER)
				ftp++;		/* GNU linemarker flags */
			if (ftp+1<trp->lp){
				error(ERROR, "Syntax error in #line");
				return;
			}
		}
		cursource->line = atol((char*)tp->t)-1;
		/*
		 * 32768 HERE WAS A STALE LIMIT FROM AN OLDER OBJECT FORMAT,
		 * and it cost 113,411 warnings on one tree.  EDG's generated
		 * C carries a `#line' for nearly every statement, pointing
		 * back at the C++ it was translated from, and 113,411 of
		 * those are over 32768 -- 100,656 in `src/sys_predef.c'
		 * alone.  The output was unreadable, which matters for the
		 * recorded reason: *a harmless message that lands in a
		 * captured stream stops being harmless to the measurement.*
		 *
		 * NOTHING DOWNSTREAM IS 16-BIT, checked end to end rather
		 * than reasoned: `Source.line' here is an `int', `cc''s
		 * `lineno' is a `long' (cc.h:459), and EVERY backend writes
		 * four bytes -- `6c/swt.c:259-262' and `8c' spell it
		 * `Bputc(b, p->lineno>>24)', while `5c', `7c', `9c', `kc',
		 * `qc', `vc', `1c' and `2c' use the byte-array form
		 * `bf[6] = l>>24'.  (A grep for the first idiom alone
		 * reports six backends as unchecked and is wrong about all
		 * six: the NAME differs, the WIDTH does not.)  `6l/obj.c:871'
		 * reads the same four bytes back.
		 *
		 * So the bound is INT_MAX, which is what `cursource->line'
		 * can hold and what the object field carries.  The `<0' arm
		 * is KEPT and is the half that still does work: this file is
		 * built by native `6c', where `long' and `int' are both 32
		 * bits, so a `#line' beyond that range comes back from
		 * `atol' saturated or wrapped and a wrapped one is negative.
		 */
		if (cursource->line<0 || cursource->line>=0x7fffffff)
			error(WARNING, "#line specifies number out of range");
		tp = tp+1;
		if (tp+1<trp->lp)
			cursource->filename=(char*)newstring(tp->t+1,tp->len-2,0);
		return;

	case KDEFINED:
		error(ERROR, "Bad syntax for control line");
		break;

	case KINCLUDE:
		doinclude(trp, 0);
		trp->lp = trp->bp;
		return;

	case KINCLUDE_NEXT:
		doinclude(trp, 1);
		trp->lp = trp->bp;
		return;

	case KEVAL:
		eval(trp, np->val);
		break;

	default:
		error(ERROR, "Preprocessor control `%t' not yet implemented", tp);
		break;
	}
	setempty(trp);
	return;
}

void *
dorealloc(void *ptr, int size)
{
	void *p = realloc(ptr, size);

	if (p==NULL)
		error(FATAL, "Out of memory from realloc");
	return p;
}

void *
domalloc(int size)
{
	void *p = malloc(size);

	if (p==NULL)
		error(FATAL, "Out of memory from malloc");
	return p;
}

void
dofree(void *p)
{
	free(p);
}

void
error(enum errtype type, char *string, ...)
{
	va_list ap;
	char *cp, *ep;
	Token *tp;
	Tokenrow *trp;
	Source *s;
	int i;
	void *p;

	fprintf(stderr, "cpp: ");
	for (s=cursource; s; s=s->next)
		if (*s->filename)
			fprintf(stderr, "%s:%d ", s->filename, s->line);
	va_start(ap, string);
	for (ep=string; *ep; ep++) {
		if (*ep=='%') {
			switch (*++ep) {

			case 's':
				cp = va_arg(ap, char *);
				fprintf(stderr, "%s", cp);
				break;
			case 'd':
				i = va_arg(ap, int);
				fprintf(stderr, "%d", i);
				break;
			case 'p':
				p = va_arg(ap, void *);
				fprintf(stderr, "%p", p);
				break;
			case 't':
				tp = va_arg(ap, Token *);
				fprintf(stderr, "%.*s", tp->len, tp->t);
				break;

			case 'r':
				trp = va_arg(ap, Tokenrow *);
				for (tp=trp->tp; tp<trp->lp&&tp->type!=NL; tp++) {
					if (tp>trp->tp && tp->wslen)
						fputc(' ', stderr);
					fprintf(stderr, "%.*s", tp->len, tp->t);
				}
				break;

			default:
				fputc(*ep, stderr);
				break;
			}
		} else
			fputc(*ep, stderr);
	}
	va_end(ap);
	fputc('\n', stderr);
	if (type==FATAL)
		exits("error");
	if (type!=WARNING)
		nerrs = 1;
	fflush(stderr);
}
