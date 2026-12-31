#include "cc.h"

/*
 * GNU's builtins and C11's _Atomic.
 *
 * The parser leaves __builtin_x(), __atomic_x(), __c11_atomic_x() and
 * __sync_x() alone: a call of a name without a declaration.  tcomo() hands
 * such a call to builtin(), which turns it into a constant, an expression, or
 * a call of a function in libap/builtin.  A name it does not know is an
 * error.  (The lexer used to replace every one of them by the constant 0,
 * __builtin_expect(x, 1) included.)
 *
 * The three that take a TYPE are in cc.y: __builtin_types_compatible_p,
 * __builtin_offsetof and, since the function's frame depends on it,
 * __builtin_alloca.
 */

enum
{
	/* op of _atomop(), as in libap/builtin/atomop.c */
	AXCHG	= 0,
	AADD,
	ASUB,
	AAND,
	AOR,
	AXOR,
	ANAND,
	AMUL,
	ASHL,
	ASHR,
	ADIV,
	AMOD,

	ANEW	= 1<<8,		/* the value after, not before */
	ASIGNED	= 1<<9,		/* the object is signed */
	AUNS	= 1<<10,	/* / and % are done unsigned ... */
	AWIDE	= 1<<11,	/* ... and in 64 bits */
	ASIZE	= 16,		/* the width is op>>ASIZE */

	Maxarg	= 8,
};

typedef struct Proto Proto;
struct Proto
{
	char	*name;
	char	*sig;		/* what it returns, then its parameters */
};

/*
 * Functions of the library whose builtin works without the header.
 * v void, V void that does not return, i int, u unsigned, l long, L vlong,
 * U uvlong, z size_t, p pointer, s char pointer, f float, d double
 */
static Proto protos[] =
{
	"abort",	"V",
	"abs",		"ii",
	"bcmp",		"ippz",
	"bcopy",	"vppz",
	"bzero",	"vpz",
	"calloc",	"pzz",
	"ceil",		"dd",
	"ceilf",	"ff",
	"copysign",	"ddd",
	"copysignf",	"fff",
	"exit",		"Vi",
	"fabs",		"dd",
	"fabsf",	"ff",
	"floor",	"dd",
	"floorf",	"ff",
	"fma",		"dddd",
	"fmaf",		"ffff",
	"fmax",		"ddd",
	"fmin",		"ddd",
	"fmod",		"ddd",
	"free",		"vp",
	"labs",		"ll",
	"llabs",	"LL",
	"malloc",	"pz",
	"memchr",	"ppiz",
	"memcmp",	"ippz",
	"memcpy",	"pppz",
	"memmove",	"pppz",
	"memset",	"ppiz",
	"pow",		"ddd",
	"realloc",	"ppz",
	"rint",		"dd",
	"round",	"dd",
	"sqrt",		"dd",
	"sqrtf",	"ff",
	"strcat",	"sss",
	"strchr",	"ssi",
	"strcmp",	"iss",
	"strcpy",	"sss",
	"strcspn",	"zss",
	"strdup",	"ss",
	"strlen",	"zs",
	"strncat",	"sssz",
	"strncmp",	"issz",
	"strncpy",	"sssz",
	"strndup",	"ssz",
	"strpbrk",	"sss",
	"strrchr",	"ssi",
	"strspn",	"zss",
	"strstr",	"sss",
	"trunc",	"dd",
	nil,
};

static Type*
sigtype(int c)
{
	switch(c) {
	case 'v':
	case 'V':
		return types[TVOID];
	case 'i':
		return types[TINT];
	case 'u':
		return types[TUINT];
	case 'l':
		return types[TLONG];
	case 'L':
		return types[TVLONG];
	case 'U':
		return types[TUVLONG];
	case 'z':
		return types[TIND]->width == 8? types[TUVLONG]: types[TULONG];
	case 's':
		return typ(TIND, types[TCHAR]);
	case 'f':
		return types[TFLOAT];
	case 'd':
		return types[TDOUBLE];
	}
	return typ(TIND, types[TVOID]);
}

static int
isint(Type *t)
{
	return t != T && t->etype >= TCHAR && t->etype <= TUVLONG;
}

static Node*
cst(vlong v, Type *t)
{
	Node *n;

	n = new1(OCONST, Z, Z);
	n->type = t;
	n->vconst = v;
	return n;
}

static Node*
cast(Node *n, Type *t)
{
	n = new1(OCAST, n, Z);
	n->type = t;
	return n;
}

/* n has been through tcom() and is not to go there again */
static Node*
done(Node *n)
{
	Node *d;

	d = new1(ODOTDOT, n, Z);
	d->type = n->type;
	return d;
}

/* a call of a function of the library, which needs no declaration */
static Node*
libcall(char *name, char *sig, Node *args)
{
	Node *n;
	Type *t, **l;

	n = new1(ONAME, Z, Z);
	n->sym = slookup(name);
	n->type = typ(TFUNC, sigtype(*sig));
	if(*sig == 'V')
		n->type->garb = GNORET;
	n->etype = TFUNC;
	n->class = CEXTERN;
	l = &n->type->down;
	if(sig[1] == 0)
		*l = copytyp(types[TVOID]);
	while(*++sig) {
		t = copytyp(sigtype(*sig));
		t->down = T;
		*l = t;
		l = &t->down;
	}
	return new1(OFUNC, n, args);
}

static Node*
args2(Node *a, Node *b)
{
	return new1(OLIST, a, b);
}

static Node*
args3(Node *a, Node *b, Node *c)
{
	return args2(a, args2(b, c));
}

static Type*
unqual(Type *t)
{
	if(t->garb & GQUAL) {
		t = copytyp(t);
		t->garb &= ~GQUAL;
	}
	return t;
}

/* the integer that stands for a value of type t in an atomic operation */
static Type*
atomtype(Type *t)
{
	if(t->etype == TIND || isint(t))
		return unqual(t);
	switch(t->width) {
	case 1:
		return types[TUCHAR];
	case 2:
		return types[TUSHORT];
	case 4:
		return types[TUINT];
	case 8:
		return types[TUVLONG];
	}
	return T;
}

/* *(t*)&v */
static Node*
pun(Node *v, Type *t)
{
	return new1(OIND, cast(new1(OADDR, v, Z), typ(TIND, t)), Z);
}

/* what t += r and the like are to do; t is an integer or a pointer */
static int
opflags(int op, Type *t, Type *r)
{
	int w;

	op |= t->width << ASIZE;
	if(isint(t) && !typeu[t->etype])
		op |= ASIGNED;
	if((op&0xff) == ADIV || (op&0xff) == AMOD) {
		w = types[TINT]->width;
		if(t->width > w)
			w = t->width;
		if(r->width > w)
			w = r->width;
		if(w == 8)
			op |= AWIDE;
		if(typeu[t->etype] && t->width == w || typeu[r->etype] && r->width == w)
			op |= AUNS;
	}
	return op;
}

/* p has been through tcom(); v not */
static Node*
atomcall(Node *p, Node *v, int op, Type *t)
{
	return cast(libcall("_atomop", "UpUi",
		args3(p, cast(v, types[TUVLONG]), cst(op, types[TINT]))), t);
}

static Node*
atomload(Node *p, Type *t)
{
	return cast(libcall("_atomld", "Upi",
		args2(p, cst(t->width, types[TINT]))), t);
}

/*
 * an assignment, op= or ++ of an _Atomic object: is it one?
 * n->left has not been through tcom() yet, and is not to go twice.
 */
int
atomas(Node *n)
{
	Node *l, *r;
	Type *t;
	int op, inc;

	l = n->left;
	if(tcom(l))
		return -1;
	n->left = done(l);
	t = l->type;
	if(!(t->garb & GATOMIC))
		return 0;
	if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
	if(tlvalue(l))
		return -1;
	if(l->op == OBIT || t->nbits) {
		diag(n, "_Atomic bit field");
		return -1;
	}
	op = 0;
	inc = 0;
	switch(n->op) {
	case OAS:
		/* a store that is one instruction; it cannot be read halfway */
		if(typefd[t->etype])
			return 0;
		op = AXCHG|ANEW;
		break;
	case OASADD:
		op = AADD|ANEW;
		break;
	case OASSUB:
		op = ASUB|ANEW;
		break;
	case OASAND:
		op = AAND|ANEW;
		break;
	case OASOR:
		op = AOR|ANEW;
		break;
	case OASXOR:
		op = AXOR|ANEW;
		break;
	case OASMUL:
	case OASLMUL:
		op = AMUL|ANEW;
		break;
	case OASDIV:
	case OASLDIV:
		op = ADIV|ANEW;
		break;
	case OASMOD:
	case OASLMOD:
		op = AMOD|ANEW;
		break;
	case OASASHL:
		op = ASHL|ANEW;
		break;
	case OASASHR:
	case OASLSHR:
		op = ASHR|ANEW;
		break;
	case OPREINC:
		op = AADD|ANEW;
		inc = 1;
		break;
	case OPREDEC:
		op = ASUB|ANEW;
		inc = 1;
		break;
	case OPOSTINC:
		op = AADD;
		inc = 1;
		break;
	case OPOSTDEC:
		op = ASUB;
		inc = 1;
		break;
	}
	if(!isint(t) && t->etype != TIND) {
		diag(n, "%O of an _Atomic object of type %T: not implemented", n->op, t);
		return -1;
	}
	t = unqual(t);
	if(inc)
		r = cst(1, types[TINT]);
	else {
		r = n->right;
		if(tcom(r))
			return -1;
		if(n->op == OAS) {
			if(tcompat(n, t, r->type, tasign))
				return -1;
		} else if(!isint(r->type)) {
			diag(n, "%O of an _Atomic %T with a %T: not implemented", n->op, t, r->type);
			return -1;
		}
		constas(n, l->type, r->type);
		op = opflags(op, t, r->type);
		r = done(r);
		if(n->op == OAS)
			r = cast(r, t);
	}
	if(inc)
		op = opflags(op, t, types[TINT]);
	if(t->etype == TIND && n->op != OAS) {
		if((op&0xff) != AADD && (op&0xff) != ASUB) {
			diag(n, "%O of an _Atomic pointer", n->op);
			return -1;
		}
		if(t->link->width < 1)
			snap(t->link);
		r = new1(OMUL, cast(r, types[TVLONG]),
			cst(t->link->width < 1? 1: t->link->width, types[TVLONG]));
	}
	r = atomcall(new1(OADDR, n->left, Z), r, op, t);
	r->lineno = n->lineno;
	*n = *r;
	return 1;
}

/*
 * Reading an _Atomic object is a call as well: 6c keeps an external in a
 * register over a loop, and a 32-bit machine reads 64 bits in two halves.
 * tcom() has been over n; lv says that n is assigned to or its address taken.
 */
void
atomreads(Node *n, int lv)
{
	Node *m;
	Type *t;

	if(n == Z)
		return;
	switch(n->op) {
	case OCONST:
	case OSTRING:
	case OLSTRING:
		return;
	case ONAME:
	case OIND:
	case ODOT:
		t = n->type;
		if(!lv && t != T && (t->garb & GATOMIC)
		&& (isint(t) || t->etype == TIND)) {
			m = new1(OXXX, Z, Z);
			*m = *n;
			atomreads(m, 1);
			t = unqual(t);
			m = atomload(new1(OADDR, done(m), Z), t);
			m->lineno = n->lineno;
			tcom(m);
			*n = *m;
			return;
		}
		if(n->op == OIND)
			lv = 0;
		atomreads(n->left, lv);
		return;
	case OADDR:
		atomreads(n->left, 1);
		return;
	case OAS:
	case OASI:
		atomreads(n->left, 1);
		atomreads(n->right, 0);
		return;
	}
	atomreads(n->left, 0);
	atomreads(n->right, 0);
}

/*
 * BIT-FIELDS WITH -J are gone before the code generators see them: a read is
 * made of shifts and a mask, a write reads and writes the whole container.
 * The bitload() of the ten generators knows 32 bits only, computes in tfield's
 * type whatever the other operand is, and gives the value of `x.f = -1' as 7.
 * Without -J nothing here is used.
 */
#define	BITVALUE	77	/* class of the OCOMMA: the store, then its value */

static Type*
bitword(int w)
{
	switch(w) {
	case 1:
		return types[TUCHAR];
	case 2:
		return types[TUSHORT];
	case 4:
		return types[TUINT];
	}
	return types[TUVLONG];
}

/* the type of the field's value */
static Type*
bitvalue(Type *t)
{
	t = copytyp(t);
	t->nbits = 0;
	t->shift = 0;
	t->garb &= ~GQUAL;
	return t;
}

/* the value of the field t, whose container is c */
static Node*
bitget(Node *c, Type *t)
{
	Node *n;
	int w, sg;

	w = t->cont == 8? 64: 32;
	sg = !typeu[t->etype];
	n = cast(c, w == 64? types[TUVLONG]: types[TUINT]);
	if(sg) {
		if(w > t->shift + t->nbits)
			n = new1(OASHL, n, cst(w - t->shift - t->nbits, types[TINT]));
		n = cast(n, w == 64? types[TVLONG]: types[TINT]);
		if(w > t->nbits)
			n = new1(OASHR, n, cst(w - t->nbits, types[TINT]));
	} else {
		if(t->shift > 0)
			n = new1(OLSHR, n, cst(t->shift, types[TINT]));
		if(t->shift + t->nbits < t->cont*8)
			n = new1(OAND, n, cst((1ULL<<t->nbits) - 1,
				w == 64? types[TUVLONG]: types[TUINT]));
	}
	return cast(n, bitvalue(t));
}

/*
 * What an operand of an expression becomes: C promotes a field of fewer bits
 * than an int has to int, also an unsigned one.
 */
Node*
bitprom(Node *n)
{
	Type *t;

	if(n == Z || n->op != OBIT)
		return n;
	t = n->type;
	if(t == T || t->nbits == 0 || t->nbits > ewidth[TINT]*8)
		return n;
	if(t->nbits == ewidth[TINT]*8 && typeu[t->etype])
		t = types[TUINT];
	else
		t = types[TINT];
	if(n->type->etype == t->etype)
		return n;
	return cast(n, t);
}

/*
 * an assignment, op= or ++ of a bit-field: is it one?
 * As in atomas(), n->left is not to go through tcom() twice.
 */
int
bitas(Node *n)
{
	Node *l, *r, *c, *p, *v, *pre, *val;
	Type *t, *bt, *ut, *wt;
	uvlong m;
	int op, inc;

	l = n->left;
	if(tcom(l))
		return -1;
	if(l->op != OBIT) {
		n->left = done(l);
		return 0;
	}
	t = l->type;
	bt = bitvalue(t);
	ut = bitword(t->cont);
	wt = t->cont == 8? types[TUVLONG]: types[TUINT];
	if(t->garb & GVOLATILE) {
		ut = copytyp(ut);
		ut->garb |= GVOLATILE;
	}
	op = 0;
	inc = 0;
	switch(n->op) {
	case OASADD:	op = OADD; break;
	case OASSUB:	op = OSUB; break;
	case OASMUL:
	case OASLMUL:	op = OMUL; break;
	case OASDIV:
	case OASLDIV:	op = ODIV; break;
	case OASMOD:
	case OASLMOD:	op = OMOD; break;
	case OASAND:	op = OAND; break;
	case OASOR:	op = OOR; break;
	case OASXOR:	op = OXOR; break;
	case OASASHL:	op = OASHL; break;
	case OASASHR:
	case OASLSHR:	op = OASHR; break;
	case OPREINC:
	case OPOSTINC:	op = OADD; inc = 1; break;
	case OPREDEC:
	case OPOSTDEC:	op = OSUB; inc = 1; break;
	}
	if(n->op != OASI)
		constas(n, t, T);

	pre = Z;
	c = l->left;
	c->type = ut;
	if(c->op != ONAME && !(c->op == OIND && c->left->op == ONAME)
	&& !(c->op == OIND && c->left->op == OADD && !side(c)
	  && c->left->left->op != OIND && c->left->right->op != OIND)) {
		p = tmpauto(typ(TIND, ut), "bp");
		p->type->width = types[TIND]->width;
		c = new1(OADDR, done(c), Z);
		pre = new1(OAS, p, c);
		c = new1(OIND, copytree(p), Z);
		c->type = ut;
		c->addable = 1;
	}

	if(inc)
		r = cst(1, types[TINT]);
	else {
		r = n->right;
		if(tcom(r))
			return -1;
		if(op == 0) {
			typeext(bt, r);
			if(tcompat(n, bt, r->type, tasign))
				return -1;
		}
		r = done(r);
	}
	val = Z;
	if(op != 0) {
		v = bitget(done(copytree(c)), t);
		if(n->op == OPOSTINC || n->op == OPOSTDEC) {
			val = tmpauto(bt, "bv");
			p = new1(OAS, val, v);
			pre = pre == Z? p: new1(OCOMMA, pre, p);
			val = done(copytree(val));
			v = copytree(val);
		}
		if(t->nbits < ewidth[TINT]*8)
			v = cast(v, types[TINT]);
		else if(t->nbits == ewidth[TINT]*8 && typev[t->etype])
			v = cast(v, typeu[t->etype]? types[TUINT]: types[TINT]);
		r = new1(op, v, r);
	}
	v = cast(r, bt);
	if(tcom(v))
		return -1;
	if(side(v)) {
		/* it may change the other fields of the container */
		p = tmpauto(bt, "bv");
		r = new1(OAS, p, done(v));
		pre = pre == Z? r: new1(OCOMMA, pre, r);
		v = copytree(p);
	}
	v = done(v);
	if(t->nbits < t->cont*8) {
		m = (1ULL<<t->nbits) - 1;
		v = new1(OAND, cast(v, wt), cst(m, wt));
		if(t->shift > 0)
			v = new1(OASHL, v, cst(t->shift, types[TINT]));
		m <<= t->shift;
		m = ~m;
		if(t->cont < 8)
			m &= (1ULL<<(t->cont*8)) - 1;
		v = new1(OOR, new1(OAND, cast(done(copytree(c)), wt), cst(m, wt)), v);
	}
	r = new1(OAS, done(copytree(c)), cast(v, bitword(t->cont)));
	if(pre != Z)
		r = new1(OCOMMA, pre, r);
	if(val == Z)
		val = bitget(done(copytree(c)), t);
	r = new1(OCOMMA, r, val);
	r->class = BITVALUE;
	r->lineno = n->lineno;
	*n = *r;
	return 1;
}

/* n is evaluated for its effect */
void
bitunused(Node *n)
{
	Node *l;

	while(n->op == OCOMMA) {
		if(n->class != BITVALUE) {
			n = n->right;
			continue;
		}
		l = n->left;
		*n = *l;
	}
}

/* the reads; tcom() has been over n */
void
bitreads(Node *n)
{
	Node *c;

	if(n == Z)
		return;
	switch(n->op) {
	case OCONST:
	case OSTRING:
	case OLSTRING:
	case ONAME:
		return;
	case OCOMMA:
		bitunused(n->left);
		break;
	case OBIT:
		if(n->type->cont == 0)
			return;
		c = n->left;
		bitreads(c);
		c->type = bitword(n->type->cont);
		if(n->type->garb & GVOLATILE) {
			c->type = copytyp(c->type);
			c->type->garb |= GVOLATILE;
		}
		c = bitget(done(c), n->type);
		c->lineno = n->lineno;
		tcom(c);
		*n = *c;
		return;
	}
	bitreads(n->left);
	bitreads(n->right);
}

static struct
{
	char	*name;
	int	op;
} atomnames[] =
{
	"exchange",	AXCHG,
	"add",		AADD,
	"sub",		ASUB,
	"and",		AAND,
	"or",		AOR,
	"xor",		AXOR,
	"nand",		ANAND,
	nil,
};

static int
atomname(char *s, int n)
{
	int i;

	for(i = 0; atomnames[i].name != nil; i++)
		if(strlen(atomnames[i].name) == n && strncmp(atomnames[i].name, s, n) == 0)
			return atomnames[i].op;
	return -1;
}

/*
 * __atomic_*, __c11_atomic_* and __sync_*.  The result, or Z.
 * The memory orders are not looked at: every one of these is as strong as
 * can be.  The arguments have been through tcom().
 */
static Node*
atomics(Node *n, char *s, Node **a, int na)
{
	Node *p;
	Type *t, *u;
	int op, c11, sync, i, generic;
	char *e;

	sync = c11 = 0;
	if(strncmp(s, "__sync_", 7) == 0) {
		sync = 1;
		s += 7;
	} else if(strncmp(s, "__c11_atomic_", 13) == 0) {
		c11 = 1;
		s += 13;
	} else
		s += 9;

	if(strcmp(s, "signal_fence") == 0)
		return cast(cst(0, types[TINT]), types[TVOID]);
	if(strcmp(s, "thread_fence") == 0 || sync && strcmp(s, "synchronize") == 0)
		return libcall("__sync_synchronize", "v", Z);
	if(strcmp(s, "is_lock_free") == 0 || strcmp(s, "always_lock_free") == 0) {
		i = 0;
		if(na >= 1 && a[0]->op == OCONST)
			i = a[0]->vconst;
		return cst((thechar == '6' || thechar == '8' || thechar == 'j') &&
			(i == 1 || i == 2 || i == 4 || i == 8), types[TINT]);
	}

	if(na < 1 || a[0]->type->etype != TIND) {
		diag(n, "%s: the first argument is not a pointer", n->left->sym->name);
		return Z;
	}
	t = a[0]->type->link;
	if(t->etype == TVOID)
		t = types[TUCHAR];	/* test_and_set and clear */
	u = atomtype(t);
	if(u == T || u->width != 1 && u->width != 2 && u->width != 4 && u->width != 8) {
		diag(n, "%s: no atomic object of type %T", n->left->sym->name, t);
		return Z;
	}
	p = done(a[0]);
	generic = !sync && !c11;	/* values by pointer, if no _n */
	e = s + strlen(s);
	if(generic && e-s > 2 && strcmp(e-2, "_n") == 0) {
		generic = 0;
		e -= 2;
	}
#define	is(x)	(e-s == strlen(x) && strncmp(s, x, e-s) == 0)
#define	need(x)	if(na < (x)) goto few
#define	ind(x)	new1(OIND, cast(done(x), typ(TIND, u)), Z)

	if(!generic && !isint(t) && t->etype != TIND) {
		/* a float is loaded and stored whole; the rest has no name here */
		if(typefd[t->etype] && !sync) {
			if(is("load"))
				return new1(OIND, p, Z);
			if(is("store") || is("init")) {
				need(2);
				return cast(new1(OAS, new1(OIND, p, Z), done(a[1])), types[TVOID]);
			}
		}
		diag(n, "%s: not implemented for type %T", n->left->sym->name, t);
		return Z;
	}

	if(is("load")) {
		if(!generic)
			return atomload(p, u);
		need(2);
		return cast(new1(OAS, ind(a[1]), atomload(p, u)), types[TVOID]);
	}
	if(is("store") || is("init")) {
		need(2);
		return cast(atomcall(p, generic? ind(a[1]): cast(done(a[1]), u),
			opflags(AXCHG, u, u), u), types[TVOID]);
	}
	if(is("exchange") && generic) {
		need(3);
		return cast(new1(OAS, ind(a[2]),
			atomcall(p, ind(a[1]), opflags(AXCHG, u, u), u)), types[TVOID]);
	}
	if(is("compare_exchange") || is("compare_exchange_strong") || is("compare_exchange_weak")) {
		need(3);
		return libcall("_atomcas", "ippUi", args2(p, args3(done(a[1]),
			cast(generic? ind(a[2]): cast(done(a[2]), u), types[TUVLONG]),
			cst(u->width, types[TINT]))));
	}
	if(sync && (is("bool_compare_and_swap") || is("val_compare_and_swap"))) {
		need(3);
		p = libcall("_atomcasv", "UpUUi", args2(p, args3(
			cast(cast(done(a[1]), u), types[TUVLONG]),
			cast(cast(done(a[2]), u), types[TUVLONG]),
			cst(u->width | (*s == 'b')<<8, types[TINT]))));
		return cast(p, *s == 'b'? types[TINT]: u);
	}
	if(is("test_and_set"))
		return cast(atomcall(p, cst(1, types[TINT]), opflags(AXCHG, u, u), u), types[TINT]);
	if(is("clear") || sync && is("lock_release"))
		return cast(atomcall(p, cst(0, types[TINT]), opflags(AXCHG, u, u), u), types[TVOID]);
	if(sync && is("lock_test_and_set"))
		op = AXCHG;
	else if(is("exchange"))
		op = AXCHG;
	else if(sync && e-s > 10 && strncmp(s, "fetch_and_", 10) == 0)
		op = atomname(s+10, e-s-10);
	else if(!sync && e-s > 6 && strncmp(s, "fetch_", 6) == 0)
		op = atomname(s+6, e-s-6);
	else if(sync && e-s > 10 && strncmp(e-10, "_and_fetch", 10) == 0)
		op = atomname(s, e-s-10);
	else if(!sync && e-s > 6 && strncmp(e-6, "_fetch", 6) == 0)
		op = atomname(s, e-s-6);
	else
		op = -1;
	if(op < 0) {
		diag(n, "%s: no such builtin", n->left->sym->name);
		return Z;
	}
	if(strncmp(e-6, "_fetch", 6) == 0)
		op |= ANEW;
	need(2);
	if(!isint(t) && t->etype != TIND) {
		diag(n, "%s: not implemented for type %T", n->left->sym->name, t);
		return Z;
	}
	if(!isint(a[1]->type) && a[1]->type->etype != TIND) {
		diag(n, "%s: argument of type %T", n->left->sym->name, a[1]->type);
		return Z;
	}
	/* C11's count objects; GNU's count bytes */
	if((op&0xff) == AXCHG)
		a[1] = cast(done(a[1]), u);
	else if(c11 && u->etype == TIND && u->link->width > 0)
		a[1] = new1(OMUL, cast(done(a[1]), types[TVLONG]), cst(u->link->width, types[TVLONG]));
	else
		a[1] = done(a[1]);
	return atomcall(p, a[1], opflags(op, u, u), u);
few:
	diag(n, "%s: not enough arguments", n->left->sym->name);
	return Z;
#undef is
#undef need
#undef ind
}

/* v as an unsigned number of w bytes */
static uvlong
lowbytes(vlong v, int w)
{
	if(w >= 8)
		return v;
	return v & ((1ULL<<(w*8)) - 1);
}

static int
popc(uvlong v)
{
	int i;

	for(i = 0; v; i++)
		v &= v-1;
	return i;
}

static int
ctz(uvlong v)
{
	int i;

	for(i = 0; !(v&1); i++)
		v >>= 1;
	return i;
}

static uvlong
bswap(uvlong v, int w)
{
	uvlong r;

	r = 0;
	while(w-- > 0) {
		r = r<<8 | v&0xff;
		v >>= 8;
	}
	return r;
}

/*
 * clz, ctz, popcount, parity, ffs, clrsb and bswap; l, ll and g are the
 * other widths.  A constant gives a constant, for an initializer and #if-less
 * tests.
 */
static Node*
bits(Node *n, char *s, Node **a, int na)
{
	static struct { char *name, *f4, *f8; } tab[] = {
		"popcount",	"__popcountsi2",	"__popcountdi2",
		"parity",	"__paritysi2",	"__paritydi2",
		"clrsb",	"__clrsbsi2",	"__clrsbdi2",
		"clz",		"__clzsi2",	"__clzdi2",
		"ctz",		"__ctzsi2",	"__ctzdi2",
		"ffs",		"__ffssi2",	"__ffsdi2",
		nil,
	};
	int i, w, l, narrow;
	uvlong v;
	char *e;
	Node *r, *x;

	if(na < 1)
		return Z;
	if(strncmp(s, "bswap", 5) == 0) {
		w = atoi(s+5)/8;
		if(w != 2 && w != 4 && w != 8 || na != 1 || !isint(a[0]->type))
			return Z;
		if(w == 2)
			x = cast(done(a[0]), types[TUSHORT]);
		else
			x = cast(done(a[0]), types[w == 4? TUINT: TUVLONG]);
		if(a[0]->op == OCONST)
			return cst(bswap(lowbytes(a[0]->vconst, w), w),
				types[w == 2? TUSHORT: w == 4? TUINT: TUVLONG]);
		if(w == 8)
			return libcall("__bswapdi2", "UU", x);
		r = libcall("__bswapsi2", "uu", x);
		if(w == 2)
			r = cast(new1(OLSHR, r, cst(16, types[TINT])), types[TUSHORT]);
		return r;
	}
	for(i = 0; tab[i].name != nil; i++) {
		l = strlen(tab[i].name);
		if(strncmp(s, tab[i].name, l) == 0)
			break;
	}
	if(tab[i].name == nil)
		return Z;
	e = s+l;
	if(!isint(a[0]->type)) {
		diag(n, "%s: argument of type %T", n->left->sym->name, a[0]->type);
		return Z;
	}
	w = ewidth[TINT];
	if(strcmp(e, "l") == 0)
		w = ewidth[TLONG];
	else if(strcmp(e, "ll") == 0)
		w = ewidth[TVLONG];
	else if(strcmp(e, "g") == 0)
		w = a[0]->type->width;
	else if(*e != 0)
		return Z;
	if(a[0]->op == OCONST && *s != 'p' && lowbytes(a[0]->vconst, w) == 0 && strcmp(e, "g") == 0 && na == 2)
		return cast(done(a[1]), types[TINT]);
	if(a[0]->op == OCONST) {
		v = lowbytes(a[0]->vconst, w);
		if(strncmp(s, "popcount", 8) == 0)
			return cst(popc(v), types[TINT]);
		if(strncmp(s, "parity", 6) == 0)
			return cst(popc(v)&1, types[TINT]);
		if(strncmp(s, "ffs", 3) == 0)
			return cst(v == 0? 0: ctz(v)+1, types[TINT]);
		if(v != 0 && strncmp(s, "ctz", 3) == 0)
			return cst(ctz(v), types[TINT]);
		if(v != 0 && strncmp(s, "clz", 3) == 0) {
			for(l = 0; !(v>>(w*8-1)&1); l++)
				v <<= 1;
			return cst(l, types[TINT]);
		}
	}
	/* as unsigned of its own width first: -1 in a char has 8 bits */
	narrow = w < 4;
	x = done(a[0]);
	if(narrow)
		x = cast(x, types[w == 1? TUCHAR: TUSHORT]);
	if(narrow && strncmp(s, "clrsb", 5) == 0)
		return Z;
	if(*s == 'c' && strcmp(e, "g") == 0 && na == 2) {
		/* the second argument is the answer for 0 */
		x = args3(cast(x, types[TUVLONG]), cast(done(a[1]), types[TINT]),
			cst(w*8, types[TINT]));
		return libcall(strncmp(s, "clz", 3) == 0? "_clzg": "_ctzg", "iUii", x);
	}
	if(w == 8)
		return libcall(tab[i].f8, "iU", cast(x, types[TUVLONG]));
	r = libcall(tab[i].f4, "iu", cast(x, types[TUINT]));
	if(narrow && strncmp(s, "clz", 3) == 0)
		r = new1(OSUB, r, cst(32-w*8, types[TINT]));
	return r;
}

/* {add,sub,mul}_overflow, their _p, and the ones that name a type */
static Node*
overflow(Node *n, char *s, Node **a, int na)
{
	Type *t;
	Node *p;
	int op, i, how, et, isp;
	char *q;

	if(na != 3)
		return Z;
	q = s;
	et = 0;
	if(strncmp(q+1, "add", 3) == 0 || strncmp(q+1, "sub", 3) == 0 || strncmp(q+1, "mul", 3) == 0) {
		if(*q != 's' && *q != 'u')
			return Z;
		et = *q++;
	}
	if(strncmp(q, "add", 3) == 0)
		op = 0;
	else if(strncmp(q, "sub", 3) == 0)
		op = 1;
	else if(strncmp(q, "mul", 3) == 0)
		op = 2;
	else
		return Z;
	q += 3;
	if(et != 0) {
		i = TINT;
		if(*q == 'l') {
			q++;
			i = TLONG;
			if(*q == 'l') {
				q++;
				i = TVLONG;
			}
		}
		if(et == 'u')
			i++;		/* the unsigned type follows */
		a[0] = cast(done(a[0]), types[i]);
		a[1] = cast(done(a[1]), types[i]);
	}
	isp = strcmp(q, "_overflow_p") == 0;
	if(!isp && strcmp(q, "_overflow") != 0)
		return Z;
	if(isp) {
		t = a[2]->type;
		p = cst(0, typ(TIND, types[TVOID]));
	} else {
		if(a[2]->type->etype != TIND)
			goto bad;
		t = a[2]->type->link;
		p = done(a[2]);
	}
	if(!isint(t) || !isint(a[0]->type) || !isint(a[1]->type))
		goto bad;
	how = op;
	if(typeu[a[0]->type->etype])
		how |= 1<<4;
	if(typeu[a[1]->type->etype])
		how |= 1<<5;
	if(typeu[t->etype])
		how |= 1<<6;
	how |= t->width<<8;
	for(i = 0; i < 2; i++)
		a[i] = cast(a[i]->op == OCAST && et? a[i]: done(a[i]), types[TUVLONG]);
	return libcall("_overflow", "iUUpi",
		args2(a[0], args3(a[1], p, cst(how, types[TINT]))));
bad:
	diag(n, "%s: arguments of type %T, %T and %T", n->left->sym->name,
		a[0]->type, a[1]->type, a[2]->type);
	return Z;
}

static Node*
floats(char *s, Node **a, int na)
{
	static struct { char *name; int op; } cmp[] = {
		"isgreater",		OGT,
		"isgreaterequal",	OGE,
		"isless",		OLT,
		"islessequal",		OLE,
		nil,
	};
	char base[32];
	int i, f;
	Node *r;

	i = strlen(s);
	if(i == 0 || i >= sizeof base)
		return Z;
	strcpy(base, s);
	for(i = 0; cmp[i].name != nil; i++)
		if(na == 2 && strcmp(s, cmp[i].name) == 0)
			return new1(cmp[i].op, done(a[0]), done(a[1]));
	i = strlen(base);
	f = base[i-1];
	if(strcmp(s, "inf") != 0 && strcmp(s, "isinf") != 0 && strcmp(s, "huge_val") != 0
	&& (f == 'f' || f == 'l'))
		base[i-1] = 0;
	else
		f = 0;
	if(strcmp(base, "inf") == 0 || strcmp(base, "huge_val") == 0)
		r = libcall("Inf", "di", cst(1, types[TINT]));
	else if(strcmp(base, "nan") == 0 || strcmp(base, "nans") == 0)
		r = libcall("NaN", "d", Z);
	else {
		if(na != 1 || a[0]->type == T || !typefd[a[0]->type->etype])
			return Z;
		r = cast(done(a[0]), types[TDOUBLE]);
		if(strcmp(base, "isnan") == 0)
			return libcall("isNaN", "id", r);
		if(strcmp(base, "isinf") == 0 || strcmp(base, "isinf_sign") == 0)
			return libcall("isInf", "idi", args2(r, cst(0, types[TINT])));
		if(strcmp(base, "signbit") == 0)
			return libcall("__signbit", "id", r);
		if(strcmp(base, "isfinite") == 0 || strcmp(base, "finite") == 0)
			return libcall("_isfin", "id", r);
		return Z;
	}
	if(f == 'f')
		r = cast(r, types[TFLOAT]);
	return r;
}

/*
 * __builtin_x is the function x: as declared, or as in the table.  Last, since
 * a program's own bswap32() is likely to call __builtin_bswap32().
 */
static Node*
plain(char *s, Node **a, int na)
{
	Sym *f;
	Node *l, *r;
	int i;

	r = Z;
	for(i = na; --i >= 0;)
		r = r == Z? done(a[i]): args2(done(a[i]), r);

	f = slookup(s);
	if(f->type != T && f->type->etype == TFUNC
	&& (f->class == CEXTERN || f->class == CGLOBL || f->class == CSTATIC)) {
		l = new1(ONAME, Z, Z);
		l->sym = f;
		l->type = f->type;
		l->etype = TFUNC;
		l->xoffset = f->offset;
		l->class = f->class;
		return new1(OFUNC, l, r);
	}
	for(i = 0; protos[i].name != nil; i++)
		if(strcmp(s, protos[i].name) == 0)
			return libcall(s, protos[i].sig, r);
	return Z;
}

/* gcc's names for the memory orders are macros there and keywords here */
int
atomorder(char *s)
{
	static char *o[] = {
		"RELAXED", "CONSUME", "ACQUIRE", "RELEASE", "ACQ_REL", "SEQ_CST",
	};
	int i;

	for(i = 0; i < nelem(o)-1; i++)
		if(strcmp(s+9, o[i]) == 0)
			break;
	return i;
}

int
isbuiltin(char *s)
{
	return strncmp(s, "__builtin_", 10) == 0
	|| strncmp(s, "__atomic_", 9) == 0
	|| strncmp(s, "__c11_atomic_", 13) == 0
	|| strncmp(s, "__sync_", 7) == 0
	|| strcmp(s, "__asm__") == 0;
}

/*
 * asm(template : outputs : inputs : clobbers), as a call of __asm__() with
 * these four; gasm.c has the rest
 */
Node*
asmstmt(Node *tmpl, Node *outs, Node *ins, Node *clobs)
{
	Node *n;

	n = new(ONAME, Z, Z);
	n->sym = slookup("__asm__");
	n = new(OFUNC, n, new(OLIST, tmpl, new(OLIST, outs, new(OLIST, ins, clobs))));
	n->xoffset = 0;
	return n;
}

Node*
asmappend(Node *l, Node *n)
{
	Node *e;

	for(e = l; e->right != Z; e = e->right)
		;
	e->right = new(OLIST, n, Z);
	return l;
}

/*
 * [name] "constraint" (e).  A variable that was declared to be in a register,
 * register long n asm("r10"), is in it for an asm: that is gcc's constraint
 * "{r10}".
 */
Node*
asmoperand(Sym *name, Node *con, Node *e)
{
	Node *n;
	char *s, *c;

	if(e->op == ONAME && e->sym->asmreg != nil && e->sym->asmblock == e->sym->block
	&& e->class != CEXTERN && strpbrk(con->cstring, "rqQRg") != nil) {
		s = con->cstring;
		c = alloc(strlen(e->sym->asmreg) + 6);
		con->cstring = c;
		for(; *s == '=' || *s == '+' || *s == '&'; s++)
			*c++ = *s;
		strcpy(c, "{");
		strcat(c, e->sym->asmreg);
		strcat(c, "}");
	}
	n = new(OLIST, con, e);
	n->sym = name;
	return n;
}

/* n calls a builtin: put what it means in its place, before tcomo() */
int
builtin(Node *n)
{
	Node *a[Maxarg], *l, *r;
	char *s, *name;
	int na, i, nerr;

	name = n->left->sym->name;
	if(strcmp(name, "__asm__") == 0)
		return (*asmcalls)(n);
	s = name;
	nerr = nerrors;
	na = 0;
	for(l = n->right; l != Z; l = l->op == OLIST? l->right: Z) {
		if(na >= Maxarg)
			break;
		a[na++] = l->op == OLIST? l->left: l;
	}
	r = Z;
	if(strncmp(s, "__builtin_", 10) != 0) {
		for(i = 0; i < na; i++)
			if(tcom(a[i]))
				return 1;
		r = atomics(n, s, a, na);
		if(r == Z)
			goto bad;
		goto out;
	}
	s += 10;

	/* those that do not evaluate what they are given */
	if(strcmp(s, "constant_p") == 0 && na == 1) {
		complex(a[0]);
		if(a[0]->type == T)
			return 1;
		r = cst(a[0]->op == OCONST, types[TINT]);
		goto out;
	}
	if(strcmp(s, "choose_expr") == 0 && na == 3) {
		complex(a[0]);
		if(a[0]->op != OCONST) {
			diag(n, "%s: not a constant", name);
			return 1;
		}
		r = a[0]->vconst != 0? a[1]: a[2];
		goto out;
	}
	if((strcmp(s, "object_size") == 0 || strcmp(s, "dynamic_object_size") == 0) && na == 2) {
		complex(a[1]);
		r = cst(a[1]->op == OCONST && (a[1]->vconst & 2)? 0: -1, sigtype('z'));
		goto out;
	}
	if(strcmp(s, "unreachable") == 0 || strcmp(s, "trap") == 0) {
		r = libcall("abort", "V", Z);
		goto out;
	}
	if(strcmp(s, "prefetch") == 0 || strcmp(s, "assume") == 0
	|| strcmp(s, "cpu_init") == 0 || strcmp(s, "ia32_pause") == 0
	|| strcmp(s, "__clear_cache") == 0 && (thechar == '6' || thechar == '8')) {
		r = cast(cst(0, types[TINT]), types[TVOID]);
		goto out;
	}
	if(strcmp(s, "cpu_supports") == 0 || strcmp(s, "cpu_is") == 0) {
		r = cst(0, types[TINT]);
		goto out;
	}
	for(i = 0; i < na; i++) {
		if(tcom(a[i]))
			return 1;
		if(!side(a[i]))
			ccom(a[i]);
	}
	if((strcmp(s, "expect") == 0 && na == 2) || (strcmp(s, "expect_with_probability") == 0 && na == 3)) {
		r = done(a[0]);
		if(side(a[1]))
			r = new1(OCOMMA, done(a[1]), r);
		goto out;
	}
	if(strcmp(s, "assume_aligned") == 0 && na >= 2) {
		r = cast(done(a[0]), typ(TIND, types[TVOID]));
		goto out;
	}
	r = bits(n, s, a, na);
	if(r == Z && nerrors == nerr)
		r = overflow(n, s, a, na);
	if(r == Z && nerrors == nerr)
		r = floats(s, a, na);
	if(r == Z && nerrors == nerr)
		r = plain(s, a, na);
	if(r != Z)
		goto out;
bad:
	if(nerrors == nerr)
		diag(n, "%s: kencc does not have this builtin", name);
	return 1;
out:
	r->lineno = n->lineno;
	*n = *r;
	return 0;
}
