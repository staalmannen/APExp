/*
 * cmplx.c
 *
 * C99 _Complex support for the Plan9/9front C compiler.
 *
 * _Complex float  (TCFLOAT)  and  _Complex double  (TCDOUBLE)  are lowered
 * entirely in the frontend.  In memory they are identical to:
 *   struct { float  re, im; }   (TCFLOAT,  width = 2*SZ_FLOAT)
 *   struct { double re, im; }   (TCDOUBLE, width = 2*SZ_DOUBLE)
 *
 * All arithmetic is expanded by cplxarith() before code generation.
 * The backends see only ordinary float/double loads, stores, and arithmetic,
 * plus struct copies (handled by the existing sugen() path).
 *
 * Return-value ABI: complex-returning functions use the same hidden-pointer
 * mechanism as TVLONG/TSTRUCT/TUNION because TCFLOAT and TCDOUBLE are
 * included in typesuvinit[] which is what typecmplx points to.
 */
#include "cc.h"

static Node*
cplxtmp(Type *ct)
{
	return tmpauto(ct, "cx");
}

/*
 * a, b.  Not an OLIST: that has no type, and cgen() passes over a node
 * without one, which is how all of this once came to nothing.
 */
static Node*
cseq(Node *a, Node *b)
{
	Node *n;

	n = new(OCOMMA, a, b);
	n->type = b->type;
	return n;
}

/*
 * cplxreal: the real component of any complex expression n.
 */
Node*
cplxreal(Node *n)
{
	Node *tmp, *as;

	if(n->op == ONAME)
		return cplxre(n);
	tmp = cplxtmp(n->type);
	as = new(OAS, tmp, n);
	as->type = n->type;
	return copytree(cseq(as, cplxre(tmp)));
}

/*
 * cplxre: lvalue for the real component of complex node n.
 *
 * Generates:  *(baseT *)&n
 */
Node*
cplxre(Node *n)
{
	Node *addr, *ind;
	Type *bt, *pt;

	bt = cplxbase(n->type->etype);
	pt = typ(TIND, bt);
	addr = new(OADDR, n, Z);
	addr->type = pt;
	ind = new(OIND, addr, Z);
	ind->type = bt;
	ind->addable = 1;
	return ind;
}

/*
 * cplxim: lvalue for the imaginary component of complex node n.
 *
 * Generates:  *((baseT *)&n + 1)
 */
Node*
cplxim(Node *n)
{
	Node *addr, *add, *off, *ind;
	Type *bt, *pt;

	bt = cplxbase(n->type->etype);
	pt = typ(TIND, bt);
	addr = new(OADDR, n, Z);
	addr->type = pt;
	off = new(OCONST, Z, Z);
	off->vconst = bt->width;
	off->type = types[TLONG];
	add = new(OADD, addr, off);
	add->type = pt;
	ind = new(OIND, add, Z);
	ind->type = bt;
	ind->addable = 1;
	return ind;
}

/*
 * cplxstore: build OAS(dest.re, re), OAS(dest.im, im).
 */
static Node*
cplxstore(Node *dest, Node *re, Node *im)
{
	Node *dre, *dim, *asre, *asim;
	Type *bt;

	bt = cplxbase(dest->type->etype);
	dre = cplxre(dest);
	dim = cplxim(dest);
	asre = new(OAS, dre, re);
	asre->type = bt;
	asim = new(OAS, dim, im);
	asim->type = bt;
	return cseq(asre, asim);
}

/*
 * cplxcast: promote or reinterpret node n to complex type ct.
 *
 * real -> complex:  result is (ct){(baseT)n, 0.0}
 * complex -> complex: component-wise precision conversion.
 *
 * Returns a node of type ct (OCOMMA whose right child is the result temp).
 */
Node*
cplxcast(Node *n, Type *ct)
{
	Node *tmp, *asgn;
	Type *bt, *sbt;

	bt = cplxbase(ct->etype);
	tmp = cplxtmp(ct);

	if(n->type != T && iscmplx(n->type->etype)) {
		/* complex -> complex (possibly different precision) */
		Node *srctmp, *stmpas, *src_re, *src_im, *cre, *cim;
		srctmp = cplxtmp(n->type);
		stmpas = new(OAS, srctmp, n);
		stmpas->type = n->type;
		sbt = cplxbase(n->type->etype);
		src_re = cplxre(srctmp);
		src_im = cplxim(srctmp);
		if(sbt != bt) {
			cre = new(OCAST, src_re, Z); cre->type = bt;
			cim = new(OCAST, src_im, Z); cim->type = bt;
			asgn = cseq(stmpas, cplxstore(tmp, cre, cim));
		} else {
			asgn = cseq(stmpas, cplxstore(tmp, src_re, src_im));
		}
	} else {
		/* real -> complex: imaginary = 0 */
		Node *re, *im;
		re = new(OCAST, n, Z);
		re->type = bt;
		im = new(OCONST, Z, Z);
		im->type = bt;
		im->fconst = 0.0;
		asgn = cplxstore(tmp, re, im);
	}
	return copytree(cseq(asgn, tmp));	/* no node may be in it twice */
}

static int
isarith(Type *t)
{
	return t != T && (typefd[t->etype] || typechl[t->etype] || typev[t->etype]);
}

/*
 * cplxconv: n converted to t, one of them complex; else n as it is.
 */
Node*
cplxconv(Node *n, Type *t)
{
	Node *c;

	if(t == T || n->type == T)
		return n;
	if(iscmplx(t->etype)) {
		if(n->type->etype == t->etype || !isarith(n->type) && !iscmplx(n->type->etype))
			return n;
		return cplxcast(n, t);
	}
	if(!iscmplx(n->type->etype) || !isarith(t))
		return n;
	if(t->isbool)
		return cplxtest(n);
	n = cplxreal(n);		/* the imaginary part is dropped */
	if(sametype(n->type, t))
		return n;
	c = new(OCAST, n, Z);
	c->type = t;
	return c;
}

/*
 * cplxtest: n != 0, for a complex n; else n as it is.
 */
Node*
cplxtest(Node *n)
{
	Node *z, *q;

	if(n->type == T || !iscmplx(n->type->etype))
		return n;
	z = new(OCONST, Z, Z);
	z->type = types[TINT];
	z->vconst = 0;
	q = new(ONE, n, z);
	cplxarith(q);
	return q;
}

/*
 * cplxcommon: the type two operands are brought to, one of them complex.
 */
Type*
cplxcommon(Type *a, Type *b)
{
	if(a->etype == TCDOUBLE || a->etype == TDOUBLE ||
	   b->etype == TCDOUBLE || b->etype == TDOUBLE)
		return types[TCDOUBLE];
	return types[TCFLOAT];
}

/*
 * cplxarith: expand complex arithmetic or comparison node n in-place.
 *
 * On entry:
 *   n->op    the operation (OADD, OSUB, OMUL, ODIV, ONEG, OEQ, ONE);
 *            asopwide() in com.c has written out the assignments
 *   n->left, n->right  operands (already through tcom())
 *
 * On exit: *n replaced with an OCOMMA tree that evaluates operands into
 * temporaries, computes result components, stores into a fresh auto,
 * and yields the auto as the expression value.
 *
 * For OEQ/ONE: *n is replaced with the boolean int expression directly.
 */
void
cplxarith(Node *n)
{
	Node *l, *r;
	Node *ltmp, *rtmp, *tmp;
	Node *ltmpas, *rtmpas;
	Node *lre, *lim, *rre, *rim;
	Node *resre, *resim, *asgn;
	Type *ct, *bt;

	l = n->left;
	r = n->right;
	if(r != Z)
		ct = cplxcommon(l->type, r->type);
	else
		ct = l->type;
	bt = cplxbase(ct->etype);

	/* promote any real operands to complex */
	l = cplxconv(l, ct);
	if(r != Z)
		r = cplxconv(r, ct);

	/* spill left operand to temp to avoid double-evaluation */
	ltmp = cplxtmp(ct);
	ltmpas = new(OAS, ltmp, l);
	ltmpas->type = ct;
	lre = cplxre(ltmp);
	lim = cplxim(ltmp);

	tmp = cplxtmp(ct);		/* result temporary */

	switch(n->op) {
	default:
		diag(n, "cplxarith: unsupported op %O", n->op);
		return;

	case OADD:
		/* (a+bi) + (c+di) = (a+c) + (b+d)i */
		rtmp = cplxtmp(ct);
		rtmpas = new(OAS, rtmp, r); rtmpas->type = ct;
		rre = cplxre(rtmp); rim = cplxim(rtmp);
		resre = new(OADD, lre, rre); resre->type = bt;
		resim = new(OADD, lim, rim); resim->type = bt;
		asgn = cseq(ltmpas,
			cseq(rtmpas, cplxstore(tmp, resre, resim)));
		break;

	case OSUB:
		/* (a+bi) - (c+di) = (a-c) + (b-d)i */
		rtmp = cplxtmp(ct);
		rtmpas = new(OAS, rtmp, r); rtmpas->type = ct;
		rre = cplxre(rtmp); rim = cplxim(rtmp);
		resre = new(OSUB, lre, rre); resre->type = bt;
		resim = new(OSUB, lim, rim); resim->type = bt;
		asgn = cseq(ltmpas,
			cseq(rtmpas, cplxstore(tmp, resre, resim)));
		break;

	case OMUL:
		/*
		 * (a+bi)(c+di) = (ac - bd) + (ad + bc)i
		 */
		rtmp = cplxtmp(ct);
		rtmpas = new(OAS, rtmp, r); rtmpas->type = ct;
		rre = cplxre(rtmp); rim = cplxim(rtmp);
		resre = new(OSUB,
			new(OMUL, lre, rre),
			new(OMUL, lim, rim));
		resre->type = bt;
		resre->left->type = bt;
		resre->right->type = bt;
		resim = new(OADD,
			new(OMUL, lre, rim),
			new(OMUL, lim, rre));
		resim->type = bt;
		resim->left->type = bt;
		resim->right->type = bt;
		asgn = cseq(ltmpas,
			cseq(rtmpas, cplxstore(tmp, resre, resim)));
		break;

	case ODIV: {
		/*
		 * (a+bi)/(c+di) = ((ac+bd) + (bc-ad)i) / (c^2+d^2)
		 */
		Node *ac, *bd, *bc, *ad, *denom;
		rtmp = cplxtmp(ct);
		rtmpas = new(OAS, rtmp, r); rtmpas->type = ct;
		rre = cplxre(rtmp); rim = cplxim(rtmp);
		ac = new(OMUL, lre, rre); ac->type = bt;
		bd = new(OMUL, lim, rim); bd->type = bt;
		bc = new(OMUL, lim, rre); bc->type = bt;
		ad = new(OMUL, lre, rim); ad->type = bt;
		denom = new(OADD,
			new(OMUL, rre, rre),
			new(OMUL, rim, rim));
		denom->type = bt;
		denom->left->type = bt;
		denom->right->type = bt;
		resre = new(ODIV, new(OADD, ac, bd), denom);
		resre->type = bt;
		resre->left->type = bt;
		resim = new(ODIV, new(OSUB, bc, ad), denom);
		resim->type = bt;
		resim->left->type = bt;
		asgn = cseq(ltmpas,
			cseq(rtmpas, cplxstore(tmp, resre, resim)));
		break;
	}

	case ONEG:
		/* -(a+bi) = (-a) + (-b)i */
		resre = new(ONEG, lre, Z); resre->type = bt;
		resim = new(ONEG, lim, Z); resim->type = bt;
		asgn = cseq(ltmpas, cplxstore(tmp, resre, resim));
		break;

	case OEQ:
	case ONE: {
		/*
		 * (a+bi)==(c+di)  iff  a==c && b==d
		 * Result is int.
		 */
		Node *cmpre, *cmpim, *both, *pre, *expr;
		rtmp = cplxtmp(ct);
		rtmpas = new(OAS, rtmp, r); rtmpas->type = ct;
		rre = cplxre(rtmp); rim = cplxim(rtmp);
		cmpre = new(OEQ, lre, rre); cmpre->type = types[TINT];
		cmpim = new(OEQ, lim, rim); cmpim->type = types[TINT];
		both = new(OANDAND, cmpre, cmpim); both->type = types[TINT];
		pre = cseq(ltmpas, rtmpas);
		if(n->op == ONE) {
			expr = new(ONOT, both, Z);
			expr->type = types[TINT];
		} else {
			expr = both;
		}
		*n = *copytree(cseq(pre, expr));
		return;
	}
	}

	*n = *copytree(cseq(asgn, tmp));
}

/*
 * cplxconst: the value of constant expression n, which has not been
 * through tcom(), for a static initializer.  I is a call here, of the
 * function <complex.h> declares.  Returns 0 if n is not constant.
 */
int
cplxconst(Node *n, double *re, double *im)
{
	double a, b, c, d, m;

	switch(n->op) {
	case OPOS:
		return cplxconst(n->left, re, im);
	case ONEG:
		if(!cplxconst(n->left, re, im))
			return 0;
		*re = -*re;
		*im = -*im;
		return 1;
	case OCAST:
		if(n->type == T || !iscmplx(n->type->etype))
			break;
		if(!cplxconst(n->left, re, im))
			return 0;
		if(n->type->etype == TCFLOAT) {
			*re = tofloat(*re);
			*im = tofloat(*im);
		}
		return 1;
	case OFUNC:
		if(n->left->op != ONAME || n->right == Z || n->right->op != OLIST)
			return 0;
		if(strcmp(n->left->sym->name, "__plan9_cmplx") != 0 &&
		   strcmp(n->left->sym->name, "__plan9_cmplxf") != 0)
			return 0;
		return cplxconst(n->right->left, re, &m) && cplxconst(n->right->right, im, &m);
	case OADD:
	case OSUB:
	case OMUL:
	case ODIV:
		if(!cplxconst(n->left, &a, &b) || !cplxconst(n->right, &c, &d))
			return 0;
		if(b == 0 && d == 0)
			break;		/* it may be an integer division */
		switch(n->op) {
		case OADD:
			*re = a + c;
			*im = b + d;
			break;
		case OSUB:
			*re = a - c;
			*im = b - d;
			break;
		case OMUL:
			*re = a*c - b*d;
			*im = a*d + b*c;
			break;
		case ODIV:
			m = c*c + d*d;
			if(m == 0)
				return 0;
			*re = (a*c + b*d) / m;
			*im = (b*c - a*d) / m;
			break;
		}
		return 1;
	}
	n = copytree(n);
	complex(n);
	if(n->op != OCONST || n->type == T)
		return 0;
	if(typefd[n->type->etype])
		*re = n->fconst;
	else if(typeu[n->type->etype])
		*re = uv2double(n->vconst);
	else
		*re = v2double(n->vconst);
	*im = 0;
	return 1;
}
