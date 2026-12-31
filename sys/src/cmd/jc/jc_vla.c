#include "gc.h"

/*
 * Stack allocated at run time: alloca() and variable-length arrays.
 * This is 6c/6c_vla.c for RISC-V; R30 is BP there.
 *
 * Autos and parameters are addressed off SP here, and no register survives
 * a call, so a function that moves SP needs both a register that keeps the
 * SP it began with and a place to get it back from.  Once SP has moved the
 * only thing known about any place is its distance from the SP of now:
 *
 *	SP + 0		where the linker has saved LR, in the first SP
 *	SP + 8		arguments of calls and temporaries, and what tmpauto() made
 *	SP + slot	Rfp is here; jl makes the frame a multiple of 8
 *	above		what was allocated, or the autos
 *
 * Every allocation writes Rfp again in the slot of its new SP.  cgen knows
 * nothing of this but not to use Rfp.  When the function is finished and
 * optimised dynstkfix() goes over it and
 *
 *	- makes every D_AUTO and D_PARAM an offset from Rfp,
 *	- sets Rfp and the slot at the beginning,
 *	- fetches Rfp from the slot after every JAL,
 *	- writes the slot after every MOV to SP, and fills in the
 *	  numbers that depend on where the slot is,
 *	- gives SP back before every RET.
 */
enum
{
	Rfp	= REGDYN,
	/* numbers that wait for the size of the frame */
	Mark	= 0x7a110ca,	/* from the new SP to the block */
	Msize	= 0x7a110cb,	/* what is added to the size */
};

static void
getsp(Node *r)
{
	gins(AMOV, r, r);
	p->from.type = D_SP;
	p->from.reg = REGSP;
}

static void
setsp(Node *r)
{
	gins(AMOV, r, r);
	p->to.type = D_SP;
	p->to.reg = REGSP;
}

void
cgalloca(Node *l, Node *nn)
{
	Node nsize, nres;

	regalloc(&nsize, l, Z);
	cgen(l, &nsize);
	regalloc(&nres, &qregnode, nn);
	gins(AADD, nodconst(Msize), &nsize);
	gins(AAND, nodconst(-16), &nsize);
	getsp(&nres);
	gins(ASUB, &nsize, &nres);
	setsp(&nres);
	regfree(&nsize);
	if(nn != Z){
		gins(AADD, nodconst(Mark), &nres);
		gins(AAND, nodconst(-16), &nres);
		nres.type = nn->type;
		gmove(&nres, nn);
	}
	regfree(&nres);
}

void
spsave(Node *n)
{
	Node nod;

	regsalloc(n, &qregnode);
	regalloc(&nod, &qregnode, Z);
	getsp(&nod);
	gins(AMOV, &nod, n);
	regfree(&nod);
}

void
sprestore(Node *n)
{
	Node nod;

	regalloc(&nod, &qregnode, Z);
	gins(AMOV, n, &nod);
	setsp(&nod);
	regfree(&nod);
}

static void
fixadr(Adr *a, long frame, long slot)
{
	/*
	 * The new block ends below the old SP: the temporaries are above it.
	 * So slot+8 more than the size, 15 to align the address and 15 to
	 * round the sum.
	 */
	if(a->type == D_CONST && a->name == D_NONE) {
		if(a->offset == Msize)
			a->offset = slot + 8 + 15 + 15;
		else if(a->offset == Mark)
			a->offset = slot + 8 + 15;
		return;
	}
	if(a->type != D_OREG && a->type != D_CONST)
		return;
	switch(a->name) {
	default:
		return;
	case D_AUTO:
		a->offset += frame;
		break;
	case D_PARAM:
		a->offset += frame + 8;
		break;
	}
	/* $n(Rfp), for a constant */
	a->name = D_NONE;
	a->sym = S;
	a->reg = Rfp;
}

static Prog*
after(Prog *q)
{
	Prog *n;

	n = alloc(sizeof(*n));
	*n = zprog;
	n->lineno = q->lineno;
	n->as = AMOV;
	n->link = q->link;
	q->link = n;
	if(lastp == q)
		lastp = n;
	return n;
}

static void
isreg(Adr *a, int type, int reg)
{
	a->type = type;
	a->reg = reg;
}

static Prog*
saveslot(Prog *q, long slot)
{
	q = after(q);
	isreg(&q->from, D_REG, Rfp);
	isreg(&q->to, D_OREG, REGSP);
	q->to.offset = slot;
	return q;
}

static int
counted(Prog *q)
{
	switch(q->as) {
	case ANOP:		/* regopt() does not count them, nextpc() did */
		return debug['N'] && !debug['R'] && !debug['P'];
	case ADATA:
	case AGLOBL:
	case ANAME:
	case ASIGNAME:
		return 0;
	}
	return 1;
}

/*
 * text is nil at the beginning of the function, its ATEXT at the end
 */
void
dynstkfix(void *text)
{
	Prog *q, *n;
	static long autos;
	long frame, slot, i, count, base, new, *map;

	if(text == nil) {
		reg[Rfp]++;
		/* an auto: tmpauto() can still put others below it */
		stkoff = round(stkoff, 8) + 8;
		autos = stkoff;
		return;
	}
	reg[Rfp]--;

	q = text;
	frame = ((q->to.offset + 7) & ~7) + 8;	/* as jl does it */
	slot = frame - autos;

	count = 0;
	for(; q != P; q = q->link)
		count += counted(q);
	base = pc - count;		/* `pc' is that of the next one */
	map = alloc(count*sizeof(*map));

	i = 0;
	n = nil;
	new = base;			/* the numbers from here on */
	for(q = text; q != P; q = n) {
		n = q->link;
		if(!counted(q))
			continue;
		map[i++] = new++;
		if(q->as == ANOP)
			q->from = zprog.from;	/* was only a mention */
		if(q != text) {
			fixadr(&q->from, frame, slot);
			fixadr(&q->to, frame, slot);
		}
		switch(q->as) {
		case ATEXT:
			q = after(q);
			isreg(&q->from, D_SP, REGSP);
			isreg(&q->to, D_REG, Rfp);
			saveslot(q, slot);
			new += 2;
			break;
		case AJAL:
			q = after(q);
			isreg(&q->from, D_OREG, REGSP);
			q->from.offset = slot;
			isreg(&q->to, D_REG, Rfp);
			new++;
			break;
		case AMOV:
			if(q->to.type == D_SP) {
				saveslot(q, slot);
				new++;
			}
			break;
		case ARET:
			/* the RET becomes the MOV, which is what is jumped to */
			after(q);
			q->link->as = ARET;
			q->link->from = q->from;
			q->link->to = q->to;
			q->as = AMOV;
			q->from = zprog.from;
			q->to = zprog.to;
			isreg(&q->from, D_REG, Rfp);
			isreg(&q->to, D_SP, REGSP);
			new++;
			break;
		}
	}
	for(q = text; q != P; q = q->link) {
		/* it was not D_REG so that the optimizer left it alone */
		if(q->from.type == D_SP)
			q->from.type = D_REG;
		if(q->to.type == D_SP)
			q->to.type = D_REG;
		if(q->to.type == D_BRANCH && q->to.sym == S)
			q->to.offset = map[q->to.offset - base];
	}
	pc = new;
}
