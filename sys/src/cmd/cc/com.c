#include "cc.h"

typedef struct Com Com;
struct Com
{
	int	n;
/*
 * 500 UPSTREAM, AND THE MISMATCH IS OURS RATHER THAN THE NUMBER BEING
 * WRONG.  Upstream's `cc' has no compound-literal lowering; APExp's
 * `dcl.c:clitzero()' has, and it emits **one assignment per uncovered
 * pointer-sized word** of the hidden auto -- a comma chain whose length
 * is the literal's SIZE IN WORDS.  We added the thing that feeds this
 * array and left the array as it was.
 *
 * `objtype=386 mk install' is what finally showed it, in muon:
 *
 *	parser.c:1228 comma list overflow
 *
 * which is the `};' of `*p = (struct parser){ .wk = wk, ... }'.
 * `struct parser' carries a `char msg[2048]', and `clitzero's body
 * stores one word at a time:
 *
 *	zt = ewidth[TIND] > ewidth[TLONG]? types[TVLONG]: types[TLONG];
 *
 * **8 bytes on amd64 and 4 on 386** -- so the same source needs about
 * 300 nodes on amd64 and about 600 on 386.  *One fits under 500 and
 * the other does not*, which is why this compiled for years on the
 * only target anyone built.  `clitzero's own comment predicted the
 * shape ("THE COST IS LINEAR ... recorded rather than capped") and
 * guessed the literals here were small; `struct parser' is not.
 *
 * The array is a STACK local in `comma()', which `commas()' re-enters,
 * so this costs per frame: 2000 pointers is 8K on a 32-bit target and
 * 16K on a 64-bit one, and the nesting depth is an expression's, not a
 * program's.  That is the reason it is 2000 and not 20000.
 *
 * **THIS IS A CAP RAISE AND NOT THE FIX.**  600 straight-line stores
 * for one compound literal is bad code on 386 and 300 is bad code on
 * amd64; the cap only stops it being a fatal.  The real repair is for
 * `clitzero' to stop emitting per-word stores for a large uncovered
 * region -- assigning a zeroed static of the same type is ONE node and
 * `sugen' already knows how to copy a struct.  Not done here because a
 * `cc/' change cannot be tested on the build host, and this round was
 * unblocking a cross build rather than rewriting the lowering.
 */
	Node	*t[2000];
};

int compar(Node*, int);
static void comma(Node*);
static Node*	commas(Com*, Node*);

static void complex1(Node*, int);

void
complex(Node *n)
{
	complex1(n, 0);
}

/* the same, where only n != 0 matters */
void
complextest(Node *n)
{
	complex1(n, 1);
}

/* the same, where nobody wants the value */
void
complexvoid(Node *n)
{
	complex1(n, -1);
}

static void
complex1(Node *n, int test)
{
	Node *t;

	if(n == Z)
		return;

	nearln = n->lineno;
	if(debug['t'])
		if(n->op != OCONST)
			prtree(n, "pre complex");
	if(tcom(n))
		return;
	if(atomseen)
		atomreads(n, 0);
	if(bitseen) {
		if(test < 0)
			bitunused(n);
		bitreads(n);
	}
	if(test > 0 && n->type != T && iscmplx(n->type->etype)) {
		t = new1(OXXX, Z, Z);
		*t = *n;
		*n = *cplxtest(t);
	}
	if(debug['y'] || 1)
		comma(n);
	if(debug['t'])
		if(n->op != OCONST)
			prtree(n, "t complex");
	ccom(n);
	if(debug['t'])
		if(n->op != OCONST)
			prtree(n, "c complex");
	acom(n);
	if(debug['t'])
		if(n->op != OCONST)
			prtree(n, "a complex");
	xcom(n);
	if(debug['t'])
		if(n->op != OCONST)
			prtree(n, "x complex");
}

/*
 * evaluate types
 * evaluate lvalues (addable == 1)
 */
enum
{
	ADDROF	= 1<<0,
	CASTOF	= 1<<1,
	ADDROP	= 1<<2,
};

/*
 * C99 6.3.1.2: when any scalar value is converted to _Bool, the result
 * is 0 if the value compares equal to 0, and 1 otherwise. It is a
 * comparison, not a truncation.
 *
 * kencc has no TBOOL etype -- bool is unsigned char (lex.c, and see
 * typebool in cc.h) -- so without this, converting to bool keeps the
 * low byte. Every 8-byte-aligned pointer then converts to something
 * whose bit 0 is 0, and (bool)256 is 0 as well. Perl's
 *
 *	#define OpMAYBESIB_set(o, sib, parent) \
 *	    ((o)->op_moresib = cBOOL(sib), ...)
 *
 * with cBOOL(x) being ((bool)(x)), is the case that found this: every
 * op in a compiled program got op_moresib = 0 beside a perfectly good
 * op_sibparent, so Perl_op_linklist saw no siblings, every statement
 * list collapsed to its first element, and a program compiled and then
 * executed almost nothing -- silently, exit status 0.
 *
 * n is already type-checked; !! needs nothing but int, which is what
 * tcomo's ONOT case gives it.
 */
static Node*
boolnorm(Node *n)
{
	Node *q;

	q = new1(ONOT, n, Z);
	q->type = types[TINT];
	q = new1(ONOT, q, Z);
	q->type = types[TINT];
	return q;
}

/* may a value of type r, or this constant, be converted to t unchanged? */
static int
fitsin(Node *r, Type *t)
{
	Type *rt;
	vlong v;

	rt = r->type;
	if(typefd[t->etype]) {
		if(!typefd[rt->etype])
			return 1;	/* as before: converted to t */
		if(rt->width <= t->width)
			return 1;
		return r->op == OCONST && fitsfloat(r->fconst);
	}
	/* from int up, the operation is unsigned if either side is */
	if(t->width >= ewidth[TINT] && rt->width <= t->width)
		return 1;
	if(rt->width > t->width && typeu[rt->etype] && !typeu[t->etype])
		return 0;	/* E1 itself is to be made unsigned, and wider */
	if(r->op == OCONST) {
		v = r->vconst;
		if(typeu[t->etype])
			return v >= 0 && v < 1LL<<(t->width*8);
		return v >= -(1LL<<(t->width*8-1)) && v < 1LL<<(t->width*8-1);
	}
	if(rt->width == t->width)
		return typeu[t->etype] == typeu[rt->etype];
	return rt->width < t->width && (typeu[rt->etype] || !typeu[t->etype]);
}

Node*
copytree(Node *n)
{
	Node *c;

	if(n == Z)
		return Z;
	c = new(OXXX, Z, Z);
	*c = *n;
	c->left = copytree(n->left);
	c->right = copytree(n->right);
	return c;
}

/* a tree that tcom has seen already */
static Node*
typed(Node *n)
{
	n = new1(ODOTDOT, n, Z);
	n->type = n->left->type;
	return n;
}

/*
 * E1 op= E2 is E1 = E1 op E2 with E1 evaluated once, and op happens in the
 * type that the two promote to.  The code generators do it in the type of
 * E1, for which the cases below convert E2 to that type.  Where that gives
 * another answer, write the assignment out:
 *
 *	uchar c; c /= 257;	divided by 1
 *	int i; i %= 0x100000007LL;	i % 7
 *	float f; f *= 1.1;	multiplied by (float)1.1
 *	bool b; b += 2;		left 2 or 3 in b
 *
 * n is an assignment whose operands have been through tcom.  Returns 1
 * if it has been rewritten and must go through tcom itself.
 */
static int
asopwide(Node *n)
{
	Node *l, *r, *p, *a, *b;
	Type *t;
	int o, cx;

	l = n->left;
	r = n->right;
	t = l->type;
	if(t == T || r->type == T)
		return 0;
	cx = iscmplx(t->etype) || iscmplx(r->type->etype);
	if(!cx) {
		if(!typechlpfd[t->etype] && !typev[t->etype] || t->etype == TIND)
			return 0;
		if(!typechlpfd[r->type->etype] && !typev[r->type->etype] || r->type->etype == TIND)
			return 0;
	}
	switch(n->op) {
	default:
		return 0;
	case OASADD:	o = OADD; break;
	case OASSUB:	o = OSUB; break;
	case OASMUL:	o = OMUL; break;
	case OASDIV:	o = ODIV; break;
	case OASMOD:	o = OMOD; break;
	case OASOR:	o = OOR; break;
	case OASXOR:	o = OXOR; break;
	case OASASHL:	o = OASHL; break;
	}
	if(cx) {
		if(o != OADD && o != OSUB && o != OMUL && o != ODIV)
			return 0;
	} else if(t->isbool) {
		if(o == OOR || o == OXOR) {
			if(r->type->isbool)
				return 0;
			switch(r->op) {
			case OCONST:
				if((r->vconst & ~1LL) == 0)
					return 0;
				break;
			case OEQ: case ONE:
			case OLT: case OLE: case OGE: case OGT:
			case OLO: case OLS: case OHS: case OHI:
			case ONOT: case OANDAND: case OOROR:
				return 0;
			}
		}
	} else if(typefd[t->etype]) {
		if(fitsin(r, t))
			return 0;
	} else {
		/* the low bits of the others do not depend on the width */
		if(o != ODIV && o != OMOD || typefd[r->type->etype])
			return 0;
		/* and 6c and 8c read 32 bits of a char to divide it by a constant */
		if(t->width >= ewidth[TINT] && fitsin(r, t))
			return 0;
	}

	if(!side(l)) {
		a = typed(l);
		b = typed(copytree(l));
		p = Z;
	} else {
		if(l->op == OBIT || l->type->nbits)
			return 0;	/* no address */
		p = tmpauto(typ(TIND, t), "as");
		a = new1(OIND, copytree(p), Z);
		b = new1(OIND, copytree(p), Z);
		l = new1(OADDR, l, Z);
		l->type = p->type;
		p = new1(OAS, p, typed(l));
	}
	b = new1(o, b, typed(r));
	a = new1(OAS, a, b);
	if(p != Z)
		a = new1(OCOMMA, p, a);
	*n = *a;
	return 1;
}

int
tcom(Node *n)
{

	return tcomo(n, ADDROF);
}

int
tcomo(Node *n, int f)
{
	Node *l, *r;
	Type *t;
	int o, uns;

	if(n == Z) {
		diag(Z, "Z in tcom");
		errorexit();
	}
	n->addable = 0;
	l = n->left;
	r = n->right;

	if(atomseen)
	switch(n->op) {
	case OAS:
	case OASADD:
	case OASSUB:
	case OASMUL:
	case OASLMUL:
	case OASDIV:
	case OASLDIV:
	case OASMOD:
	case OASLMOD:
	case OASAND:
	case OASOR:
	case OASXOR:
	case OASASHL:
	case OASASHR:
	case OASLSHR:
	case OPREINC:
	case OPREDEC:
	case OPOSTINC:
	case OPOSTDEC:
		o = atomas(n);
		if(o < 0)
			goto bad;
		if(o > 0)
			return tcomo(n, f);
		l = n->left;
		break;
	}
	if(bitseen)
	switch(n->op) {
	case OAS:
	case OASI:
	case OASADD:
	case OASSUB:
	case OASMUL:
	case OASLMUL:
	case OASDIV:
	case OASLDIV:
	case OASMOD:
	case OASLMOD:
	case OASAND:
	case OASOR:
	case OASXOR:
	case OASASHL:
	case OASASHR:
	case OASLSHR:
	case OPREINC:
	case OPREDEC:
	case OPOSTINC:
	case OPOSTDEC:
		o = bitas(n);
		if(o < 0)
			goto bad;
		if(o > 0)
			return tcomo(n, f);
		l = n->left;
		break;
	}

	switch(n->op) {
	default:
		diag(n, "unknown op in type complex: %O", n->op);
		goto bad;

	case OBIT:
		if(tcom(l))
			goto bad;
		n->addable = l->addable;
		break;

	case ODOTDOT:
		/*
		 * tcom has already been called on this subtree
		 */
		*n = *n->left;
		if(n->type == T)
			goto bad;
		break;

	case OCAST:
		if(n->type == T)
			break;
		if(n->type->width == types[TLONG]->width) {
			if(tcomo(l, ADDROF|CASTOF))
				goto bad;
		} else
			if(tcom(l))
				goto bad;
		if(isfunct(n))
			break;
		if(iscmplx(n->type->etype) && !iscmplx(l->type->etype) ||
		   iscmplx(l->type->etype) && n->type->etype != TVOID) {
			if(iscmplx(l->type->etype) && !iscmplx(n->type->etype) &&
			   tcompat(n, types[TDOUBLE], n->type, tcast))
				goto bad;
			*n = *cplxconv(l, n->type);
			break;
		}
		if(tcompat(n, l->type, n->type, tcast))
			goto bad;
		if(n->type->isbool && (l->type == T || !l->type->isbool))
			n->left = boolnorm(l);
		break;

	case ORETURN:
		if(l == Z) {
			if(n->type->etype != TVOID)
				warn(n, "null return of a typed function");
			break;
		}
		if(tcom(l))
			goto bad;
		l = cplxconv(l, n->type);
		n->left = l;
		if(iscmplx(n->type->etype) && iscmplx(l->type->etype))
			break;
		typeext(n->type, l);
		if(tcompat(n, n->type, l->type, tasign))
			break;
		constas(n, n->type, l->type);
		/* returning is a conversion too; see the OAS case */
		if(n->type->isbool && !l->type->isbool) {
			l = boolnorm(l);
			n->left = l;
		}
		if(!sametype(n->type, l->type)) {
			l = new1(OCAST, l, Z);
			l->type = n->type;
			n->left = l;
		}
		break;

	case OASI:	/* same as as, but no test for const or lvalue (init1 guarantees CAUTO target) */
		n->op = OAS;
		o = tcom(l);
		if(o | tcom(r))
			goto bad;

		r = cplxconv(r, l->type);
		n->right = r;
		typeext(l->type, r);
		if(tcompat(n, l->type, r->type, tasign))
			goto bad;
		/* initialising converts; see the OAS case below */
		if(l->type->isbool && !r->type->isbool) {
			r = boolnorm(r);
			n->right = r;
		}
		if(!sametype(l->type, r->type)) {
			r = new1(OCAST, r, Z);
			r->type = l->type;
			n->right = r;
		}
		n->type = l->type;
		break;

	case OAS:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		/* ONAME/OIND/ODOT after successful tcom are always lvalues;
		 * tcom's ONAME/OIND case sets addable=1, and arrays/funcs are
		 * transformed to OADDR by addaddr (so l->op wouldn't be ONAME).
		 * Workaround for kencc bug: addable can be 0 here for ONAME locals. */
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		/*
		 * The bypass above was suspected of being how a register PAIR
		 * reached `naddr' on the 386 cross build (`ar.c:586', reduced
		 * to `sys/lib/tests/regpair-min.c'): a node the front end
		 * knows is not addressable, handed to a code generator that
		 * assumes it is.  A once-per-file notice was put here to say
		 * whether `addable == 0' ever actually arrives, and **it never
		 * fired** -- the bypass is innocent, and the real cause was
		 * `typesuv' having lost TVLONG/TUVLONG in `sub.c'.  The notice
		 * is gone; what it measured is recorded here so the same
		 * suspicion is not raised twice.  `docs/notes/kencc.md' has
		 * the round.
		 */
		if(isfunct(n))
			break;
		r = cplxconv(r, l->type);
		n->right = r;
		typeext(l->type, r);
		if(tcompat(n, l->type, r->type, tasign))
			goto bad;
		constas(n, l->type, r->type);
		/*
		 * Assigning to a bool converts, so the same comparison
		 * applies. It has to happen before the sametype test
		 * below, which sees only etypes and so would let an
		 * unsigned char through with no cast at all.
		 */
		if(l->type->isbool && !r->type->isbool) {
			r = boolnorm(r);
			n->right = r;
		}
		if(!sametype(l->type, r->type)) {
			r = new1(OCAST, r, Z);
			r->type = l->type;
			n->right = r;
		}
		n->type = l->type;
		break;

	case OASADD:
	case OASSUB:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		if(isfunct(n))
			break;
		if(asopwide(n))
			return tcomo(n, f);
		typeext1(l->type, r);
		if(tcompat(n, l->type, r->type, tasadd))
			goto bad;
		constas(n, l->type, r->type);
		t = l->type;
		arith(n, 0);
		while(n->left->op == OCAST)
			n->left = n->left->left;
		if(!mixedasop(t, n->type)) {
			if(!sametype(t, n->type)) {
				r = new1(OCAST, n->right, Z);
				r->type = t;
				n->right = r;
				n->type = t;
			}
		} else
			n->type = t;
		break;

	case OASMUL:
	case OASLMUL:
	case OASDIV:
	case OASLDIV:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		if(isfunct(n))
			break;
		if(asopwide(n))
			return tcomo(n, f);
		typeext1(l->type, r);
		if(tcompat(n, l->type, r->type, tmul))
			goto bad;
		constas(n, l->type, r->type);
		t = l->type;
		arith(n, 0);
		while(n->left->op == OCAST)
			n->left = n->left->left;
		/*
		 * C99 6.5.16.2p3: "E1 op= E2" is equivalent to
		 * "E1 = E1 op (E2)", so the usual arithmetic conversions
		 * apply to the operation and only the result is converted
		 * back to E1's type. The operation is therefore performed
		 * in arith()'s promoted type, and that is what decides
		 * whether it is signed.
		 *
		 * Read it here, before the branches below overwrite
		 * n->type with t. They used to leave the test reading
		 * E1's type instead, so a signed lvalue with an unsigned
		 * operand divided signed:
		 *
		 *   vlong rv1 = -1, rv2 = 2;
		 *   rv1 /= (uvlong)rv2;   gave 0, not 0x7fffffffffffffff
		 *
		 * mixedasop only spots an integer lvalue with a floating
		 * operand, so a signed/unsigned pair never reached it.
		 * See sys/lib/tests/compound-assign-test.c.
		 */
		uns = typeu[n->type->etype];
		if(!mixedasop(t, n->type)) {
			if(!sametype(t, n->type)) {
				r = new1(OCAST, n->right, Z);
				r->type = t;
				n->right = r;
				n->type = t;
			}
		} else {
			n->type = t;
			break;
		}
		if(uns) {
			if(n->op == OASDIV)
				n->op = OASLDIV;
			if(n->op == OASMUL)
				n->op = OASLMUL;
		}
		break;

	case OASLSHR:
	case OASASHR:
	case OASASHL:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		if(isfunct(n))
			break;
		if(asopwide(n))
			return tcomo(n, f);
		if(tcompat(n, l->type, r->type, tand))
			goto bad;
		n->type = l->type;
		n->right = new1(OCAST, r, Z);
		n->right->type = types[TINT];
		if(typeu[n->type->etype]) {
			if(n->op == OASASHR)
				n->op = OASLSHR;
		}
		break;

	case OASMOD:
	case OASLMOD:
	case OASOR:
	case OASAND:
	case OASXOR:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		if(isfunct(n))
			break;
		if(asopwide(n))
			return tcomo(n, f);
		if(tcompat(n, l->type, r->type, tand))
			goto bad;
		t = l->type;
		arith(n, 0);
		while(n->left->op == OCAST)
			n->left = n->left->left;
		/* as for OASDIV above */
		uns = typeu[n->type->etype];
		if(!mixedasop(t, n->type)) {
			if(!sametype(t, n->type)) {
				r = new1(OCAST, n->right, Z);
				r->type = t;
				n->right = r;
				n->type = t;
			}
		}else
			n->type = t;
		if(uns) {
			if(n->op == OASMOD)
				n->op = OASLMOD;
		}
		break;

	case OPREINC:
	case OPREDEC:
	case OPOSTINC:
	case OPOSTDEC:
		if(tcom(l))
			goto bad;
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		if(isfunct(n))
			break;
		if(tcompat(n, l->type, types[TINT], tadd))
			goto bad;
		n->type = l->type;
		if(n->type->etype == TIND)
		if(n->type->link->width < 1) {
			snap(n->type->link);
			if(n->type->link->width < 1)
				diag(n, "inc/dec of a void pointer");
		}
		break;

	case OEQ:
	case ONE:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(iscmplx(l->type->etype) || iscmplx(r->type->etype)) {
			cplxarith(n);
			n->type = types[TINT];
			break;
		}
		typeext(l->type, r);
		typeext(r->type, l);
		if(tcompat(n, l->type, r->type, trel))
			goto bad;
		arith(n, 0);
		n->type = types[TINT];
		break;

	case OLT:
	case OGE:
	case OGT:
	case OLE:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		typeext1(l->type, r);
		typeext1(r->type, l);
		if(tcompat(n, l->type, r->type, trel))
			goto bad;
		arith(n, 0);
		if(typeu[n->type->etype])
			n->op = logrel[relindex(n->op)];
		n->type = types[TINT];
		break;

	case OCOND:
		o = tcom(l);
		o |= tcom(r->left);
		if(o | tcom(r->right))
			goto bad;
		n->left = cplxtest(l);
		if(iscmplx(r->left->type->etype) != iscmplx(r->right->type->etype) ||
		   iscmplx(r->left->type->etype) && !sametype(r->left->type, r->right->type)) {
			t = cplxcommon(r->left->type, r->right->type);
			r->left = cplxconv(r->left, t);
			r->right = cplxconv(r->right, t);
		}
		if(r->right->type->etype == TIND && zpconst(r->left)) {
			r->type = r->right->type;
			r->left->type = r->right->type;
			r->left->vconst = 0;
		}
		if(r->left->type->etype == TIND && zpconst(r->right)) {
			r->type = r->left->type;
			r->right->type = r->left->type;
			r->right->vconst = 0;
		}
		/*
		 * C99 6.5.15p6: one arm a pointer to void and the other a
		 * pointer to an object type (a null pointer constant was
		 * settled above) gives a pointer to VOID.  arith() keeps
		 * one side's pointer type, so `c ? (void*)buf : malloc_char()'
		 * came out `char *' and refused to assign to a `long *' --
		 * Xaw's XawStackAlloc, Private.h:35.  It has to come before
		 * the sametype() test, which calls void* and char* the same
		 * and takes the RIGHT arm's type -- so only the void-first
		 * order failed.
		 */
		if(r->left->type->etype == TIND && r->right->type->etype == TIND &&
		   r->left->type->link != T && r->right->type->link != T &&
		   (r->left->type->link->etype == TVOID ||
		    r->right->type->link->etype == TVOID)) {
			t = r->left->type->link->etype == TVOID ?
				r->left->type : r->right->type;
			if(r->left->type != t) {
				r->left = new1(OCAST, r->left, Z);
				r->left->type = t;
			}
			if(r->right->type != t) {
				r->right = new1(OCAST, r->right, Z);
				r->right->type = t;
			}
			r->type = t;
			n->type = t;
			break;
		}
		if(sametype(r->right->type, r->left->type)) {
			r->type = r->right->type;
			n->type = r->type;
			break;
		}
		if(tcompat(r, r->left->type, r->right->type, trel))
			goto bad;
		arith(r, 0);
		n->type = r->type;
		break;

	case OADD:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(iscmplx(l->type->etype) || iscmplx(r->type->etype)) {
			cplxarith(n);
			break;
		}
		if(tcompat(n, l->type, r->type, tadd))
			goto bad;
		arith(n, 1);
		break;

	case OSUB:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(iscmplx(l->type->etype) || iscmplx(r->type->etype)) {
			cplxarith(n);
			break;
		}
		if(tcompat(n, l->type, r->type, tsub))
			goto bad;
		arith(n, 1);
		break;

	case OMUL:
	case OLMUL:
	case ODIV:
	case OLDIV:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(iscmplx(l->type->etype) || iscmplx(r->type->etype)) {
			cplxarith(n);
			break;
		}
		if(tcompat(n, l->type, r->type, tmul))
			goto bad;
		arith(n, 1);
		if(typeu[n->type->etype]) {
			if(n->op == ODIV)
				n->op = OLDIV;
			if(n->op == OMUL)
				n->op = OLMUL;
		}
		break;

	case OLSHR:
	case OASHL:
	case OASHR:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(tcompat(n, l->type, r->type, tand))
			goto bad;
		n->right = Z;
		arith(n, 1);
		n->right = new1(OCAST, r, Z);
		n->right->type = types[TINT];
		if(typeu[n->type->etype])
			if(n->op == OASHR)
				n->op = OLSHR;
		break;

	case OAND:
	case OOR:
	case OXOR:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(tcompat(n, l->type, r->type, tand))
			goto bad;
		arith(n, 1);
		break;

	case OMOD:
	case OLMOD:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		if(isfunct(n))
			break;
		if(tcompat(n, l->type, r->type, tand))
			goto bad;
		arith(n, 1);
		if(typeu[n->type->etype])
			n->op = OLMOD;
		break;

	case OPOS:
		if(tcom(l))
			goto bad;
		if(isfunct(n))
			break;
		/*
		 * Unary + is the value of its operand (C99 6.5.3.3p2).
		 * Rewriting it as 0 + x below is a way of applying the
		 * integer promotions; floating point has none to apply,
		 * and the rewrite is wrong there -- 0.0 + -0.0 is +0.0,
		 * so +(-0.0) lost its sign.
		 */
		if(typefd[l->type->etype]) {
			*n = *l;
			break;
		}

		r = l;
		l = new(OCONST, Z, Z);
		l->vconst = 0;
		l->type = types[TINT];
		n->op = OADD;
		n->right = r;
		n->left = l;

		if(tcom(l))
			goto bad;
		if(tcompat(n, l->type, r->type, tsub))
			goto bad;
		arith(n, 1);
		break;

	case ONEG:
		if(tcom(l))
			goto bad;
		if(isfunct(n))
			break;
		if(iscmplx(l->type->etype)) {
			n->type = l->type;
			cplxarith(n);
			break;
		}
		if(!machcap(n)) {
			r = l;
			l = new(OCONST, Z, Z);
			l->vconst = 0;
			l->type = types[TINT];
			n->op = OSUB;
			n->right = r;
			n->left = l;

			if(tcom(l))
				goto bad;
			if(tcompat(n, l->type, r->type, tsub))
				goto bad;
		}
		arith(n, 1);
		break;

	case OCOM:
		if(tcom(l))
			goto bad;
		if(isfunct(n))
			break;

		if(!machcap(n)) {
			r = l;
			l = new(OCONST, Z, Z);
			l->vconst = -1;
			l->type = types[TINT];
			n->op = OXOR;
			n->right = r;
			n->left = l;

			if(tcom(l))
				goto bad;
			if(tcompat(n, l->type, r->type, tand))
				goto bad;
		}
		arith(n, 1);
		break;

	case ONOT:
		if(tcom(l))
			goto bad;
		if(isfunct(n))
			break;
		l = cplxtest(l);
		n->left = l;
		if(tcompat(n, T, l->type, tnot))
			goto bad;
		n->type = types[TINT];
		break;

	case OANDAND:
	case OOROR:
		o = tcom(l);
		if(o | tcom(r))
			goto bad;
		l = cplxtest(l);
		n->left = l;
		r = cplxtest(r);
		n->right = r;
		if(tcompat(n, T, l->type, tnot) |
		   tcompat(n, T, r->type, tnot))
			goto bad;
		n->type = types[TINT];
		break;

	case OLIST:		/* compound literal initialiser list */
	case OCOMMA:
		/*
		 * The right operand carries the comma's type, so it has to be
		 * typed with the flags this node was typed with -- not with
		 * tcom(), which is tcomo(..., ADDROF) and so decays an array
		 * to a pointer at the bottom of this function.
		 *
		 * sizeof is the case that cares. It types its operand with
		 * tcomo(l, 0) precisely to keep an array an array, and an
		 * array compound literal reaches it as OCOMMA(init, ONAME)
		 * from compoundlit(). Decaying the ONAME made every such
		 * sizeof the size of a pointer:
		 *
		 *	sizeof((int[]){1,2,3,4,5,6,7})		8, not 28
		 *	sizeof((char const *[]){"a",...,"e"})	8, not 40
		 *
		 * which silently breaks the standard way of counting variadic
		 * arguments,
		 *
		 *	#define ARRAY_CARDINALITY(a) (sizeof (a) / sizeof (*(a)))
		 *	ARRAY_CARDINALITY (((char const *[]) {__VA_ARGS__}))
		 *
		 * used by gnulib and by bison, where it made every muscle key
		 * come out as its first fragment alone. Note it reads as 1
		 * rather than 0, since sizeof the element is a pointer too.
		 *
		 * The left operand is evaluated only for its side effects, so
		 * tcom() stays right for it.
		 */
		o = tcom(l);
		if(o | tcomo(r, f))
			goto bad;
		n->type = r->type;
		/*
		 * Propagate lvalue-ness from the right child to the OCOMMA node
		 * so that &(type){...} compound literals are addressable (C99 §6.5.2.5p4).
		 * Guard: only for scalar/pointer types.  Complex and struct/union OCOMMA
		 * nodes (built by cmplx.c) must NOT be marked addable — they are handled
		 * by sugen(), not cgen(), and marking them addable causes "unknown type in
		 * regalloc" errors when cgen tries to load them into a register.
		 */
		if(r->addable && n->type != T
		&& !iscmplx(n->type->etype) && !typesu[n->type->etype])
			n->addable = 1;
		break;

	case OINIT:		/* compound literal initialiser */
		if(l != Z)
			if(tcom(l))
				goto bad;
		if(n->type == T)
			n->type = l != Z && l->type != T ? l->type : types[TINT];
		break;


	case OSIGN:	/* extension signof(type) returns a hash */
		if(l != Z) {
			if(l->op != OSTRING && l->op != OLSTRING)
				if(tcomo(l, 0))
					goto bad;
			if(l->op == OBIT) {
				diag(n, "signof bitfield");
				goto bad;
			}
			n->type = l->type;
		}
		if(n->type == T)
			goto bad;
		if(n->type->width < 0) {
			diag(n, "signof undefined type");
			goto bad;
		}
		n->op = OCONST;
		n->left = Z;
		n->right = Z;
		n->vconst = convvtox(signature(n->type), TULONG);
		n->type = types[TULONG];
		break;

	case OSIZE:
		if(l != Z) {
			if(l->op != OSTRING && l->op != OLSTRING)
				if(tcomo(l, 0))
					goto bad;
			if(l->op == OBIT) {
				diag(n, "sizeof bitfield");
				goto bad;
			}
			n->type = l->type;
		}
		if(n->type == T)
			goto bad;
		/*
		 * VLA: sizeof returns the runtime byte count stored in the
		 * hidden _vlaN auto variable rather than the static width
		 * (which is 0 for VLAs).  Rewrite the node in-place to an
		 * ONAME load of vlasizevar; type is long (same as the hidden var).
		 */
		if(n->type->vla && n->type->vlasizevar != Z) {
			Node *sv = n->type->vlasizevar;
			n->op    = sv->op;
			n->sym   = sv->sym;
			n->type  = sv->type;
			n->etype = sv->etype;
			n->class = sv->class;
			n->xoffset = sv->xoffset;
			n->left  = Z;
			n->right = Z;
			break;
		}
		if(n->type->width <= 0) {
			diag(n, "sizeof undefined type");
			goto bad;
		}
		if(n->type->etype == TFUNC) {
			diag(n, "sizeof function");
			goto bad;
		}
		n->op = OCONST;
		n->left = Z;
		n->right = Z;
		n->vconst = convvtox(n->type->width, TULONG);
		n->type = sizetype();
		break;

	case OTYPEOF:
	case OTYPEOF_UNQUAL:
		/*
		 * typeof(expr): the grammar action already evaluated the
		 * expression and set n->type from it (complex production),
		 * OR the left child holds the expression whose type we want.
		 *
		 * Rewrite to a zero OCONST carrying the derived type so that
		 * sizeof(typeof(x)) etc. work via the OSIZE case above.
		 * The type itself is what callers care about; the value is unused.
		 */
		if(l != Z) {
			if(tcomo(l, 0))
				goto bad;
			n->type = l->type;
		}
		if(n->type == T || n->type == types[TVOID])
			goto bad;

		if(n->op == OTYPEOF_UNQUAL) {
			/* Strip top-level const/volatile qualifiers */
			if(n->type->garb & GQUAL) {
				n->type = copytyp(n->type);
				n->type->garb &= ~GQUAL;
			}
		}

		/* Collapse to a typed zero constant — no code generated */
		n->op = OCONST;
		n->left = Z;
		n->right = Z;
		n->vconst = 0;
		break;

	case OALIGNOF:
		/*
		 * _Alignof(type) / _Alignof(expr): returns the alignment
		 * requirement of the type as a compile-time integer constant.
		 *
		 * Formula: align(1, T, Ael1) rounds 1 up to the next multiple
		 * of the type's natural alignment, giving the alignment directly.
		 * Examples: char->1, short->2, int->4, double->8, struct->max_member.
		 */
		if(l != Z) {
			/* _Alignof(expr) form: evaluate child for its type only */
			if(l->op != OSTRING && l->op != OLSTRING)
				if(tcomo(l, 0))
					goto bad;
			n->type = l->type;
		}
		if(n->type == T)
			goto bad;
		if(n->type->width < 0) {
			diag(n, "_Alignof undefined type");
			goto bad;
		}
		n->op = OCONST;
		n->left = Z;
		n->right = Z;
		n->vconst = align(1, n->type, Ael1);
		n->type = sizetype();
		break;

	case OALLOCA:
		if(tcom(l))
			goto bad;
		n->type = typ(TIND, types[TVOID]);
		break;

	case OFUNC:
		if(l->op == ONAME && l->type == T && isbuiltin(l->sym->name)) {
			if(builtin(n))
				goto bad;
			return tcomo(n, f);
		}
		o = tcomo(l, 0);
		if(o)
			goto bad;
		if(l->type->etype == TIND && l->type->link->etype == TFUNC) {
			l = new1(OIND, l, Z);
			l->type = l->left->type->link;
			n->left = l;
		}
		if(tcompat(n, T, l->type, tfunct))
			goto bad;
		if(o | tcoma(l, r, l->type->down, 1))
			goto bad;
		n->type = l->type->link;
		if(!debug['B']){
			if(l->type->down == T){
				if(!debug['T'])
					nerrors--;
				diag(n, "function not declared: %F", l);
			}else if(l->type->down->etype == TOLD) {
				nerrors--;
				diag(n, "function args not checked: %F", l);
			}
		}
		dpcheck(n);
		break;

	case ONAME:
		if(n->type == T) {
			diag(n, "name not declared: %F", n);
			goto bad;
		}
		if(n->type->etype == TENUM) {
			n->op = OCONST;
			n->type = n->sym->tenum;
			if(!typefd[n->type->etype])
				n->vconst = n->sym->vconst;
			else
				n->fconst = n->sym->fconst;
			break;
		}
		n->addable = 1;
		if(n->class == CEXREG) {
			n->op = OREGISTER;
			if(thechar == '8')
				n->op = OEXREG;
			n->reg = n->sym->offset;
			n->xoffset = 0;
			break;
		}
		break;

	case OLSTRING:
		if(n->type->link != types[TRUNE]) {
			o = outstring(0, 0);
			while(o & 3) {
				Rune str[1] = {0};
				outlstring(str, sizeof(Rune));
				o = outlstring(0, 0);
			}
		}
		n->op = ONAME;
		n->xoffset = outlstring(n->rstring, n->type->width);
		n->addable = 1;
		break;

	case OSTRING:
		if(n->type->link != types[TCHAR]) {
			o = outstring(0, 0);
			while(o & 3) {
				outstring("", 1);
				o = outstring(0, 0);
			}
		}
		n->op = ONAME;
		n->xoffset = outstring(n->cstring, n->type->width);
		n->addable = 1;
		break;

	case OCONST:
		break;

	case ODOT:
		if(tcom(l))
			goto bad;
		if(tcompat(n, T, l->type, tdot))
			goto bad;
		if(tcomd(n))
			goto bad;
		break;

	case OADDR:
		if(tcomo(l, ADDROP))
			goto bad;
		/*
		 * &(a, b) => (a, &b).  compoundlit() lowers a C99 compound
		 * literal to OCOMMA(init, ONAME); for struct/union (and
		 * complex) types that OCOMMA cannot be marked addable,
		 * because those are generated by sugen(), not cgen(), so
		 * &(struct S){...} would fail the l-value test below.
		 * Hoisting the comma out leaves OADDR applied to the hidden
		 * temporary's ONAME, which is addressable in every case.
		 */
		if(l->op == OCOMMA && l->right != Z && l->right->addable
		&& l->right->type != T && l->right->type->nbits == 0) {
			r = new1(OADDR, l->right, Z);
			r->lineno = n->lineno;
			r->type = typ(TIND, l->right->type);
			r->type->width = types[TIND]->width;
			n->op = OCOMMA;
			n->left = l->left;
			n->right = r;
			n->type = r->type;
			break;
		}
		if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
		if(tlvalue(l))
			goto bad;
		if(l->type->nbits) {
			diag(n, "address of a bit field");
			goto bad;
		}
		if(l->op == OREGISTER) {
			diag(n, "address of a register");
			goto bad;
		}
		n->type = typ(TIND, l->type);
		n->type->width = types[TIND]->width;
		break;

	case OIND:
		if(tcom(l))
			goto bad;
		if(tcompat(n, T, l->type, tindir))
			goto bad;
		n->type = l->type->link;
		n->addable = 1;
		break;

	case OSTRUCT:
		if(tcomx(n))
			goto bad;
		break;
	}
	t = n->type;
	if(t == T)
		goto bad;
	/*
	 * Backported from 9front b43ec1215 (2026-04-11), "cc: fix the fix
	 * of taking address of incompletely defined types".
	 *
	 * `snap()' completes a forward-declared struct once its real
	 * definition has been seen.  It used to be skipped entirely under
	 * ADDROP -- so `&x' on a type that was incomplete at first mention
	 * left the type incomplete, rather than merely declining to
	 * complain about it.  The fix snaps first and tests ADDROP second,
	 * which only widens where the completion happens; the diagnostic
	 * fires on exactly the same inputs as before.
	 *
	 * NOT RELATED TO THE `naddr: REGPAIR' HUNT, and deliberately
	 * applied during it for that reason: our reproduction takes no `&'
	 * at all, so `f & ADDROP' is false there and both versions run
	 * identically.  *A backport that could have moved the measurement
	 * would have waited.*
	 */
	if(t->width < 0) {
		snap(t);
		if(t->width < 0 && !(f & ADDROP)) {
			if(typesu[t->etype] && t->tag)
				diag(n, "structure not fully declared %s", t->tag->name);
			else
				diag(n, "structure not fully declared");
			goto bad;
		}
	}
	if(typeaf[t->etype]) {
		if(f & ADDROF)
			goto addaddr;
		if(f & ADDROP)
			warn(n, "address of array/func ignored");
	}
	return 0;

addaddr:
	if(n->op != ONAME && n->op != OIND && n->op != ODOT && n->op != OBIT)
	if(tlvalue(n))
		goto bad;
	l = new1(OXXX, Z, Z);
	*l = *n;
	n->op = OADDR;
	if(l->type->etype == TARRAY)
		l->type = l->type->link;
	n->left = l;
	n->right = Z;
	n->addable = 0;
	n->type = typ(TIND, l->type);
	n->type->width = types[TIND]->width;
	return 0;

bad:
	n->type = T;
	return 1;
}

int
tcoma(Node *l, Node *n, Type *t, int f)
{
	Node *n1;
	int o;

	if(t != T)
	if(t->etype == TOLD || t->etype == TDOT)	/* .../old in prototype */
		t = T;
	if(n == Z) {
		if(t != T && !sametype(t, types[TVOID])) {
			diag(n, "not enough function arguments: %F", l);
			return 1;
		}
		return 0;
	}
	if(n->op == OLIST) {
		o = tcoma(l, n->left, t, 0);
		if(t != T) {
			t = t->down;
			if(t == T)
				t = types[TVOID];
		}
		return o | tcoma(l, n->right, t, 1);
	}
	if(f && t != T)
		tcoma(l, Z, t->down, 0);
	if(tcom(n) || tcompat(n, T, n->type, targ))
		return 1;
	if(t == T && bitseen && n->op == OBIT) {
		n1 = new1(OXXX, Z, Z);
		*n1 = *n;
		n1 = bitprom(n1);
		if(n1->op != OBIT)
			*n = *n1;
	}
	if(sametype(t, types[TVOID])) {
		diag(n, "too many function arguments: %F", l);
		return 1;
	}
	if(t != T) {
		if(iscmplx(t->etype) || iscmplx(n->type->etype)) {
			n1 = new1(OXXX, Z, Z);
			*n1 = *n;
			n1 = cplxconv(n1, t);
			*n = *n1;
		}
		typeext(t, n);
		if(stcompat(nodproto, t, n->type, tasign)) {
			diag(l, "argument prototype mismatch \"%T\" for \"%T\": %F",
				n->type, t, l);
			return 1;
		}
		/*
		 * Passing an argument converts, so the same comparison
		 * applies -- and it has to happen before the promotion
		 * below turns a bool parameter into unsigned int, which
		 * would otherwise pass the value through untouched.
		 */
		if(t->isbool && !n->type->isbool) {
			n1 = new1(OXXX, Z, Z);
			*n1 = *n;
			n1 = boolnorm(n1);
			*n = *n1;
		}
		switch(t->etype) {
		case TCHAR:
		case TSHORT:
			t = types[TINT];
			break;

		case TUCHAR:
		case TUSHORT:
			t = types[TUINT];
			break;
		}
	} else
	switch(n->type->etype)
	{
	case TCHAR:
	case TSHORT:
		t = types[TINT];
		break;

	case TUCHAR:
	case TUSHORT:
		t = types[TUINT];
		break;

	case TFLOAT:
		t = types[TDOUBLE];
	}
	if(t != T && !sametype(t, n->type)) {
		n1 = new1(OXXX, Z, Z);
		*n1 = *n;
		n->op = OCAST;
		n->left = n1;
		n->right = Z;
		n->type = t;
		n->addable = 0;
	}
	return 0;
}

int
tcomd(Node *n)
{
	Type *t;
	long o;

	o = 0;
	t = dotsearch(n->sym, n->left->type->link, n, &o);
	if(t == T) {
		diag(n, "not a member of struct/union: %F", n);
		return 1;
	}
	makedot(n, t, o);
	return 0;
}

int
tcomx(Node *n)
{
	Type *t;
	Node *l, *r, **ar, **al;
	int e;

	e = 0;
	if(n->type->etype != TSTRUCT) {
		diag(n, "constructor must be a structure");
		return 1;
	}
	l = invert(n->left);
	n->left = l;
	al = &n->left;
	for(t = n->type->link; t != T; t = t->down) {
		if(l == Z) {
			diag(n, "constructor list too short");
			return 1;
		}
		if(l->op == OLIST) {
			r = l->left;
			ar = &l->left;
			al = &l->right;
			l = l->right;
		} else {
			r = l;
			ar = al;
			l = Z;
		}
		if(tcom(r))
			e++;
		typeext(t, r);
		if(tcompat(n, t, r->type, tasign))
			e++;
		constas(n, t, r->type);
		if(!e && !sametype(t, r->type)) {
			r = new1(OCAST, r, Z);
			r->type = t;
			*ar = r;
		}
	}
	if(l != Z) {
		diag(n, "constructor list too long");
		return 1;
	}
	return e;
}

int
tlvalue(Node *n)
{

	if(!n->addable) {
		diag(n, "not an l-value");
		return 1;
	}
	return 0;
}

/*
 * hoist comma operators out of expressions
 *	(a,b) OP c => (a, b OP c)
 *	OP(a,b) =>	(a, OP b)
 *	a OP (b,c) => (b, a OP c)
 */

static Node*
comargs(Com *com, Node *n)
{
	if(n != Z && n->op == OLIST){
		n->left = comargs(com, n->left);
		n->right = comargs(com, n->right);
	}
	return commas(com, n);
}

static Node*
commas(Com *com, Node *n)
{
	Node *t;

	if(n == Z)
		return n;
	switch(n->op){
	case OREGISTER:
	case OINDREG:
	case OCONST:
	case ONAME:
	case OSTRING:
		/* leaf */
		return n;

	case OCOMMA:
		t = commas(com, n->left);
		if(com->n >= nelem(com->t))
			fatal(n, "comma list overflow");
		com->t[com->n++] = t;
		return commas(com, n->right);

	case OFUNC:
		/*
		 * an expanded call has its own copy of the arguments, and
		 * these are not evaluated: moved in front of the statement,
		 * the c++ of f((c++, x)) would be done twice.
		 */
		if(n->iblock != Z)
			return n;
		n->left = commas(com, n->left);
		n->right = comargs(com, n->right);
		return n;

	case OCOND:
		n->left = commas(com, n->left);
		comma(n->right->left);
		comma(n->right->right);
		return n;

	case OANDAND:
	case OOROR:
		n->left = commas(com, n->left);
		comma(n->right);
		return n;

	case ORETURN:
		comma(n->left);
		return n;
	}
	n->left = commas(com, n->left);
	if(n->right != Z)
		n->right = commas(com, n->right);
	return n;
}

static void
comma(Node *n)
{
	Com com;
	Node *nn;

	com.n = 0;
	nn = commas(&com, n);
	if(com.n > 0){
if(debug['y'])print("n=%d\n", com.n);
if(debug['y']) prtree(nn, "res");
		if(nn != n)
			*n = *nn;
		while(com.n > 0){
if(debug['y']) prtree(com.t[com.n-1], "tree");
			nn = new1(OXXX, Z, Z);
			*nn = *n;
			n->op = OCOMMA;
			n->type = nn->type;
			n->left = com.t[--com.n];
			n->right = nn;
			n->lineno = n->left->lineno;
		}
if(debug['y']) prtree(n, "final");
	}else if(n != nn)
		fatal(n, "odd tree");
}

/*
 * x + -0.0 is x for every x, and x + 0.0 is not: -0.0 + 0.0 is 0.0.  The sign
 * is changed as a bit, whatever the compiler that builds this makes of -d.
 */
static double
fneg(double d)
{
	union { double d; uvlong v; } u;

	u.d = d;
	u.v ^= 1ULL<<63;
	return u.d;
}

static int
poszero(Node *n)
{
	union { double d; uvlong v; } u;

	if(!typefd[n->type->etype])
		return 0;
	u.d = n->fconst;
	return u.v == 0;
}

/*
 *	general rewrite
 *	(IND(ADDR x)) ==> x
 *	(ADDR(IND x)) ==> x
 *	remove some zero operands
 *	remove no op casts
 *	evaluate constants
 * Note: ccom may be called on the same node
 * multiple times.
 */
void
ccom(Node *n)
{
	Node *l, *r;
	int t;

loop:
	if(n == Z)
		return;
	l = n->left;
	r = n->right;
	switch(n->op) {

	case OAS:
	case OASXOR:
	case OASAND:
	case OASOR:
	case OASMOD:
	case OASLMOD:
	case OASLSHR:
	case OASASHR:
	case OASASHL:
	case OASDIV:
	case OASLDIV:
	case OASMUL:
	case OASLMUL:
	case OASSUB:
	case OASADD:
		ccom(l);
		ccom(r);
		if(n->op == OASMOD || n->op == OASLMOD || n->op == OASDIV || n->op == OASLDIV)
		if(r->op == OCONST){
			if(!typefd[r->type->etype] && r->vconst == 0) {
				if(n->op == OASMOD || n->op == OASLMOD)
					diag(n, "modulo by zero");
				else
					diag(n, "divide by zero");
				r->vconst = ~0;
			}
			if(typefd[r->type->etype] && r->fconst == 0.) {
				if(n->op == OASMOD || n->op == OASLMOD)
					diag(n, "modulo by zero");
				else
					diag(n, "divide by zero");
				r->fconst = 1e10;
			}
		}
		if(n->op == OASLSHR || n->op == OASASHR || n->op == OASASHL)
		if(r->op == OCONST) {
			t = n->type->width * 8;	/* bits per byte */
			if(r->vconst >= t || r->vconst < 0)
				warn(n, "stupid shift: %lld", r->vconst);
		}
		break;

	case OCAST:
		if(n->type == types[TVOID] && !side(l)){
			n->left = Z;
			n->type = T;
		}
		if(n->left == Z)
			break;
		if(castucom(n))
			warn(n, "32-bit unsigned complement zero-extended to 64 bits");
		ccom(l);
		if(l->type == T){
			n->left = Z;
			n->type = T;
			break;
		}
		if(l->op == OCONST) {
			evconst(n);
			if(n->op == OCONST)
				break;
		}
		if(nocast(l->type, n->type) &&
		   (!typefd[l->type->etype] || typeu[l->type->etype] && typeu[n->type->etype])) {
			l->type = n->type;
			*n = *l;
		}
		break;

	case OCOND:
		ccom(l);
		ccom(r);
		if(l->op == OCONST)
			if(vconst(l) == 0)
				*n = *r->right;
			else
				*n = *r->left;
		break;

	case OREGISTER:
	case OINDREG:
	case OCONST:
	case ONAME:
		break;

	case OADDR:
		ccom(l);
		l->etype = TVOID;
		if(l->op == OIND) {
			l->left->type = n->type;
			*n = *l->left;
			break;
		}
		goto common;

	case OIND:
		ccom(l);
		if(l->op == OADDR) {
			l->left->type = n->type;
			*n = *l->left;
			break;
		}
		goto common;

	case OEQ:
	case ONE:

	case OLE:
	case OGE:
	case OLT:
	case OGT:

	case OLS:
	case OHS:
	case OLO:
	case OHI:
		ccom(l);
		ccom(r);
		if(compar(n, 0) || compar(n, 1))
			break;
		relcon(l, r);
		relcon(r, l);
		goto common;

	case OASHR:
	case OASHL:
	case OLSHR:
		ccom(l);
		if(vconst(l) == 0 && !side(r)) {
			*n = *l;
			break;
		}
		ccom(r);
		if(vconst(r) == 0) {
			*n = *l;
			break;
		}
		if(r->op == OCONST) {
			t = n->type->width * 8;	/* bits per byte */
			if(r->vconst >= t || r->vconst <= -t)
				warn(n, "stupid shift: %lld", r->vconst);
		}
		goto common;

	case OMUL:
	case OLMUL:
		/* 0*x is 0 only for integers: -0 and NaN, as at ODIV below */
		ccom(l);
		t = vconst(l);
		if(t == 0 && !side(r)
		&& !(n->type != T && typefd[n->type->etype])) {
			*n = *l;
			break;
		}
		if(t == 1) {
			*n = *r;
			goto loop;
		}
		ccom(r);
		t = vconst(r);
		if(t == 0 && !side(l)
		&& !(n->type != T && typefd[n->type->etype])) {
			*n = *r;
			break;
		}
		if(t == 1) {
			*n = *l;
			break;
		}
		goto common;

	case ODIV:
	case OLDIV:
		ccom(l);
		/*
		 * 0/x is 0 only for integers. In floating point 0.0/0.0 is
		 * NaN and 0.0/-1.0 is -0.0, and folding it away also
		 * replaced the node with the integer constant, so the
		 * result was a positive integer zero. The t == 0 case below
		 * already had this guard; this one did not.
		 *
		 * asin(2.0) is what found it: musl reports a domain error
		 * with "return 0/(x-x);", which folded to 0 and returned
		 * 0.0 instead of NaN.
		 */
		if(vconst(l) == 0 && !side(r)
		&& !(n->type != T && typefd[n->type->etype])) {
			*n = *l;
			break;
		}
		ccom(r);
		t = vconst(r);
		if(t == 0) {
			/* IEEE 754: float/double division by zero is well-defined
			 * (yields +-Inf or NaN); suppress the diagnostic for fp types. */
			if(n->type != T && typefd[n->type->etype])
				goto common;
			diag(n, "divide check");
			*n = *r;
			break;
		}
		if(t == 1) {
			*n = *l;
			break;
		}
		goto common;

	case OSUB:
		ccom(r);
		if(r->op == OCONST) {
			if(typefd[r->type->etype]) {
				n->op = OADD;
				r->fconst = fneg(r->fconst);
				goto loop;
			} else {
				n->op = OADD;
				r->vconst = -r->vconst;
				goto loop;
			}
		}
		ccom(l);
		goto common;

	case OXOR:
	case OOR:
	case OADD:
		ccom(l);
		if(vconst(l) == 0 && !poszero(l)) {
			*n = *r;
			goto loop;
		}
		ccom(r);
		if(vconst(r) == 0 && !poszero(r)) {
			*n = *l;
			break;
		}
		goto commute;

	case OAND:
		ccom(l);
		ccom(r);
		if(vconst(l) == 0 && !side(r)) {
			*n = *l;
			break;
		}
		if(vconst(r) == 0 && !side(l)) {
			*n = *r;
			break;
		}

	commute:
		/* look for commutative constant */
		/* not for fp: (x + 0x1p52) - 0x1p52 rounds x, and is not x */
		if(n->type != T && typefd[n->type->etype])
			goto common;
		if(r->op == OCONST) {
			if(l->op == n->op) {
				if(l->left->op == OCONST) {
					n->right = l->right;
					l->right = r;
					goto loop;
				}
				if(l->right->op == OCONST) {
					n->right = l->left;
					l->left = r;
					goto loop;
				}
			}
		}
		if(l->op == OCONST) {
			if(r->op == n->op) {
				if(r->left->op == OCONST) {
					n->left = r->right;
					r->right = l;
					goto loop;
				}
				if(r->right->op == OCONST) {
					n->left = r->left;
					r->left = l;
					goto loop;
				}
			}
		}
		goto common;

	case OANDAND:
		ccom(l);
		if(vconst(l) == 0) {
			*n = *l;
			break;
		}
		ccom(r);
		goto common;

	case OOROR:
		ccom(l);
		if(l->op == OCONST && l->vconst != 0) {
			*n = *l;
			n->vconst = 1;
			break;
		}
		ccom(r);
		goto common;

	default:
		if(l != Z)
			ccom(l);
		if(r != Z)
			ccom(r);
	common:
		if(l != Z)
		if(l->op != OCONST)
			break;
		if(r != Z)
		if(r->op != OCONST)
			break;
		evconst(n);
	}
}

/*	OEQ, ONE, OLE, OLS, OLT, OLO, OGE, OHS, OGT, OHI */
static char *cmps[12] = 
{
	"==", "!=", "<=", "<=", "<", "<", ">=", ">=", ">", ">",
};

/* 128-bit numbers */
typedef struct Big Big;
struct Big
{
	vlong a;
	uvlong b;
};
static int
cmp(Big x, Big y)
{
	if(x.a != y.a){
		if(x.a < y.a)
			return -1;
		return 1;
	}
	if(x.b != y.b){
		if(x.b < y.b)
			return -1;
		return 1;
	}
	return 0;
}

Big
big(vlong a, uvlong b)
{
	Big x;

	x.a = a;
	x.b = b;
	return x;
}

int
compar(Node *n, int reverse)
{
	Big lo, hi, x;
	int op;
	char xbuf[40], cmpbuf[50];
	Node *l, *r;
	Type *lt, *rt;

	/*
	 * The point of this function is to diagnose comparisons 
	 * that can never be true or that look misleading because
	 * of the `usual arithmetic conversions'.  As an example 
	 * of the latter, if x is a ulong, then if(x <= -1) really means
	 * if(x <= 0xFFFFFFFF), while if(x <= -1LL) really means
	 * what it says (but 8c compiles it wrong anyway).
	 */

	if(reverse){
		r = n->left;
		l = n->right;
		op = invrel[relindex(n->op)];
	}else{
		l = n->left;
		r = n->right;
		op = n->op;
	}

	/*
	 * Skip over left casts to find out the original expression range.
	 */
	while(l->op == OCAST){
		lt = l->type;
		rt = l->left->type;
		if(lt == T || rt == T)
			return 0;
		if(lt->width < rt->width)
			break;
		if(lt->width == rt->width && ((lt->etype ^ rt->etype) & 1) != 0)
			break;
		l = l->left;
	}
	if(l->op == OCONST)
		return 0;
	lt = l->type;
	if(lt == T || lt->etype == TXXX || lt->etype > TUVLONG)
		return 0;
	
	/*
	 * Skip over the right casts to find the on-screen value.
	 */
	if(r->op != OCONST)
		return 0;
	while(r->oldop == OCAST && !r->xcast)
		r = r->left;
	rt = r->type;
	if(rt == T)
		return 0;

	x.b = r->vconst;
	x.a = 0;
	if((rt->etype&1) && r->vconst < 0)	/* signed negative */
		x.a = ~0ULL;

	if(lt->etype & 1){
		/* signed */
		lo = big(~0ULL, -(1LL<<(lt->width*8-1)));
		hi = big(0, (1LL<<(lt->width*8-1))-1);
	} else {
		/* unsigned */
		lo = big(0, 0);
		if(lt->width == 8)
			hi = big(0, ~0ULL);
		else
			hi = big(0, (1LL<<(lt->width*8))-1);
	}

	switch(op){
	case OLT:
	case OLO:
	case OGE:
	case OHS:
		if(cmp(x, lo) <= 0)
			goto useless;
		if(cmp(x, hi) > 0)
			goto useless;
		break;
	case OLE:
	case OLS:
	case OGT:
	case OHI:
		if(cmp(x, lo) < 0)
			goto useless;
		if(cmp(x, hi) >= 0)
			goto useless;
		break;
	case OEQ:
	case ONE:
		/*
		 * Don't warn about comparisons if the expression
		 * is as wide as the value: the compiler-supplied casts
		 * will make both outcomes possible.
		 */
		if(lt->width >= rt->width && debug['w'] < 2)
			return 0;
		if(cmp(x, lo) < 0 || cmp(x, hi) > 0)
			goto useless;
		break;
	}
	return 0;

useless:
	if((x.a==0 && x.b<=9) || (x.a==~0LL && x.b >= -9ULL))
		snprint(xbuf, sizeof xbuf, "%lld", x.b);
	else if(x.a == 0)
		snprint(xbuf, sizeof xbuf, "%#llux", x.b);
	else
		snprint(xbuf, sizeof xbuf, "%#llx", x.b);
	if(reverse)
		snprint(cmpbuf, sizeof cmpbuf, "%s %s %T",
			xbuf, cmps[relindex(n->op)], lt);
	else
		snprint(cmpbuf, sizeof cmpbuf, "%T %s %s",
			lt, cmps[relindex(n->op)], xbuf);
if(debug['y']) prtree(n, "strange");
	warn(n, "useless or misleading comparison: %s", cmpbuf);
	return 0;
}
