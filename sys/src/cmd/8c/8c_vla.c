#include "gc.h"

/*
 * Stack allocated at run time: alloca() and variable-length arrays.
 * This is 6c/6c_vla.c with BP for BP, and addresses are constants here.
 *
 * Autos and parameters are addressed off SP here, and no register survives
 * a call, so a function that moves SP needs both a register that keeps the
 * SP it began with and a place to get it back from.  Once SP has moved the
 * only thing known about any place is its distance from the SP of now:
 *
 *	SP + 0		arguments of calls and temporaries, and what tmpauto() made
 *	SP + slot	BP is here
 *	above		what was allocated, or the autos
 *
 * Every allocation writes BP again in the slot of its new SP.  cgen knows
 * nothing of this but not to use BP.  When the function is finished and
 * optimised dynstkfix() goes over it and
 *
 *	- makes every D_AUTO and D_PARAM an offset from BP,
 *	- sets BP and the slot at the beginning,
 *	- fetches BP from the slot after every CALL,
 *	- writes the slot after every SUBL from SP, and fills in the
 *	  numbers that depend on where the slot is,
 *	- gives SP back before every RET.
 */
enum
{
	Rfp	= D_BP,
	/* numbers that wait for the size of the frame */
	Mark	= 0x7a110ca,	/* offset of the LEAL */
	Msize	= 0x7a110cb,	/* what is added to the size */
};

void
cgalloca(Node *l, Node *nn)
{
	Node nsize, nsp, nres;

	regalloc(&nsize, l, Z);
	cgen(l, &nsize);
	gins(AADDL, nodconst(Msize), &nsize);
	gins(AANDL, nodconst(-16), &nsize);
	nodreg(&nsp, &nsize, D_SP);
	gins(ASUBL, &nsize, &nsp);
	regfree(&nsize);
	if(nn == Z)
		return;
	regalloc(&nres, &regnode, nn);
	nsp.op = OINDREG;
	nsp.xoffset = Mark;
	gins(ALEAL, &nsp, &nres);
	gins(AANDL, nodconst(-16), &nres);
	nres.type = nn->type;
	gmove(&nres, nn);
	regfree(&nres);
}

void
spsave(Node *n)
{
	Node nsp;

	regsalloc(n, &regnode);
	nodreg(&nsp, &regnode, D_SP);
	gins(AMOVL, &nsp, n);
}

void
sprestore(Node *n)
{
	Node nsp;

	nodreg(&nsp, &regnode, D_SP);
	gins(AMOVL, n, &nsp);
}

static void
fixadr(Prog *q, Adr *a, long frame, long slot)
{
	int t;

	/*
	 * The new block ends below the old SP: the temporaries are above it.
	 * So slot+4 more than the size, 15 to align the address and 15 to
	 * round the sum.
	 */
	if(a->offset == Msize) {
		a->offset = slot + 4 + 15 + 15;
		return;
	}
	t = a->type == D_ADDR? a->index: a->type;
	switch(t) {
	default:
		if(t == D_INDIR+D_SP && a->offset == Mark)
			a->offset = slot + 4 + 15;
		return;
	case D_AUTO:
		a->offset += frame;
		break;
	case D_PARAM:
		a->offset += frame + 4;
		break;
	}
	if(a->type == D_ADDR) {		/* MOVL $x-8(SP), AX */
		if(q->as != AMOVL || q->to.type < D_AX || q->to.type > D_DI)
			diag(Z, "address constant in a function with alloca: %P", q);
		q->as = ALEAL;
		a->index = D_NONE;
	}
	a->type = D_INDIR+Rfp;
	a->sym = S;
}

static Prog*
after(Prog *q)
{
	Prog *n;

	n = alloc(sizeof(*n));
	*n = zprog;
	n->lineno = q->lineno;
	n->as = AMOVL;
	n->link = q->link;
	q->link = n;
	if(lastp == q)
		lastp = n;
	return n;
}

static Prog*
saveslot(Prog *q, long slot)
{
	q = after(q);
	q->from.type = Rfp;
	q->to.type = D_INDIR+D_SP;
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
	q->to.offset = round(q->to.offset, 8);
	frame = q->to.offset;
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
			fixadr(q, &q->from, frame, slot);
			fixadr(q, &q->to, frame, slot);
		}
		switch(q->as) {
		case ATEXT:
			q = after(q);
			q->from.type = D_SP;
			q->to.type = Rfp;
			saveslot(q, slot);
			new += 2;
			break;
		case ACALL:
			q = after(q);
			q->from.type = D_INDIR+D_SP;
			q->from.offset = slot;
			q->to.type = Rfp;
			new++;
			break;
		case ASUBL:
			if(q->to.type == D_SP) {
				saveslot(q, slot);
				new++;
			}
			break;
		case ARET:
			/* the RET becomes the MOVL, which is what is jumped to */
			after(q);
			q->link->as = ARET;
			q->link->from = q->from;
			q->link->to = q->to;
			q->as = AMOVL;
			q->from = zprog.from;
			q->to = zprog.to;
			q->from.type = Rfp;
			q->to.type = D_SP;
			new++;
			break;
		}
	}
	for(q = text; q != P; q = q->link)
		if(q->to.type == D_BRANCH && q->to.sym == S)
			q->to.offset = map[q->to.offset - base];
	pc = new;
}
