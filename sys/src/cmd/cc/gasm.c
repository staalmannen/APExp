#include "gc.h"

/*
 * GNU's asm statement on 386 and amd64.
 *
 * gcc fits an asm between live registers.  kencc keeps nothing in a register
 * over a call, so here an asm IS a call: of a static function whose body is
 *
 *	the operands into the registers their constraints ask for,
 *	the template,
 *	the registers into the outputs.
 *
 * It is given the address of what is written or in memory and the value of
 * the rest.  What the asm says it destroys can be ignored but for the
 * registers, which no operand may be in.
 *
 * The parser makes of the statement a call of __asm__(); builtin() hands that
 * to asmcall(), which puts the call of the function in its place, and
 * asmflush() writes the functions when the one that uses them is finished.
 * x86enc.c is the assembler.
 *
 * Not to be had: asm goto, and an asm that looks at the stack or the return
 * address of the function it is in.
 */

char*	x86asm(char*);
void	x86gen(Sym*);
int	x86reg(char*, int*, int*);
char*	x86rname(int, int, int);

enum
{
	Maxop	= 30,
	Maxtext	= 16384,

	Mreg	= 1,		/* where an operand is */
	Mxmm,
	Mst,
	Mmem,
	Mimm,
	Mpair,			/* "A" of 64 bits on 386: %edx:%eax */
	Mflag,			/* "=@cc" */
};

typedef struct Op Op;
typedef struct Body Body;

struct Op
{
	char	*con;
	Sym	*name;
	Node	*e;
	Type	*type;
	int	width;
	char	mode;
	char	out;		/* written */
	char	in;		/* read */
	char	early;		/* written before all is read */
	char	addr;		/* passed by address */
	char	fixed;		/* the constraint names the register */
	char	narrow;		/* a register with a byte: a, b, c, d */
	int	tie;		/* same place as this one, or -1 */
	int	reg;
	int	off;		/* of the argument */
	vlong	val;		/* Mimm */
};

struct Body
{
	char	*text;
	Sym	*sym;
	char	made;
	long	lineno;
	Body	*link;
};

static Body	*bodies;
static int	nbody;
static char	*tp, *te;

static void
out(char *fmt, ...)
{
	va_list arg;

	va_start(arg, fmt);
	tp = vseprint(tp, te, fmt, arg);
	va_end(arg);
}

static char*
sfx(int w)
{
	return w == 1? "b": w == 2? "w": w == 4? "l": "q";
}

/* does constraint letter c take the constant v? */
static int
fits(int c, vlong v)
{
	switch(c) {
	case 'i':
	case 'n':
	case 's':
	case 'g':
	case 'X':
		return 1;
	case 'I':	return v >= 0 && v <= 31;
	case 'J':	return v >= 0 && v <= 63;
	case 'K':	return v >= -128 && v <= 127;
	case 'L':	return v == 0xff || v == 0xffff || v == 0xffffffffLL;
	case 'M':	return v >= 0 && v <= 3;
	case 'N':	return v >= 0 && v <= 255;
	case 'O':	return v >= 0 && v <= 127;
	case 'e':	return v >= -0x80000000LL && v <= 0x7fffffffLL;
	case 'Z':	return v >= 0 && v <= 0xffffffffLL;
	}
	return 0;
}

static int
regletter(int c)
{
	switch(c) {
	case 'a':	return 0;
	case 'c':	return 1;
	case 'd':	return 2;
	case 'b':	return 3;
	case 'S':	return 6;
	case 'D':	return 7;
	}
	return -1;
}

static int
isfloat(Type *t)
{
	return typefd[t->etype];
}

static int
isscalar(Type *t)
{
	return t->etype == TIND || t->etype >= TCHAR && t->etype <= TUVLONG || isfloat(t);
}

/*
 * what one operand is, from its constraint: the first alternative that can
 * be had, a constant before a register before memory.
 */
static int
constraint(Node *n, Op *o, int i, int isconst)
{
	char *s, b[32];
	int c, r, k, size, high, mem, reg, xmm, st, pair, w;

	mem = reg = xmm = pair = 0;
	st = -1;
	w = types[TIND]->width;
	for(s = o->con; *s; s++) {
		c = *s;
		switch(c) {
		case '=':
		case '+':
		case '%':
		case '*':
		case '?':
		case '!':
		case ',':
		case ' ':
			continue;
		case '&':
			o->early = 1;
			continue;
		case '#':
			while(s[1] != 0 && s[1] != ',')
				s++;
			continue;
		case '@':
			if(o->out && s[1] == 'c' && s[2] == 'c') {
				o->mode = Mflag;
				o->con = s+3;
				return 0;
			}
			goto bad;
		case '{':
			for(k = 0, s++; *s != 0 && *s != '}' && k < sizeof b - 1; s++)
				if(*s != '%')
					b[k++] = *s;
			b[k] = 0;
			if(strncmp(b, "xmm", 3) == 0 && b[3] >= '0' && b[3] <= '9') {
				xmm = 1;
				o->reg = atoi(b+3);
				o->fixed = 1;
				continue;
			}
			r = x86reg(b, &size, &high);
			if(r < 0 || r == 4 || high) {
				diag(n, "asm: register %s", b);
				return -1;
			}
			o->reg = r;
			o->fixed = 1;
			reg = 1;
			if(*s == 0)
				s--;
			continue;
		}
		if(c >= '0' && c <= '9') {
			k = strtol(s, &s, 10);
			s--;
			if(k >= i || o->out) {
				diag(n, "asm: matching constraint %s", o->con);
				return -1;
			}
			o->tie = k;
			return 0;
		}
		if(isconst && fits(c, o->val)) {
			o->mode = Mimm;
			return 0;
		}
		r = regletter(c);
		if(r >= 0) {
			if(!o->fixed && !reg) {
				o->reg = r;
				o->fixed = 1;
				reg = 1;
			}
			continue;
		}
		switch(c) {
		case 'A':
			if(w == 4 && o->width == 8)
				pair = 1;
			else if(!reg) {
				o->reg = 0;
				o->fixed = 1;
				reg = 1;
			}
			break;
		case 'Q':
		case 'q':
			if(c == 'Q' || w == 4)
				o->narrow = 1;
			reg = 1;
			break;
		case 'g':
		case 'X':
			mem = 1;
			reg = 1;
			break;
		case 'r':
		case 'R':
		case 'l':
			reg = 1;
			break;
		case 'x':
		case 'v':
			xmm = 1;
			break;
		case 't':
			st = 0;
			break;
		case 'u':
			st = 1;
			break;
		case 'm':
		case 'o':
		case 'V':
			mem = 1;
			break;
		case 'p':
			reg = 1;
			o->mode = Mmem;		/* the value is the address */
			break;
		case 'i': case 'n': case 's': case 'e': case 'Z': case 'I':
		case 'J': case 'K': case 'L': case 'M': case 'N': case 'O':
		case 'E': case 'F': case 'G': case 'C': case 'H':
			break;
		default:
			goto bad;
		}
	}
	if(o->mode == Mmem) {
		o->addr = 0;
		return 0;
	}
	if(pair) {
		o->mode = Mpair;
		o->reg = 0;
		return 0;
	}
	if(!isscalar(o->type) || isfloat(o->type) || o->width > w)
		reg = 0;
	if(!isfloat(o->type))
		xmm = 0, st = -1;
	if(reg) {
		o->mode = Mreg;
		if(w == 4 && o->width == 1)
			o->narrow = 1;
		return 0;
	}
	if(xmm) {
		o->mode = Mxmm;
		return 0;
	}
	if(st >= 0) {
		o->mode = Mst;
		o->reg = st;
		o->fixed = 1;
		return 0;
	}
	if(mem) {
		o->mode = Mmem;
		o->addr = 1;
		return 0;
	}
	if(o->con[0] != 0 && !isconst && strpbrk(o->con, "rqQRabcdSDxmgotu") == nil) {
		diag(n, "asm: operand %d is not a constant", i);
		return -1;
	}
bad:
	diag(n, "asm: constraint \"%s\" for %T", o->con, o->type);
	return -1;
}

/* is there an 'm' only constraint: the operand must not be evaluated */
static int
memonly(char *s)
{
	for(; *s; s++)
		if(strchr("=+&%*?!, moV", *s) == nil)
			return 0;
	return 1;
}

static int
pick(char *used, int narrow, int w)
{
	static char p6[] = { 6, 7, 8, 9, 10, 11, 1, 2, 0, 3, 5, 12, 13, 14, 15, -1 };
	static char p8[] = { 6, 7, 1, 2, 0, 3, 5, -1 };
	schar *p;

	for(p = (schar*)(w == 8? p6: p8); *p >= 0; p++)
		if(!used[*p] && (!narrow || *p < 4))
			return *p;
	return -1;
}

/* give every operand its register */
static int
allot(Node *n, Op *op, int nop, char *clob, char *xclob)
{
	char gin[16], gout[16], xin[16], xout[16], used[16];
	int i, j, pass, r, w;
	Op *o;

	w = types[TIND]->width;
	memset(gin, 0, sizeof gin);
	memset(gout, 0, sizeof gout);
	memset(xin, 0, sizeof xin);
	memset(xout, 0, sizeof xout);

	/*
	 * gin: holds an input when the template starts; gout: is written by
	 * it.  An input and an output may share a register when both are
	 * fixed to it (cpuid), or when nothing else is left and the output
	 * is not an early one.
	 */
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(o->tie >= 0)
			continue;
		if(o->mode == Mpair) {
			if(o->in)
				gin[0] = gin[2] = 1;
			if(o->out)
				gout[0] = gout[2] = 1;
			continue;
		}
		if(!o->fixed)
			continue;
		if(o->mode == Mreg) {
			if(o->in && gin[o->reg] || o->out && gout[o->reg])
				goto twice;
			gin[o->reg] |= o->in;
			gout[o->reg] |= o->out;
		} else if(o->mode == Mxmm) {
			if(o->reg >= w*2 || o->in && xin[o->reg] || o->out && xout[o->reg])
				goto twice;
			xin[o->reg] |= o->in;
			xout[o->reg] |= o->out;
		}
	}
	for(i = 0; i < nop; i++)
		if(op[i].tie >= 0) {
			o = &op[op[i].tie];
			if(o->mode == Mreg && o->fixed) {
				if(gin[o->reg])
					goto twice;
				gin[o->reg] = 1;
			}
		}

	/* those with a byte first, they have less to choose from */
	for(pass = 0; pass < 2; pass++)
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(o->tie >= 0 || o->fixed)
			continue;
		if(o->mode == Mxmm) {
			if(pass)
				continue;
			for(r = 0; r < w*2; r++)
				if(!xin[r] && !xout[r] && !xclob[r])
					break;
			if(r == w*2)
				goto none;
			o->reg = r;
			xin[r] = xout[r] = 1;
			continue;
		}
		if(o->mode != Mreg && o->mode != Mmem || pass == (o->narrow != 0))
			continue;
		for(j = 0; j < 16; j++)
			used[j] = gin[j] | gout[j] | clob[j];
		r = pick(used, o->narrow, w);
		if(r < 0 && o->mode == Mreg && o->out && !o->in && !o->early) {
			/* an input's, which is read before this is written */
			for(j = 0; j < nop; j++)
				if(op[j].tie == i)
					break;
			if(j == nop) {
				for(j = 0; j < 16; j++)
					used[j] = gout[j] | clob[j];
				/* the address of an output is needed to the end */
				for(j = 0; j < nop; j++)
					if(op[j].mode == Mmem && op[j].out)
						used[op[j].reg] = 1;
				r = pick(used, o->narrow, w);
			}
		}
		if(r < 0)
			goto none;
		o->reg = r;
		if(o->mode == Mmem || o->in)
			gin[r] = 1;
		if(o->out && o->mode == Mreg)
			gout[r] = 1;
		if(o->mode == Mreg)
			for(j = 0; j < nop; j++)
				if(op[j].tie == i)
					gin[r] = 1;
	}
	for(i = 0; i < nop; i++)
		if(op[i].tie >= 0)
			op[i].reg = op[op[i].tie].reg;
	return 0;
twice:
	diag(n, "asm: two operands want the same register");
	return -1;
none:
	diag(n, "asm: not enough registers for operand %d", i);
	return -1;
}

/* one operand in the template, with modifier m */
static int
operand(Node *n, Op *o, int m)
{
	int w, high;
	vlong v;
	Op *q;

	w = o->width;
	q = o;
	high = 0;
	switch(m) {
	case 'b':	w = 1; break;
	case 'w':	w = 2; break;
	case 'k':	w = 4; break;
	case 'q':	w = 8; break;
	case 'h':	w = 1; high = 1; break;
	case 'z':
		out("%s", sfx(w));
		return 0;
	}
	switch(q->mode) {
	case Mimm:
		v = q->val;
		if(m == 'n')
			v = -v;
		if(m == 'b')
			v = (uchar)v;
		if(m == 'w')
			v = (ushort)v;
		if(m == 'k')
			v = (int)v;
		if(m == 'c' || m == 'P' || m == 'p' || m == 'n' || m == 'a')
			out("%lld", v);
		else
			out("$%lld", v);
		return 0;
	case Mpair:
		w = 4;
		/* fall through */
	case Mreg:
		if(w == 8 && types[TIND]->width == 4)
			w = 4;
		if(m == 'a') {
			out("(%s)", x86rname(q->reg, types[TIND]->width, 0));
			return 0;
		}
		if(m == 'A')
			out("*");
		else if(m != 0 && strchr("bwkqhPpV", m) == nil)
			break;
		if(high && q->reg >= 4 || w == 1 && q->reg >= 4 && types[TIND]->width == 4)
			break;
		if(m == 'V')
			out("%s", x86rname(q->reg, w, 0)+1);
		else
			out("%s", x86rname(q->reg, w, high));
		return 0;
	case Mxmm:
		if(m != 0 && m != 'x')
			break;
		out("%%xmm%d", q->reg);
		return 0;
	case Mst:
		if(m != 0 && m != 'y')
			break;
		if(q->reg == 0 && m == 0)
			out("%%st");
		else
			out("%%st(%d)", q->reg);
		return 0;
	case Mmem:
		if(m != 0 && strchr("bwkqHaPpA", m) == nil)
			break;
		if(m == 'A')
			out("*");
		if(m == 'H')
			out("8");
		out("(%s)", x86rname(q->reg, types[TIND]->width, 0));
		return 0;
	}
	diag(n, "asm: %%%c of a %T", m? m: ' ', o->type);
	return -1;
}

/* put the operands in the template */
static int
template(Node *n, char *s, Op *op, int nop)
{
	int c, m, i, l, alt;
	char *e;

	alt = 0;
	for(; (c = *s) != 0; s++) {
		if(c == '{') {
			alt = 1;		/* {att|intel} */
			continue;
		}
		if(alt && c == '|') {
			while(s[1] != 0 && s[1] != '}')
				s++;
			continue;
		}
		if(alt && c == '}') {
			alt = 0;
			continue;
		}
		if(c != '%') {
			out("%c", c);
			continue;
		}
		c = *++s;
		if(c == 0) {
			diag(n, "asm: %% at the end of the template");
			return -1;
		}
		if(strchr("%{|}", c) != nil) {
			out("%c", c);
			continue;
		}
		if(c == '=') {
			out("%d", nbody);
			continue;
		}
		m = 0;
		if(c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z') {
			m = c;
			c = *++s;
		}
		if(c >= '0' && c <= '9') {
			i = strtol(s, &e, 10);
			s = e-1;
		} else if(c == '[') {
			for(e = ++s; *e != 0 && *e != ']'; e++)
				;
			l = e-s;
			for(i = 0; i < nop; i++)
				if(op[i].name != S && strlen(op[i].name->name) == l
				&& strncmp(op[i].name->name, s, l) == 0)
					break;
			s = e;
			if(*e == 0)
				i = nop;
		} else
			i = nop;
		if(i >= nop) {
			diag(n, "asm: operand in the template: \"%s\"", s);
			return -1;
		}
		if(operand(n, &op[i], m) < 0)
			return -1;
	}
	out("\n");
	return 0;
}

static char*
fpsfx(int w)
{
	return w == 4? "s": "l";
}

/* what goes around the template */
static void
load(Op *op, int nop, int base, int first)
{
	int i, w, st;
	char *ptr;
	Op *o;

	w = types[TIND]->width;
	/* the first argument, if it is no floating point, is in %rbp */
	if(first && w == 8)
		out("movq %%rbp,%d(%%rsp)\n", base);
	ptr = w == 8? "%rax": "%eax";
	for(st = 1; st >= 0; st--)
		for(i = 0; i < nop; i++) {
			o = &op[i];
			if(o->mode != Mst || !o->in || o->reg != st)
				continue;
			if(o->addr) {
				out("mov %d(%s),%s\n", o->off+base, x86rname(4, w, 0), ptr);
				out("fld%s (%s)\n", fpsfx(o->width), ptr);
			} else
				out("fld%s %d(%s)\n", fpsfx(o->width), o->off+base, x86rname(4, w, 0));
		}
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(o->mode != Mxmm || !o->in)
			continue;
		if(o->addr) {
			out("mov %d(%s),%s\n", o->off+base, x86rname(4, w, 0), ptr);
			out("movs%s (%s),%%xmm%d\n", o->width == 4? "s": "d", ptr, o->reg);
		} else
			out("movs%s %d(%s),%%xmm%d\n", o->width == 4? "s": "d", o->off+base,
				x86rname(4, w, 0), o->reg);
	}
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(o->mode == Mpair && o->in) {
			if(o->addr) {
				out("mov %d(%%esp),%%eax\n", o->off+base);
				out("mov 4(%%eax),%%edx\n");
				out("mov (%%eax),%%eax\n");
			} else {
				out("mov %d(%%esp),%%eax\n", o->off+base);
				out("mov %d(%%esp),%%edx\n", o->off+base+4);
			}
		}
		if(o->tie >= 0 && o->mode == Mmem)
			continue;
		if(o->mode == Mmem || o->mode == Mreg && o->in) {
			out("mov %d(%s),", o->off+base, x86rname(4, w, 0));
			out("%s\n", x86rname(o->reg, w, 0));
			if(o->mode == Mreg && o->addr) {
				out("mov%s (%s),", sfx(o->width), x86rname(o->reg, w, 0));
				out("%s\n", x86rname(o->reg, o->width, 0));
			}
		}
	}
}

static int
store(Node *n, Op *op, int nop, int base, int stclob)
{
	char used[16];
	int i, w, r, st, depth;
	char ptr[8];
	Op *o;

	w = types[TIND]->width;
	memset(used, 0, sizeof used);
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(!o->out)
			continue;
		if(o->mode == Mreg)
			used[o->reg] = 1;
		if(o->mode == Mpair)
			used[0] = used[2] = 1;
	}
	r = pick(used, 0, w);
	if(r < 0) {
		diag(n, "asm: too many outputs");
		return -1;
	}
	strcpy(ptr, x86rname(r, w, 0));
	/* before anything that sets the flags; mov does not */
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(o->mode != Mflag)
			continue;
		out("mov %d(%s),%s\n", o->off+base, x86rname(4, w, 0), ptr);
		out("mov%s $0,(%s)\n", sfx(o->width), ptr);
		out("set%s (%s)\n", o->con, ptr);
	}
	/* what is on the 387's stack comes off it from the top */
	depth = 0;
	for(st = 0; st < 2; st++) {
		for(i = 0; i < nop; i++) {
			o = &op[i];
			if(o->mode == Mst && o->out && o->reg == st)
				break;
		}
		if(i < nop) {
			if(depth != st) {
				diag(n, "asm: an output in %%st(1) and none in %%st");
				return -1;
			}
			out("mov %d(%s),%s\n", o->off+base, x86rname(4, w, 0), ptr);
			out("fstp%s (%s)\n", fpsfx(o->width), ptr);
			depth++;
			continue;
		}
		for(i = 0; i < nop; i++) {
			o = &op[i];
			if(o->mode == Mst && o->in && !o->out && o->reg == st && !(stclob & 1<<st))
				break;
		}
		if(i < nop && o->tie < 0) {
			out("fstp %%st(0)\n");
			depth++;
		}
	}
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(!o->out || o->mode != Mreg && o->mode != Mxmm && o->mode != Mpair)
			continue;
		out("mov %d(%s),%s\n", o->off+base, x86rname(4, w, 0), ptr);
		switch(o->mode) {
		case Mreg:
			out("mov%s %s,(%s)\n", sfx(o->width), x86rname(o->reg, o->width, 0), ptr);
			break;
		case Mxmm:
			out("movs%s %%xmm%d,(%s)\n", o->width == 4? "s": "d", o->reg, ptr);
			break;
		case Mpair:
			out("mov %%eax,(%s)\n", ptr);
			out("mov %%edx,4(%s)\n", ptr);
			break;
		}
	}
	return 0;
}

static Sym*
body(Node *n, char *text)
{
	Body *b;
	char *e, name[32];

	for(b = bodies; b != nil; b = b->link)
		if(strcmp(b->text, text) == 0)
			return b->sym;
	e = x86asm(text);
	if(e != nil) {
		diag(n, "asm: %s", e);
		return S;
	}
	b = alloc(sizeof *b);
	b->text = alloc(strlen(text)+1);
	strcpy(b->text, text);
	snprint(name, sizeof name, "_asm%d", ++nbody);
	b->sym = slookup(name);
	b->sym->class = CSTATIC;
	b->made = 0;
	b->lineno = n->lineno;
	b->link = bodies;
	bodies = b;
	return b->sym;
}

/* e has been through tcom() */
static Node*
typed(Node *e)
{
	Node *d;

	d = new1(ODOTDOT, e, Z);
	d->type = e->type;
	return d;
}

static Type*
unqual(Type *t)
{
	if(t->garb) {
		t = copytyp(t);
		t->garb = 0;
	}
	return t;
}

/*
 * n is __asm__(template, outputs, inputs, clobbers), each a list or Z, the
 * operands each an OLIST of the constraint and the expression: make it the
 * call.
 */
int
asmcall(Node *n)
{
	static char *buf;
	Node *l, *q, *e, *args, *f, *a[Maxop];
	Op op[Maxop], *o;
	Type *t, *pt, **pl;
	char clob[16], xclob[16], *tmpl, *s;
	int i, nop, nargs, r, size, high, stclob, off, isconst, first;
	Sym *sym;

	memset(op, 0, sizeof op);
	memset(clob, 0, sizeof clob);
	memset(xclob, 0, sizeof xclob);
	stclob = 0;
	l = n->right;
	tmpl = l->left->cstring;
	l = l->right;
	nop = 0;
	for(i = 0; i < 2; i++) {
		for(q = l->left; q != Z; q = q->right) {
			if(nop >= Maxop) {
				diag(n, "asm: too many operands");
				return -1;
			}
			o = &op[nop++];
			o->con = q->left->left->cstring;
			o->e = q->left->right;
			o->name = q->left->sym;
			o->tie = -1;
			if(i == 0) {
				if(o->con[0] != '=' && o->con[0] != '+') {
					diag(n, "asm: output constraint \"%s\"", o->con);
					return -1;
				}
				o->out = 1;
				o->in = o->con[0] == '+';
			} else
				o->in = 1;
			/* "[name]" is the number of that operand */
			if(o->con[0] == '[') {
				for(r = 0; r < nop-1; r++)
					if(op[r].name != S
					&& strncmp(op[r].name->name, o->con+1, strlen(op[r].name->name)) == 0
					&& strcmp(o->con+1+strlen(op[r].name->name), "]") == 0)
						break;
				s = alloc(12);
				snprint(s, 12, "%d", r);
				o->con = s;
			}
		}
		l = l->right;
	}
	for(q = l; q != Z; q = q->right) {
		s = q->left->cstring;
		if(*s == '%')
			s++;
		if(strcmp(s, "memory") == 0 || strcmp(s, "cc") == 0 || strcmp(s, "flags") == 0
		|| strcmp(s, "fpsr") == 0 || strcmp(s, "dirflag") == 0 || strcmp(s, "redzone") == 0
		|| strncmp(s, "mm", 2) == 0)
			continue;
		if(strncmp(s, "st", 2) == 0) {
			stclob |= 1 << (s[2] == '('? s[3]-'0': 0);
			continue;
		}
		if(strncmp(s, "xmm", 3) == 0) {
			xclob[atoi(s+3) & 15] = 1;
			continue;
		}
		r = x86reg(s, &size, &high);
		if(r < 0) {
			diag(n, "asm: clobber \"%s\"", s);
			return -1;
		}
		clob[high? r-4: r] = 1;
	}

	for(i = 0; i < nop; i++) {
		o = &op[i];
		e = o->e;
		isconst = 0;
		if(o->out || memonly(o->con)) {
			a[i] = new1(OADDR, e, Z);
			if(tcom(a[i]))
				return -1;
			o->type = a[i]->type->link;
			o->addr = 1;
		} else {
			if(tcom(e))
				return -1;
			if(!side(e)) {
				ccom(e);
				if(e->op == OCONST && !isfloat(e->type)) {
					isconst = 1;
					o->val = e->vconst;
				}
			}
			a[i] = e;
			o->type = e->type;
		}
		o->width = o->type->width;
		if(constraint(n, o, i, isconst))
			return -1;
		if(o->tie >= 0) {
			Op *u;

			for(r = 0; r < i; r++)
				if(op[r].tie == o->tie)
					break;
			u = &op[o->tie];
			if(r < i || !u->out || u->in || !isscalar(o->type) || u->mode == Mflag) {
				diag(n, "asm: matching constraint %d", o->tie);
				return -1;
			}
			o->mode = u->mode;
			if(u->mode == Mreg && (isfloat(o->type) || o->width > types[TIND]->width)
			|| (u->mode == Mxmm || u->mode == Mst) && !isfloat(o->type)
			|| u->mode == Mpair && isfloat(o->type)) {
				diag(n, "asm: %T for an operand that is a %T", o->type, u->type);
				return -1;
			}
			/* a constant is as wide as what it goes with */
			if(isconst)
				o->width = u->width;
			o->fixed = u->fixed;
		} else if(o->mode == Mmem && o->addr && !o->out && !memonly(o->con)) {
			/* memory after all, of what has been typed already */
			a[i] = new1(OADDR, typed(e), Z);
			if(tcom(a[i]))
				return -1;
		}
	}
	if(allot(n, op, nop, clob, xclob) < 0)
		return -1;

	/* the arguments and the function's type */
	args = Z;
	nargs = 0;
	off = 0;
	first = 0;
	f = new1(ONAME, Z, Z);
	f->type = typ(TFUNC, types[TVOID]);
	pl = &f->type->down;
	for(i = 0; i < nop; i++) {
		o = &op[i];
		if(o->mode == Mimm || o->mode == Mmem && o->tie >= 0)
			continue;
		if(o->addr) {
			t = typ(TIND, types[TVOID]);
			e = a[i];
		} else {
			if(o->mode == Mxmm || o->mode == Mst) {
				t = o->width == 4? types[TFLOAT]: types[TDOUBLE];
			} else if(o->mode == Mpair || types[TIND]->width == 8)
				t = types[TUVLONG];
			else
				t = types[TULONG];
			e = a[i];
		}
		e = typed(e);
		e = new1(OCAST, e, Z);
		e->type = unqual(t);
		pt = copytyp(t);
		pt->down = T;
		*pl = pt;
		pl = &pt->down;
		off = align(off, t, Aarg1);
		o->off = off;
		off = align(off, t, Aarg2);
		if(nargs++ == 0)
			first = typeword[t->etype];
		a[i] = e;
	}
	if(nargs == 0)
		f->type->down = copytyp(types[TVOID]);
	for(i = nop-1; i >= 0; i--) {
		if(op[i].mode == Mimm || op[i].mode == Mmem && op[i].tie >= 0)
			continue;
		args = args == Z? a[i]: new1(OLIST, a[i], args);
	}

	if(buf == nil)
		buf = alloc(Maxtext);
	tp = buf;
	te = buf+Maxtext;
	load(op, nop, types[TIND]->width, first);
	if(l == Z && nop == 0 && n->xoffset) {
		/* asm("..."), without a colon: % is only that */
		out("%s\n", tmpl);
	} else if(template(n, tmpl, op, nop) < 0)
		return -1;
	if(store(n, op, nop, types[TIND]->width, stclob) < 0)
		return -1;
	if(tp >= te-1) {
		diag(n, "asm: too long");
		return -1;
	}
	if(debug['_'])
		print("%L asm:\n%s", n->lineno, buf);
	sym = body(n, buf);
	if(sym == S)
		return -1;
	f->sym = sym;
	f->etype = TFUNC;
	f->class = CSTATIC;
	f->lineno = n->lineno;
	n->left = f;
	n->right = args;
	return 0;
}

void
asmflush(void)
{
	Body *b;

	for(b = bodies; b != nil && !b->made; b = b->link) {
		b->made = 1;
		if(nerrors)
			continue;
		nearln = b->lineno;
		if(x86asm(b->text) == nil)
			x86gen(b->sym);
	}
}
