#include "gc.h"

static	char	resvreg[nelem(reg)];

#define	isv(et)	((et) == TVLONG || (et) == TUVLONG || (et) == TIND)

/*
 * What a register holds:
 *	vlong, uvlong, pointer	the value
 *	long, ulong, int, uint	the value, sign-extended -- the unsigned ones
 *				too.  That is what LW, ADDW and the others leave,
 *				and BLTU, DIVUW and the rest are right with it.
 *				Only a conversion of an unsigned one to 64 bits
 *				has something to do, MOVWU.
 *	short, char		the low bits; a conversion to something wider
 *				extends them, whatever is above
 */

/*
 * the constant n as a register of type et has it
 */
static vlong
constval(Node *n, int et)
{
	vlong v;

	v = n->vconst;
	switch(et) {
	case TCHAR:
		return (schar)v;
	case TUCHAR:
		return (uchar)v;
	case TSHORT:
		return (short)v;
	case TUSHORT:
		return (ushort)v;
	case TINT:
	case TUINT:
	case TLONG:
	case TULONG:
		return (int)v;
	}
	/* a wider one, of a narrower constant */
	switch(n->type->etype) {
	case TUINT:
	case TULONG:
		return (uint)v;
	case TINT:
	case TLONG:
		return (int)v;
	}
	return v;
}

void
ginit(void)
{
	thechar = 'j';
	thestring = "riscv64";
	exregoffset = REGEXT;
	exfregoffset = FREGEXT;
	newvlongcode = 1;
	listinit();
	nstring = 0;
	mnstring = 0;
	pc = 0;
	breakpc = -1;
	continpc = -1;
	cases = C;
	firstp = P;
	lastp = P;
	tfield = types[TLONG];

	typeswitch = typechlv;
	typeword = typechlvp;
	/*
	 * `typesuc', not `typesuv': upstream points this at `typesu'
	 * because a `vlong' is a REGISTER on this target and must not be
	 * returned through a hidden pointer.  APExp needs complex in the
	 * set too, which is the only thing `typesuc' adds.
	 *
	 * It was `typesuv' here, which was correct only while `typesuv'
	 * had been emptied of TVLONG/TUVLONG -- a matched pair of changes
	 * that cancelled on the 64-bit targets and broke every 32-bit one.
	 * Restoring one half without the other moves this target's return
	 * ABI, and the first thing that notices is a freshly built `6l'
	 * calling the host's `libc.a'.
	 */
	typecmplx = typesuc;
	gdynstk = dynstkfix;
	gspsave = spsave;
	gsprestore = sprestore;
	/* TO DO */
	memmove(typechlpv, typechlp, sizeof(typechlpv));
	typechlpv[TVLONG] = 1;
	typechlpv[TUVLONG] = 1;

	zprog.link = P;
	zprog.as = AGOK;
	zprog.reg = NREG;
	zprog.from.type = D_NONE;
	zprog.from.name = D_NONE;
	zprog.from.reg = NREG;
	zprog.to = zprog.from;

	regnode.op = OREGISTER;
	regnode.class = CEXREG;
	regnode.reg = REGTMP;
	regnode.complex = 0;
	regnode.addable = 11;
	regnode.type = types[TLONG];

	qregnode = regnode;
	qregnode.type = types[TVLONG];

	constnode.op = OCONST;
	constnode.class = CXXX;
	constnode.complex = 0;
	constnode.addable = 20;
	constnode.type = types[TLONG];

	vconstnode = constnode;
	vconstnode.type = types[TVLONG];

	fconstnode.op = OCONST;
	fconstnode.class = CXXX;
	fconstnode.complex = 0;
	fconstnode.addable = 20;
	fconstnode.type = types[TDOUBLE];

	nodsafe = new(ONAME, Z, Z);
	nodsafe->sym = slookup(".safe");
	nodsafe->type = types[TINT];
	nodsafe->etype = types[TINT]->etype;
	nodsafe->class = CAUTO;
	complex(nodsafe);

	nodret = new(ONAME, Z, Z);
	nodret->sym = slookup(".ret");
	nodret->type = types[TIND];
	nodret->etype = TIND;
	nodret->class = CPARAM;
	nodret = new(OIND, nodret, Z);
	complex(nodret);

	com64init();

	memset(reg, 0, sizeof(reg));
	/* don't allocate */
	reg[REGTMP] = 1;
	reg[REGSB] = 1;
	reg[REGLINK] = 1;
	reg[REGSP] = 1;
	reg[REGZERO] = 1;
	/* keep two external registers */
	reg[REGEXT] = 1;
	reg[REGEXT-1] = 1;
	memmove(resvreg, reg, sizeof(reg));
}

void
gclean(void)
{
	int i;
	Sym *s;

	for(i=0; i<NREG; i++)
		if(reg[i] && !resvreg[i])
			diag(Z, "reg %d left allocated", i);
	for(i=NREG; i<NREG+NFREG; i++)
		if(reg[i] && !resvreg[i])
			diag(Z, "freg %d left allocated", i-NREG);
	while(mnstring)
		outstring("", 1L);
	symstring->type->width = nstring;
	for(i=0; i<NHASH; i++)
	for(s = hash[i]; s != S; s = s->link) {
		if(s->type == T)
			continue;
		if(s->type->width == 0)
			continue;
		if(s->class != CGLOBL && s->class != CSTATIC && s->class != CLOCAL)
			continue;
		if(s->type == types[TENUM])
			continue;
		gpseudo(AGLOBL, s, nodconst(globwidth(s)));
	}
	nextpc();
	p->as = AEND;
	outcode();
}

void
nextpc(void)
{

	p = alloc(sizeof(*p));
	*p = zprog;
	p->lineno = nearln;
	pc++;
	if(firstp == P) {
		firstp = p;
		lastp = p;
		return;
	}
	lastp->link = p;
	lastp = p;
}

void
gargs(Node *n, Node *tn1, Node *tn2)
{
	long regs;
	Node fnxargs[20], *fnxp;

	regs = cursafe;

	fnxp = fnxargs;
	garg1(n, tn1, tn2, 0, &fnxp);	/* compile fns to temps */

	curarg = 0;
	fnxp = fnxargs;
	garg1(n, tn1, tn2, 1, &fnxp);	/* compile normal args and temps */

	cursafe = regs;
}

void
garg1(Node *n, Node *tn1, Node *tn2, int f, Node **fnxp)
{
	Node nod;

	if(n == Z)
		return;
	if(n->op == OLIST) {
		garg1(n->left, tn1, tn2, f, fnxp);
		garg1(n->right, tn1, tn2, f, fnxp);
		return;
	}
	if(f == 0) {
		if(n->complex >= FNX) {
			regsalloc(*fnxp, n);
			nod = znode;
			nod.op = OAS;
			nod.left = *fnxp;
			nod.right = n;
			nod.type = n->type;
			cgen(&nod, Z);
			(*fnxp)++;
		}
		return;
	}
	if(typesu[n->type->etype] || iscmplx(n->type->etype)) {
		regaalloc(tn2, n);
		if(n->complex >= FNX) {
			sugen(*fnxp, tn2, n->type->width);
			(*fnxp)++;
		} else
			sugen(n, tn2, n->type->width);
		return;
	}
	if(REGARG >= 0 && curarg == 0 && typechlpv[n->type->etype]) {
		regaalloc1(tn1, n);
		if(n->complex >= FNX) {
			cgen(*fnxp, tn1);
			(*fnxp)++;
		} else
			cgen(n, tn1);
		return;
	}
	if(vconst(n) == 0) {
		regaalloc(tn2, n);
		gopcode(OAS, n, Z, tn2);
		return;
	}
	regalloc(tn1, n, Z);
	if(n->complex >= FNX) {
		cgen(*fnxp, tn1);
		(*fnxp)++;
	} else
		cgen(n, tn1);
	regaalloc(tn2, n);
	gopcode(OAS, tn1, Z, tn2);
	regfree(tn1);
}

Node*
nodgconst(vlong v, Type *t)
{
	if(!typev[t->etype])
		return nodconst((long)v);
	vconstnode.vconst = v;
	return &vconstnode;
}

Node*
nodconst(long v)
{
	constnode.vconst = v;
	return &constnode;
}

Node*
nod32const(vlong v)
{
	constnode.vconst = v & MASK(32);
	return &constnode;
}

Node*
nodfconst(double d)
{
	fconstnode.fconst = d;
	return &fconstnode;
}

void
nodreg(Node *n, Node *nn, int reg)
{
	*n = qregnode;
	n->reg = reg;
	n->type = nn->type;
	n->lineno = nn->lineno;
}

void
regret(Node *n, Node *nn)
{
	int r;

	r = REGRET;
	if(typefd[nn->type->etype])
		r = FREGRET+NREG;
	nodreg(n, nn, r);
	reg[r]++;
}

void
regalloc(Node *n, Node *tn, Node *o)
{
	int i, j;
	static int lasti, lastf;

	switch(tn->type->etype) {
	case TCHAR:
	case TUCHAR:
	case TSHORT:
	case TUSHORT:
	case TINT:
	case TUINT:
	case TLONG:
	case TULONG:
	case TVLONG:
	case TUVLONG:
	case TIND:
		if(o != Z && o->op == OREGISTER) {
			i = o->reg;
			if(i >= 0 && i < NREG)
				goto out;
		}
		j = lasti + REGRET+1;
		for(i=REGRET+1; i<NREG; i++) {
			if(j >= NREG)
				j = REGRET+1;
			if(reg[j] == 0 && resvreg[j] == 0) {
				i = j;
				lasti = (i - REGRET) % 5;
				goto out;
			}
			j++;
		}
		diag(tn, "out of fixed registers");
		goto err;

	case TFLOAT:
	case TDOUBLE:
		if(o != Z && o->op == OREGISTER) {
			i = o->reg;
			if(i >= NREG && i < NREG+NFREG)
				goto out;
		}
		j = lastf + NREG;
		for(i=NREG; i<NREG+NFREG; i++) {
			if(j >= NREG+NFREG)
				j = NREG;
			if(reg[j] == 0) {
				i = j;
				lastf = (i - NREG) % 5;
				goto out;
			}
			j++;
		}
		diag(tn, "out of float registers");
		goto err;
	}
	diag(tn, "unknown type in regalloc: %T", tn->type);
err:
	nodreg(n, tn, 0);
	return;
out:
	reg[i]++;
	lasti++;
	nodreg(n, tn, i);
}

void
regialloc(Node *n, Node *tn, Node *o)
{
	Node nod;

	nod = *tn;
	nod.type = types[TIND];
	regalloc(n, &nod, o);
}

void
regfree(Node *n)
{
	int i;

	i = 0;
	if(n->op != OREGISTER && n->op != OINDREG)
		goto err;
	i = n->reg;
	if(i < 0 || i >= sizeof(reg))
		goto err;
	if(reg[i] <= 0)
		goto err;
	reg[i]--;
	return;
err:
	diag(n, "error in regfree: %d", i);
}

void
regsalloc(Node *n, Node *nn)
{
	cursafe = align(cursafe, nn->type, Aaut3);
	maxargsafe = maxround(maxargsafe, cursafe+curarg);
	*n = *nodsafe;
	n->xoffset = -(stkoff + cursafe);
	n->type = nn->type;
	n->etype = nn->type->etype;
	n->lineno = nn->lineno;
}

void
regaalloc1(Node *n, Node *nn)
{
	nodreg(n, nn, REGARG);
	reg[REGARG]++;
	curarg = align(curarg, nn->type, Aarg1);
	curarg = align(curarg, nn->type, Aarg2);
	maxargsafe = maxround(maxargsafe, cursafe+curarg);
}

void
regaalloc(Node *n, Node *nn)
{
	curarg = align(curarg, nn->type, Aarg1);
	*n = *nn;
	n->op = OINDREG;
	n->reg = REGSP;
	n->xoffset = curarg + SZ_VLONG;
	n->complex = 0;
	n->addable = 20;
	curarg = align(curarg, nn->type, Aarg2);
	maxargsafe = maxround(maxargsafe, cursafe+curarg);
}

void
regind(Node *n, Node *nn)
{

	if(n->op != OREGISTER) {
		diag(n, "regind not OREGISTER");
		return;
	}
	n->op = OINDREG;
	n->type = nn->type;
}

void
raddr(Node *n, Prog *p)
{
	Adr a;

	naddr(n, &a);
	if(a.type == D_CONST && a.offset == 0) {
		a.type = D_REG;
		a.reg = REGZERO;
	}
	if(a.type != D_REG && a.type != D_FREG) {
		if(n)
			diag(n, "bad in raddr: %O", n->op);
		else
			diag(n, "bad in raddr: <null>");
		p->reg = NREG;
	} else
		p->reg = a.reg;
}

void
naddr(Node *n, Adr *a)
{
	/*
	 * `vlong', because `Adr.offset' is a vlong here and so is
	 * `Node.vconst': a 32-bit `v' narrows an address offset on the
	 * way through this function.  Measured NOT to be clisp's
	 * truncation -- narrowing it on a host build did not reproduce
	 * that, which is how `cc/cc.h's `xoffset' was found instead --
	 * but it is the same family and wrong for the same reason.
	 */
	vlong v;

	a->type = D_NONE;
	if(n == Z)
		return;
	switch(n->op) {
	default:
	bad:
		diag(n, "bad in naddr: %O", n->op);
		break;

	case OREGISTER:
		a->type = D_REG;
		a->sym = S;
		a->reg = n->reg;
		if(a->reg >= NREG) {
			a->type = D_FREG;
			a->reg -= NREG;
		}
		break;

	case OIND:
		naddr(n->left, a);
		if(a->type == D_REG) {
			a->type = D_OREG;
			break;
		}
		if(a->type == D_CONST) {
			a->type = D_OREG;
			break;
		}
		goto bad;

	case OINDREG:
		a->type = D_OREG;
		a->sym = S;
		a->offset = n->xoffset;
		a->reg = n->reg;
		break;

	case ONAME:
		a->etype = n->etype;
		a->type = D_OREG;
		a->name = D_STATIC;
		a->sym = n->sym;
		a->offset = n->xoffset;
		if(n->class == CSTATIC || n->class == CLOCAL)
			break;
		if(n->class == CEXTERN || n->class == CGLOBL) {
			a->name = D_EXTERN;
			break;
		}
		if(n->class == CAUTO) {
			a->name = D_AUTO;
			break;
		}
		if(n->class == CPARAM) {
			a->name = D_PARAM;
			break;
		}
		goto bad;

	case OCONST:
		a->sym = S;
		a->reg = NREG;
		if(typefd[n->type->etype]) {
			a->type = D_FCONST;
			a->dval = n->fconst;
		} else {
			a->type = D_CONST;
			a->offset = constval(n, n->type->etype);
		}
		break;

	case OADDR:
		naddr(n->left, a);
		if(a->type == D_OREG) {
			a->type = D_CONST;
			break;
		}
		goto bad;

	case OADD:
		if(n->left->op == OCONST) {
			naddr(n->left, a);
			v = a->offset;
			naddr(n->right, a);
		} else {
			naddr(n->right, a);
			v = a->offset;
			naddr(n->left, a);
		}
		a->offset += v;
		break;

	}
}

/*
 * the load and the store of a type
 */
static int
memop(int et, int load)
{
	switch(et) {
	case TCHAR:
		return AMOVB;
	case TUCHAR:
		return load? AMOVBU: AMOVB;
	case TSHORT:
		return AMOVH;
	case TUSHORT:
		return load? AMOVHU: AMOVH;
	case TINT:
	case TUINT:
	case TLONG:
	case TULONG:
		return AMOVW;
	case TFLOAT:
		return AMOVF;
	case TDOUBLE:
		return AMOVD;
	}
	return AMOV;
}

static int
pluszero(double d)
{
	Ieee e;

	ieeedtod(&e, d);
	return e.l == 0 && e.h == 0;
}

/*
 * The address of a name and more than 32 bits, as in &x + (1LL<<48), which
 * is how clisp tags a pointer.  An instruction has the name and 32 bits;
 * the number is added.
 */
static int
wideaddr(Node *f, Node *t)
{
	Node nod, nod1;
	Adr a;

	if(f->op != OADDR && f->op != OADD || t->op != OREGISTER)
		return 0;
	naddr(f, &a);
	if(a.type != D_CONST || a.sym == S || (vlong)(int)a.offset == a.offset)
		return 0;
	nod = *nodconst(0);
	nod.type = types[TVLONG];
	nod.vconst = a.offset;
	regalloc(&nod1, &nod, Z);
	gins(AMOV, &nod, &nod1);
	gins(AMOV, f, t);
	p->from.offset = 0;
	gins(AADD, &nod1, t);
	regfree(&nod1);
	return 1;
}

void
gmove(Node *f, Node *t)
{
	int ft, tt, a, small;
	Node nod, nod1;

	ft = f->type->etype;
	tt = t->type->etype;

	/*
	 * a load --
	 * put it into a register then
	 * worry what to do with it.
	 */
	if(f->op == ONAME || f->op == OINDREG || f->op == OIND) {
		regalloc(&nod, f, t);
		gins(memop(ft, 1), f, &nod);
		gmove(&nod, t);
		regfree(&nod);
		return;
	}

	/*
	 * a store --
	 * put it into a register then
	 * store it.
	 */
	if(t->op == ONAME || t->op == OINDREG || t->op == OIND) {
		a = memop(tt, 0);
		if(!typefd[ft] && !typefd[tt]) {
			/* the store takes the bytes it wants */
			if(f->op == OCONST && f->vconst == 0
			|| f->op == OREGISTER && ewidth[tt] <= ewidth[ft]) {
				gins(a, f, t);
				return;
			}
		}
		if(ft == tt)
			regalloc(&nod, t, f);
		else
			regalloc(&nod, t, Z);
		gmove(f, &nod);
		gins(a, &nod, t);
		regfree(&nod);
		return;
	}

	/*
	 * a constant: once for all what it is in the type of t
	 */
	if(f->op == OCONST) {
		if(typefd[ft] && typefd[tt]) {
			if(pluszero(f->fconst)) {
				nodreg(&nod, &qregnode, REGZERO);
				gins(tt == TFLOAT? AMOVVF: AMOVVD, &nod, t);
				return;
			}
			nod = *f;
			nod.type = t->type;
			gins(memop(tt, 1), &nod, t);
			return;
		}
		if(typefd[ft] || typefd[tt]) {
			regalloc(&nod, f, Z);
			gmove(f, &nod);
			gmove(&nod, t);
			regfree(&nod);
			return;
		}
		nod = *f;
		nod.vconst = constval(f, tt);
		nod.type = types[TVLONG];
		gins(AMOV, &nod, t);
		return;
	}

	/*
	 * type x type
	 */
	small = ewidth[ft] < SZ_LONG;
	a = AGOK;
	if(typefd[ft]) {
		switch(tt) {
		case TDOUBLE:
			a = ft == TFLOAT? AMOVFD: AMOVD;
			break;
		case TFLOAT:
			a = ft == TFLOAT? AMOVF: AMOVDF;
			break;
		case TINT:
		case TLONG:
			a = ft == TFLOAT? AMOVFW: AMOVDW;
			break;
		case TVLONG:
			a = ft == TFLOAT? AMOVFV: AMOVDV;
			break;
		case TUVLONG:
		case TIND:
			a = ft == TFLOAT? AMOVFUV: AMOVDUV;
			break;
		case TUINT:
		case TULONG:
			/* by way of a vlong: a negative one wraps, as elsewhere */
			nod = qregnode;
			goto twostep;
		case TCHAR:
		case TUCHAR:
		case TSHORT:
		case TUSHORT:
			nod = regnode;
		twostep:
			regalloc(&nod1, &nod, t);
			gmove(f, &nod1);
			gmove(&nod1, t);
			regfree(&nod1);
			return;
		}
	} else
	if(typefd[tt]) {
		if(small) {
			regalloc(&nod, &regnode, Z);
			gmove(f, &nod);
			gmove(&nod, t);
			regfree(&nod);
			return;
		}
		switch(ft) {
		case TINT:
		case TLONG:
			a = tt == TFLOAT? AMOVWF: AMOVWD;
			break;
		case TUINT:
		case TULONG:
			a = tt == TFLOAT? AMOVUF: AMOVUD;
			break;
		case TVLONG:
			a = tt == TFLOAT? AMOVVF: AMOVVD;
			break;
		case TUVLONG:
		case TIND:
			a = tt == TFLOAT? AMOVUVF: AMOVUVD;
			break;
		}
	} else
	if(ft == tt)
		a = AMOV;
	else
	if(ewidth[tt] < SZ_LONG && (ewidth[tt] < ewidth[ft] || ewidth[tt] == ewidth[ft]))
		a = memop(tt, 1);
	else
	if(small)
		a = memop(ft, 1);
	else
	if(isv(ft))
		a = isv(tt)? AMOV: AMOVW;
	else
		a = isv(tt) && typeu[ft]? AMOVWU: AMOV;
	if(a == AGOK)
		diag(Z, "bad opcode in gmove %T -> %T", f->type, t->type);
	if(a == AMOV || a == AMOVF || a == AMOVD)
	if(samaddr(f, t))
		return;
	if(a == AMOV && wideaddr(f, t))
		return;
	gins(a, f, t);
}

/*
 * the operand of a comparison; there is no shorter way here
 */
void
gmover(Node *f, Node *t)
{
	gmove(f, t);
}

void
gins(int a, Node *f, Node *t)
{

	nextpc();
	p->as = a;
	if(f != Z)
		naddr(f, &p->from);
	if(t != Z)
		naddr(t, &p->to);
	if(debug['g'])
		print("%P\n", p);
}

static int
fitsop(int o, vlong v)
{
	switch(o) {
	case OEQ:
	case ONE:
	case OLT:
	case OLE:
	case OGE:
	case OGT:
	case OLO:
	case OLS:
	case OHS:
	case OHI:
		return v == 0;		/* there is a register that is 0 */

	case OASHL:
	case OASHR:
	case OLSHR:
	case OASASHL:
	case OASASHR:
	case OASLSHR:
		return 1;

	case OADD:
	case OASADD:
	case OAND:
	case OASAND:
	case OOR:
	case OASOR:
	case OXOR:
	case OASXOR:
		return v >= -2048 && v < 2048;

	case OSUB:
	case OASSUB:
		return v > -2048 && v <= 2048;	/* jl adds the negative */
	}
	return 0;
}

/*
 * a comparison of floating point, and a branch on it.  With cond set, o is
 * the opposite of what the program says and the branch is for when that is
 * not so, which with a NaN is not the same as o.
 */
static void
fcompare(int o, int cond, int et, Node *f1, Node *f2)
{
	int a, want;
	Node *t;

	if(cond)
		o = comrel[relindex(o)];
	want = !cond;
	if(o == ONE) {
		o = OEQ;
		want = !want;
	}
	if(o == OGT || o == OGE) {
		t = f1;
		f1 = f2;
		f2 = t;
		o = o == OGT? OLT: OLE;
	}
	switch(o) {
	default:
		diag(Z, "bad in fcompare %O", o);
	case OEQ:
		a = et == TFLOAT? ACMPEQF: ACMPEQD;
		break;
	case OLT:
		a = et == TFLOAT? ACMPLTF: ACMPLTD;
		break;
	case OLE:
		a = et == TFLOAT? ACMPLEF: ACMPLED;
		break;
	}
	nextpc();
	p->as = a;
	naddr(f1, &p->from);
	raddr(f2, p);
	p->to.type = D_REG;
	p->to.reg = REGTMP;
	if(debug['g'])
		print("%P\n", p);
	nextpc();
	p->as = want? ABNE: ABEQ;
	p->from.type = D_REG;
	p->from.reg = REGTMP;
	p->reg = REGZERO;
	if(debug['g'])
		print("%P\n", p);
}

void
gopcode(int o, Node *f1, Node *f2, Node *t)
{
	int a, et, cond, w;
	Node nod, nod1;
	Adr ta;
	vlong v;

	et = TLONG;
	if(f1 != Z && f1->type != T) {
		et = f1->type->etype;
		if(f1->op == OCONST){
			if(t != Z && t->type != T)
				et = t->type->etype;
			else if(f2 != Z && f2->type != T && ewidth[f2->type->etype] > ewidth[et])
				et = f2->type->etype;
		}
	}
	cond = o & BTRUE;
	o &= ~BTRUE;
	if(o == OAS) {
		gmove(f1, t);
		return;
	}
	if(f1 != Z && f1->op == OCONST && !typefd[f1->type->etype]) {
		v = constval(f1, isv(et)? TVLONG: TLONG);
		nod = *f1;
		nod.vconst = v;
		nod.type = types[isv(et)? TVLONG: TLONG];
		if(!fitsop(o, v)) {
			regalloc(&nod1, &nod, Z);
			gmove(&nod, &nod1);
			gopcode(o|cond, &nod1, f2, t);
			regfree(&nod1);
			return;
		}
		f1 = &nod;
	}
	w = !isv(et);
	a = AGOK;
	switch(o) {
	case OASADD:
	case OADD:
		a = w? AADDW: AADD;
		if(et == TFLOAT)
			a = AADDF;
		else if(et == TDOUBLE)
			a = AADDD;
		break;

	case OASSUB:
	case OSUB:
		a = w? ASUBW: ASUB;
		if(et == TFLOAT)
			a = ASUBF;
		else if(et == TDOUBLE)
			a = ASUBD;
		break;

	case OASOR:
	case OOR:
		a = AOR;
		break;

	case OASAND:
	case OAND:
		a = AAND;
		break;

	case OASXOR:
	case OXOR:
		a = AXOR;
		break;

	case OASLSHR:
	case OLSHR:
		a = w? ASRLW: ASRL;
		break;

	case OASASHR:
	case OASHR:
		a = w? ASRAW: ASRA;
		break;

	case OASASHL:
	case OASHL:
		a = w? ASLLW: ASLL;
		break;

	case OFUNC:
		a = AJAL;
		break;

	case OASMUL:
	case OMUL:
		a = w? AMULW: AMUL;
		if(et == TFLOAT)
			a = AMULF;
		else if(et == TDOUBLE)
			a = AMULD;
		break;

	case OASDIV:
	case ODIV:
		a = w? ADIVW: ADIV;
		if(et == TFLOAT)
			a = ADIVF;
		else if(et == TDOUBLE)
			a = ADIVD;
		break;

	case OASMOD:
	case OMOD:
		a = w? AREMW: AREM;
		break;

	case OASLMUL:
	case OLMUL:
		a = w? AMULW: AMUL;
		break;

	case OASLMOD:
	case OLMOD:
		a = w? AREMUW: AREMU;
		break;

	case OASLDIV:
	case OLDIV:
		a = w? ADIVUW: ADIVU;
		break;

	case OCOM:
		nextpc();
		p->as = AXOR;
		naddr(nodconst(-1), &p->from);
		raddr(f1, p);
		naddr(t, &p->to);
		goto done;

	case ONEG:
		if(typefd[et]) {
			a = et == TFLOAT? ANEGF: ANEGD;
			break;
		}
		nextpc();
		p->as = w? ASUBW: ASUB;
		naddr(f1, &p->from);
		p->reg = REGZERO;
		naddr(t, &p->to);
		goto done;

	case OEQ:
	case ONE:
	case OLT:
	case OLE:
	case OGE:
	case OGT:
	case OLO:
	case OLS:
	case OHS:
	case OHI:
		if(typefd[et]) {
			fcompare(o, cond != 0, et, f1, f2);
			return;
		}
		nextpc();
		switch(o) {
		case OEQ:	p->as = ABEQ; break;
		case ONE:	p->as = ABNE; break;
		case OLT:	p->as = ABLT; break;
		case OLE:	p->as = ABLE; break;
		case OGE:	p->as = ABGE; break;
		case OGT:	p->as = ABGT; break;
		case OLO:	p->as = ABLTU; break;
		case OLS:	p->as = ABLEU; break;
		case OHS:	p->as = ABGEU; break;
		case OHI:	p->as = ABGTU; break;
		}
		naddr(f1, &p->from);
		if(p->from.type == D_CONST) {
			p->from = zprog.from;
			p->from.type = D_REG;
			p->from.reg = REGZERO;
		}
		raddr(f2, p);
		goto done;
	}
	if(a == AGOK)
		diag(Z, "bad in gopcode %O", o);
	nextpc();
	p->as = a;
	if(f1 != Z)
		naddr(f1, &p->from);
	if(f2 != Z) {
		naddr(f2, &ta);
		p->reg = ta.reg;
	}
	if(t != Z)
		naddr(t, &p->to);
done:
	if(debug['g'])
		print("%P\n", p);
}

int
samaddr(Node *f, Node *t)
{
	return f->op == OREGISTER && t->op == OREGISTER && f->reg == t->reg;
}

void
gbranch(int o)
{
	int a;

	a = AGOK;
	switch(o) {
	case ORETURN:
		a = ARET;
		break;
	case OGOTO:
		a = AJMP;
		break;
	}
	nextpc();
	if(a == AGOK) {
		diag(Z, "bad in gbranch %O",  o);
		nextpc();
	}
	p->as = a;
}

void
patch(Prog *op, long pc)
{

	op->to.offset = pc;
	op->to.type = D_BRANCH;
}

void
gpseudo(int a, Sym *s, Node *n)
{

	nextpc();
	p->as = a;
	p->from.type = D_OREG;
	p->from.sym = s;
	p->from.name = D_EXTERN;
	if(a == ATEXT)
		p->reg = (profileflg ? 0 : NOPROF);
	/*
	 * -C: COMDAT, see cc/cc.h.  `reg' is the flags field here too.
	 * ADATA is left out: there it is the width.
	 */
	if(dupokall && a == ATEXT)
		p->reg |= DUPOK;
	if(dupokall && a == AGLOBL)
		p->reg = DUPOK;
	if(s->class == CSTATIC || s->class == CLOCAL)
		p->from.name = D_STATIC;
	naddr(n, &p->to);
	if(a == ADATA || a == AGLOBL)
		pc--;
}

/*
 * fits the 12 bits of an instruction
 */
int
sconst(Node *n)
{
	if(n->op == OCONST)
	if(!typefd[n->type->etype])
		return n->vconst >= -2048 && n->vconst < 2048;
	return 0;
}

int
zconst(Node *n)
{
	return n->op == OCONST && !typefd[n->type->etype] && n->vconst == 0;
}

int
sval(vlong v)
{
	return v >= -2048 && v < 2048;
}

int
usableoffset(Node *n, vlong o, Node *v)
{
	USED(n);
	if(v != nil){
		if(v->op != OCONST || typefd[v->type->etype])
			return 0;
		o += v->vconst;
	}
	return sval(o);
}

long
exreg(Type *t)
{
	long o;

	if(typechlpv[t->etype]) {
		if(exregoffset <= REGEXT-2)
			return 0;
		o = exregoffset;
		if(reg[o] && !resvreg[o])
			return 0;
		resvreg[o] = reg[o] = 1;
		exregoffset--;
		return o;
	}
	return 0;
}

schar	ewidth[NTYPE] =
{
	-1,		/* [TXXX] */
	SZ_CHAR,	/* [TCHAR] */
	SZ_CHAR,	/* [TUCHAR] */
	SZ_SHORT,	/* [TSHORT] */
	SZ_SHORT,	/* [TUSHORT] */
	SZ_INT,		/* [TINT] */
	SZ_INT,		/* [TUINT] */
	SZ_LONG,	/* [TLONG] */
	SZ_LONG,	/* [TULONG] */
	SZ_VLONG,	/* [TVLONG] */
	SZ_VLONG,	/* [TUVLONG] */
	SZ_FLOAT,	/* [TFLOAT] */
	SZ_DOUBLE,	/* [TDOUBLE] */
	SZ_IND,		/* [TIND] */
	0,		/* [TFUNC] */
	-1,		/* [TARRAY] */
	0,		/* [TVOID] */
	-1,		/* [TSTRUCT] */
	-1,		/* [TUNION] */
	SZ_INT,		/* [TENUM] */
};

long	ncast[NTYPE] =
{
	0,				/* [TXXX] */
	BCHAR|BUCHAR,			/* [TCHAR] */
	BCHAR|BUCHAR,			/* [TUCHAR] */
	BSHORT|BUSHORT,			/* [TSHORT] */
	BSHORT|BUSHORT,			/* [TUSHORT] */
	BINT|BUINT|BLONG|BULONG,	/* [TINT] */
	BINT|BUINT|BLONG|BULONG,	/* [TUINT] */
	BINT|BUINT|BLONG|BULONG,	/* [TLONG] */
	BINT|BUINT|BLONG|BULONG,	/* [TULONG] */
	BVLONG|BUVLONG|BIND,			/* [TVLONG] */
	BVLONG|BUVLONG|BIND,			/* [TUVLONG] */
	BFLOAT,				/* [TFLOAT] */
	BDOUBLE,			/* [TDOUBLE] */
	BVLONG|BUVLONG|BIND,		/* [TIND] */
	0,				/* [TFUNC] */
	0,				/* [TARRAY] */
	0,				/* [TVOID] */
	BSTRUCT,			/* [TSTRUCT] */
	BUNION,				/* [TUNION] */
	0,				/* [TENUM] */
};
