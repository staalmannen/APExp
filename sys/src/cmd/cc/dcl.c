#include "cc.h"

static Node*	vlaauto(Type*, Node*, char*);
static Node*	vlacopy(Node*);
/* defined beside contig(), ~2200 lines down, and used by clitzero() here */
static Node*	initz(Node*, Type*, long, Node*);

/*
 * A hidden automatic variable of type t, for the type checker.  Most of
 * a function is checked when code is generated for it: its blocks are
 * closed by then, and adecl() would start again at the top of the frame,
 * on the function's own variables.  _Complex arithmetic did that.  Then
 * the frame grows instead, which codgen() adds to TEXT.
 */
Node*
tmpauto(Type *t, char *prefix)
{
	static long seq;
	char name[40];
	Sym *s;
	Node *n;

	snprint(name, sizeof name, ".%s%ld", prefix, seq++);
	s = slookup(name);
	if(autobn != 0)
		adecl(CAUTO, t, s);
	else {
		stkoff = align(stkoff, t, Aaut3);
		s->type = t;
		s->class = CAUTO;
		s->offset = -stkoff;
	}
	s->aused = 1;		/* after adecl(), which clears it */
	n = new(ONAME, Z, Z);
	n->sym = s;
	n->type = t;
	n->etype = t->etype;
	n->xoffset = s->offset;
	n->class = CAUTO;
	n->addable = 1;
	return n;
}

/*
 * compoundlit(t, initnode) -- lower a C99 compound literal to a hidden auto.
 *
 * Called from the cc.y xuexpr production after both the type and the
 * brace-enclosed initialiser list have been fully parsed.
 *
 *   t        resolved Type* (from dodecl(NODECL,...)  lastdcl, done
 *            by the grammar action before calling us)
 *   initnode the ilist tree built by the existing ilist production --
 *            same format as a normal variable initialiser
 *
 * We mirror exactly what the grammar does for  T name = { ... }:
 *
 *   push1(s)          save on dclstack so revertdcl() cleans up at
 *                     block exit  (C99 §6.5.2.5 p5: lifetime = block)
 *   adecl(CAUTO,t,s)  assign a frame slot (sets s->offset, stkoff)
 *   doinit(s,t,0,n)   generate the assignment tree
 *
 * Return value:
 *   init != Z:  OCOMMA(init-tree, ONAME)
 *               side-effects run first; ONAME is the lvalue on which
 *               postfix operators ([], ., ->, &, ...) compose normally.
 *   init == Z:  bare ONAME  (trivially-zero or empty literal)
 */
/*
 * clitzero -- zero every byte of a compound literal's hidden auto that the
 * initialiser list does not write.  C99 6.7.8p21 (and 6.5.2.5p1, which
 * defers to it): a member with no initialiser is initialised as an object
 * with static storage duration would be, i.e. to zero.
 *
 * WHY THIS IS NOT JUST A CALL TO contig().  `contig()' is exactly this
 * function for an ordinary declaration -- `adlist' in cc.y does
 * `doinit(); contig()' -- and compoundlit() is the ONE caller of doinit()
 * that never had the second half.  But contig()'s bulk arm emits an
 * **ODWHILE**, a STATEMENT, and everything compoundlit builds has to
 * survive cgen() in EXPRESSION context: the literal's value is an operand.
 * So the front and back trims are reused verbatim and the loop is spelled
 * out as straight-line stores instead.
 *
 * ORDER IS WHAT MAKES CLOBBERING SAFE, and it is the same reasoning
 * contig() relies on.  `initz()' skips a word only when it is ENTIRELY
 * covered, so a word holding both an initialised member and a gap is
 * zeroed whole -- and that is correct because every store this builds is
 * prepended, so all of them run BEFORE the member assignments in `n'.
 *
 * THE COST IS LINEAR AND IS THE REASON contig() HAS A LOOP: one store per
 * uncovered pointer-sized word, so `(char[4096]){0}' emits 512 of them
 * where a declaration emits a four-node loop.  Compound literals in this
 * tree are small (muon's `struct tstr' is 24 bytes); recorded rather than
 * capped, because a cap would have to reject legal C or fall back to a
 * statement this expression cannot hold.
 */
static Node*
clitzero(Node *q, Type *t, long v, Node *n)
{
	long w;
	Type *zt;

	w = t->width;
	if(w <= 0)
		return n;

	/* unaligned front -- contig()'s own arm, character for character */
	while(w > 0 && (v % ewidth[TIND]) != 0) {
		zt = types[TCHAR];
		if(w >= ewidth[TLONG] && (v % ewidth[TLONG]) == 0)
			zt = types[TLONG];
		n = initz(q, zt, v, n);
		v += zt->width;
		w -= zt->width;
	}

	/* the body, in the width contig() uses for its loop pointer */
	zt = ewidth[TIND] > ewidth[TLONG]? types[TVLONG]: types[TLONG];
	while(w >= zt->width) {
		n = initz(q, zt, v, n);
		v += zt->width;
		w -= zt->width;
	}

	/* and whatever tail is left over */
	while(w > 0) {
		n = initz(q, types[TCHAR], v, n);
		v++;
		w--;
	}
	return n;
}

Node*
compoundlit(Type *t, Node *initnode)
{
	static long litseq;
	char  name[32];
	Sym  *s;
	Node *var, *init, *seq, *p, *q;
	Decl *d;
	int class;
	long v;

	/* Unique hidden name; leading '.' follows Plan 9 convention
	 * (cf. mkvlasym "_vla%ld", fndecls "__func__"). */
	snprint(name, sizeof name, ".clit%ld", litseq++);
	s = slookup(name);

	/* Save sym state for revertdcl() at enclosing block exit. */
	d = push1(s);
	d->val   = DAUTO;

	/* C99 §6.5.2.5 p5: compound literal occurs outside function body
	 * has static storage duration. */
	class = CAUTO;
	if(autobn == 0)
		class = CSTATIC;

	/* Assign a stack or data slot; sets s->class, s->block, s->offset, stkoff. */
	adecl(class, t, s);

	/* Must come AFTER adecl() — adecl() unconditionally clears s->aused=0
	 * for CAUTO symbols (dcl.c ~line 1495), so setting aused before the
	 * call is silently overwritten.  Set it here to correctly suppress the
	 * "auto declared and not used" warning for hidden compound-literal
	 * temporaries (.clit0, .clit1, …). */
	s->aused = 1;		/* suppress "declared and not used" warning */

	/* Build the ONAME node callers and postfix operators will use. */
	var          = new(ONAME, Z, Z);
	var->sym     = s;
	var->type    = t;
	var->etype   = t->etype;
	var->xoffset = s->offset;
	var->class   = s->class;
	var->addable = 1;

	/* Generate assignment tree from the already-parsed ilist. */
	v = t->width;
	init = doinit(s, t, 0L, initnode);

	/*
	 * (int[]){1, 2, 3}: the size is known only now, and adecl() above
	 * reserved no bytes for it, so the next auto landed on top.  Reserve
	 * them and move what doinit() made, as contig() does for a
	 * declaration.
	 */
	if(class == CAUTO && init != Z && v == 0 && t->width != 0) {
		v = s->offset;
		autoffset = align(autoffset, t, Aaut3);
		s->offset = -autoffset;
		stkoff = maxround(stkoff, autoffset);
		symadjust(s, init, v - s->offset);
		var->xoffset = s->offset;
	}

	/*
	 * ZERO THE GAPS.  MEASURED: without this, `initzero-test' under pcc
	 * reports 6 failures where gcc reports 0 -- muon faulted in
	 * `memset(sb->buf, 0, sb->len)' with `sb->len' holding 2,731,952,
	 * because `tstr_init' ends
	 *     *sb = (struct tstr){.flags = .., .buf = .., .cap = ..};
	 * and `.len' is omitted.  The hidden auto is a stack slot like any
	 * other, so an omitted member kept whatever the frame last held.
	 *
	 * THE SYMPTOM LOOKED INTERMITTENT, AND THAT IS THE EVIDENCE FOR AN
	 * UNINITIALISED SLOT RATHER THAN A RULE.  In that run `.len' was
	 * garbage and `.s' was zero through a pointer, and the other way
	 * round into a local -- the same two gaps of the same struct, in
	 * the same program, differing only in what the frame last held.
	 * Section 6b, an array literal with three holes, passed outright.
	 * *A blanket "omitted members are never zeroed" would have been
	 * uniform; this is what a dirty slot looks like.*
	 *
	 * AND THE ONE DECLARATION CASE PASSED FOR A REAL REASON, not for
	 * that one: `adlist' in cc.y is `doinit(); contig()', so an
	 * ordinary `T x = {.c = 9};' has always had its gaps cleared.  That
	 * is what makes this the only site -- the asymmetry between the two
	 * productions is the whole bug, and it is why no amount of ordinary
	 * C in this tree ever tripped over it.
	 *
	 * MUST COME BEFORE THE OLIST->OCOMMA FLATTENING BELOW.  `covered1()'
	 * descends OLIST and OASI and nothing else, so once the tree is
	 * OCOMMA it reads as entirely uncovered and every member would be
	 * zeroed on top of its own initialiser.
	 *
	 * CAUTO only: a file-scope literal is CSTATIC, doinit() writes DATA
	 * records for it and BSS is already zero, so stores here would be
	 * both wrong and unreachable.
	 */
	if(class == CAUTO)
		init = clitzero(var, t, s->offset, init);

	/*
	 * doinit() builds the init tree with newlist(), which left-folds:
	 *   1 member:  OASI_a
	 *   2 members: OLIST(OASI_a, OASI_b)
	 *   3 members: OLIST(OLIST(OASI_a, OASI_b), OASI_c)   -- left-leaning
	 *   4 members: OLIST(OLIST(OLIST(a,b), c), d)
	 *
	 * gen() (statement generator) handles OLIST, but cgen() (expression
	 * generator) does not.  Our OCOMMA(init, var) wrapper puts the whole
	 * init tree into expression context, so we must convert every OLIST
	 * node to OCOMMA before returning.
	 *
	 * The old code walked only the right spine and missed left-child OLIST
	 * nodes present in trees with 3+ members, causing "unknown op in cgen: LIST".
	 *
	 * Fix: iterative in-order traversal (simulated with an explicit stack)
	 * that visits every leaf in left-to-right order and chains them into a
	 * left-leaning OCOMMA sequence.
	 */
	if(init != Z && init->op == OLIST) {
		Node *stk[256];
		int top;
		top = 0;
		seq = Z;
		p = init;
		for(;;) {
			while(p != Z && p->op == OLIST) {
				if(top < 256)
					stk[top++] = p;
				p = p->left;
			}
			q = p;
			if(q != Z) {
				if(seq == Z)
					seq = q;
				else {
					seq = new(OCOMMA, seq, q);
					seq->type = q->type != T ? q->type : t;
				}
			}
			if(top == 0)
				break;
			p = stk[--top]->right;
		}
		init = seq;
	}

	if(init != Z) {
		seq       = new(OCOMMA, init, var);
		seq->type = t;
		/*
		 * Mark the OCOMMA as an lvalue for scalar/pointer compound literals
		 * so that &(type){...} is addressable (C99 §6.5.2.5p4).
		 * Not set for struct/union/complex types — those go through sugen()
		 * and must not be treated as register-loadable by cgen().
		 */
		if(!iscmplx(t->etype) && !typesu[t->etype])
			seq->addable = 1;
		return seq;
	}
	return var;
}

Node*
dodecl(void (*f)(int,Type*,Sym*), int c, Type *t, Node *n)
{
	Sym *s;
	Node *n1;
	long v;

	nearln = lineno;
	lastfield = 0;

loop:
	if(n != Z)
	switch(n->op) {
	default:
		diag(n, "unknown declarator: %O", n->op);
		break;

	case OARRAY:
		t = typ(TARRAY, t);
		t->width = 0;
		n1 = n->right;
		n = n->left;
		if(n1 != Z) {
			complex(n1);
			if(n1->op == OCONST) {
				/* ordinary constant-size array */
				v = n1->vconst;
				if(v <= 0) {
					diag(n, "array size must be a positive constant");
					v = 1;
				}
				t->width = v * t->link->width;
			} else {
				/*
				 * C99 variable-length array (item 33) or VLA
				 * parameter (item 14).
				 *
				 * If the dimension is OVLAVAR the source wrote
				 * "a[*]" (unspecified VLA in a prototype); no
				 * runtime size variable is needed.
				 *
				 * Otherwise, for something declared in a function,
				 * the count and the byte count (what sizeof gives)
				 * go into hidden autos; vlaauto() leaves the
				 * assignments in vlapend for the grammar to put
				 * where the declaration stands. For a parameter
				 * only the element type is of any interest, and
				 * elsewhere there cannot be one.
				 *
				 * t->width stays 0 (unknown at compile time).
				 */
				Node *countvar, *sizevar, *typed;

				t->vla = 1;
				t->vlasizevar = Z;
				if(n1->op == OVLAVAR || f == pdecl)
					goto loop;
				if(f == NODECL && !vlaexpr)
					goto loop;
				if(f != adecl && f != NODECL || c == CSTATIC) {
					diag(n, "array size must be a constant");
					goto loop;
				}
				if(t->link->width <= 0) {
					diag(n, "variable-length array of variable-length arrays");
					goto loop;
				}
				/* complex() has typed it, and tcom() must not again */
				typed = new(ODOTDOT, vlacopy(n1), Z);
				typed->type = n1->type;
				countvar = vlaauto(types[TIND]->width == 8?
					types[TUVLONG]: types[TULONG], typed, ".vla");
				sizevar = countvar;
				if(t->link->width > 1) {
					n1 = new(OCONST, Z, Z);
					n1->vconst = t->link->width;
					n1->type = countvar->type;
					sizevar = vlaauto(countvar->type,
						new(OMUL, vlacopy(countvar), n1), ".vla");
				}
				t->vlasizevar = sizevar;
			}
		}
		goto loop;

	case OIND:
		t = typ(TIND, t);
		t->garb = n->garb;
		n = n->left;
		goto loop;

	case OFUNC:
		t = typ(TFUNC, t);
		t->down = fnproto(n);
		n = n->left;
		goto loop;

	case OBIT:
		n1 = n->right;
		complex(n1);
		lastfield = -1;
		if(n1->op == OCONST)
			lastfield = n1->vconst;
		if(lastfield < 0) {
			diag(n, "field width must be non-negative constant");
			lastfield = 1;
		}
		if(lastfield == 0) {
			lastbit = 0;
			firstbit = 1;
			if(n->left != Z) {
				diag(n, "zero width named field");
				lastfield = 1;
			}
		}
		if(!typei[t->etype]) {
			diag(n, "field type must be int-like");
			t = types[TINT];
			lastfield = 1;
		}
		if(lastfield > tfield->width*8) {
			diag(n, "field width larger than field unit");
			lastfield = 1;
		}
		lastbit += lastfield;
		if(lastbit > tfield->width*8) {
			lastbit = lastfield;
			firstbit = 1;
		}
		n = n->left;
		goto loop;

	case ONAME:
		if(f == NODECL)
			break;
		s = n->sym;
		(*f)(c, t, s);
		if(s->class == CLOCAL)
			s = mkstatic(s);
		firstbit = 0;
		n->sym = s;
		n->type = s->type;
		n->xoffset = s->offset;
		n->class = s->class;
		n->etype = TVOID;
		if(n->type != T)
			n->etype = n->type->etype;
		if(debug['d'])
			dbgdecl(s);
		acidvar(s);
		s->varlineno = lineno;
		break;
	}
	lastdcl = t;
	return n;
}

/*
 * a node of its own for a hidden variable: complex() writes on them
 */
static Node*
vlacopy(Node *v)
{
	Node *n;

	n = new(ONAME, Z, Z);
	*n = *v;
	return n;
}

/*
 * a hidden auto of type t, to be set to e where the declaration stands
 */
static Node*
vlaauto(Type *t, Node *e, char *pfx)
{
	Node *n, *a;
	Sym *s;

	snprint(symb, NSYMB, "%s%ld", pfx, vlaseq++);
	s = lookup();
	adecl(CAUTO, t, s);
	s->aused = 1;
	n = new(ONAME, Z, Z);
	n->sym = s;
	n->type = t;
	n->etype = t->etype;
	n->xoffset = s->offset;
	n->class = CAUTO;
	a = new(OAS, vlacopy(n), e);
	vlapend = vlapend == Z? a: new(OCOMMA, vlapend, a);
	return n;
}

/*
 * alloca(e): stack, if this compiler can, or else libap's function.
 * The function that contains it must be known for one before its code is
 * generated, so this is for the grammar to call.
 */
Node*
allocanode(Node *e)
{
	Node *n;
	Sym *s;
	Type *t;

	if(gdynstk != nil) {
		dynstack = 1;
		/* here, not in tcom(): that must not see the size twice */
		e = new(OCAST, e, Z);
		e->type = types[TIND]->width == 8? types[TUVLONG]: types[TULONG];
		return new(OALLOCA, e, Z);
	}
	s = slookup("alloca");
	t = s->type;
	if(t == T || t->etype != TFUNC) {
		t = typ(TFUNC, typ(TIND, types[TVOID]));
		t->down = types[TIND]->width == 8? types[TUVLONG]: types[TULONG];
	}
	n = new(ONAME, Z, Z);
	n->sym = s;
	n->type = t;
	n->etype = TFUNC;
	n->class = CEXTERN;
	return new(OFUNC, n, e);
}

/*
 * what declaring VLAs has to do at run time, before n
 */
Node*
vlainit(Node *n)
{
	Node *p;

	p = vlapend;
	vlapend = Z;
	if(p == Z)
		return n;
	if(n == Z)
		return p;
	return new(OLIST, p, n);
}

Sym*
mkstatic(Sym *s)
{
	Sym *s1;

	if(s->class != CLOCAL)
		return s;
	snprint(symb, NSYMB, "%s$%d", s->name, s->block);
	s1 = lookup();
	if(s1->class != CSTATIC) {
		s1->type = s->type;
		s1->offset = s->offset;
		s1->block = s->block;
		s1->class = CSTATIC;
	}
	return s1;
}

/*
 * make a copy of a typedef
 * the problem is to split out incomplete
 * arrays so that it is in the variable
 * rather than the typedef.
 */
Type*
tcopy(Type *t)
{
	Type *tl, *tx;
	int et;

	if(t == T)
		return t;
	et = t->etype;
	if(typesu[et])
		return t;
	tl = tcopy(t->link);
	if(tl != t->link ||
	  (et == TARRAY && t->width == 0)) {
		tx = copytyp(t);
		tx->link = tl;
		return tx;
	}
	return t;
}

Node*
doinit(Sym *s, Type *t, long o, Node *a)
{
	Node *n;

	if(t == T)
		return Z;
	if(s->class == CEXTERN) {
		s->class = CGLOBL;
		if(debug['d'])
			dbgdecl(s);
	}
	if(debug['i']) {
		print("t = %T; o = %ld; n = %s\n", t, o, s->name);
		prtree(a, "doinit value");
	}


	n = initlist;
	if(a->op == OINIT)
		a = a->left;
	initlist = a;

	a = init1(s, t, o, 0);
	if(initlist != Z)
		diag(initlist, "more initializers than structure: %s",
			s->name);
	initlist = n;

	return a;
}

/*
 * get next major operator,
 * dont advance initlist.
 */
Node*
peekinit(void)
{
	Node *a;

	a = initlist;

loop:
	if(a == Z)
		return a;
	if(a->op == OLIST) {
		a = a->left;
		goto loop;
	}
	return a;
}

/*
 * consume and return next element on
 * initlist. expand strings.
 */
Node*
nextinit(void)
{
	Node *a, *b, *n;

	a = initlist;
	n = Z;

	if(a == Z)
		return a;
	if(a->op == OLIST) {
		n = a->right;
		a = a->left;
	}
	if(a->op == OUSED) {
		a = a->left;
		b = new(OCONST, Z, Z);
		b->type = a->type->link;
		if(a->op == OSTRING) {
			b->vconst = convvtox(*a->cstring, TCHAR);
			a->cstring++;
		}
		if(a->op == OLSTRING) {
			b->vconst = convvtox(*a->rstring, TRUNE);
			a->rstring++;
		}
		a->type->width -= b->type->width;
		if(a->type->width <= 0)
			initlist = n;
		return b;
	}
	initlist = n;
	return a;
}

int
isstruct(Node *a, Type *t)
{
	Node *n;

	switch(a->op) {
	case ODOTDOT:
		n = a->left;
		if(n && n->type && sametype(n->type, t))
			return 1;
	case OSTRING:
	case OLSTRING:
	case OCONST:
	case OINIT:
	case OELEM:
	case OARRAY:
		return 0;
	}

	n = new(ODOTDOT, Z, Z);
	*n = *a;

	/*
	 * ODOTDOT is a flag for tcom
	 * a second tcom will not be performed
	 */
	a->op = ODOTDOT;
	a->left = n;
	a->right = Z;

	if(tcom(n))
		return 0;

	if(sametype(n->type, t))
		return 1;
	return 0;
}

/*
 * EMIT A BIT-FIELD GROUP'S STATIC INITIALISER BYTE BY BYTE, over the
 * bytes the GROUP occupies rather than the bytes its CONTAINER does.
 *
 * WHAT THIS IS FOR.  `init1' accumulates a group's constants into one
 * value shifted by each field's `shift', and the old code handed that
 * to `gextern' as a single DATA of `bitaggt->width' -- `tfield's
 * width, four bytes, at the container's offset.  **A container is not
 * the group**: with the head of a container shared (`sualign's
 * conforming arm) the three bytes before the group belong to ordinary
 * members, and with the tail shared the bytes after it do.  A DATA
 * four bytes wide at the container therefore writes over them, and
 * `6l' answers `multiple initialization' -- not a false alarm, since
 * the same four bytes really were written twice.
 *
 * GNU make's `struct function_table_entry' is what found it: a union,
 * a `const char *', `len', `minimum_args' and `maximum_args' as three
 * `unsigned char', then `expand_args:1, alloc_fn:1, adds_command:1'.
 * The ordinary members end at byte 19, so the group's container is the
 * aligned unit at 16 and its one live byte is 19 -- and the link
 * reported exactly `DATA function_table_init<8>+16(SB)/4,$16777216'
 * for every one of eighty-odd entries, 0x01000000 being `expand_args'
 * at shift 24.
 *
 * **THE TAIL RULE HAD THE SAME LATENT DEFECT**, which is worth saying
 * rather than filing this as the head rule's cost:
 * `struct{unsigned a:1; char c;} x = {1, 'z'};' puts `c' at byte 1,
 * inside the same container, so a four-byte DATA at 0 would have
 * clobbered it.  Nothing in the tree had statically initialised that
 * shape, so it never fired.  *A bug that needs two features at once to
 * become reachable is still one bug, and this is the fix for both.*
 *
 * BYTE BY BYTE RATHER THAN ONE NARROWER DATA, and the linker decides
 * that: `6l/asm.c's `datblk' switches on `p->from.scale' with
 * **`case 1, 2, 4, 8` and a `diag("bad nuxi")` default**, so a group
 * spanning three bytes -- 24 bits, or 17 starting at a byte boundary
 * -- has no width to ask for.  One-byte records always exist, need no
 * per-architecture width table across the eleven linkers, and cost at
 * most four DATA lines per statically-initialised group.
 *
 * Zero bytes are skipped because a DATA-less byte is already zero;
 * `init1' relies on that for whole zero initialisers two hundred lines
 * above, so it is this file's own invariant rather than an assumption.
 *
 * `first' and `end' are BIT positions within the struct, and `ct' is
 * the group's first field -- its `offset' is the container, which is
 * what the accumulated value's shifts are relative to.
 */
static void
gbitagg(Sym *s, Node *a, long o, Type *ct, long first, long end)
{
	vlong v;
	long b, b0, b1;

	if(a == Z || ct == T)
		return;
	v = a->vconst;
	b0 = first/8;
	b1 = (end + 7)/8;
	for(b = b0; b < b1; b++) {
		a->vconst = (v >> ((b - ct->offset)*8)) & 0xffLL;
		if(a->vconst != 0)
			gextern(s, a, o + b, 1);
	}
	a->vconst = v;
}

Node*
init1(Sym *s, Type *t, long o, int exflag)
{
	Node *a, *l, *r, *pre, nod;
	Type *t1;
	long e, w, so, mw, bitfirst, bitend;
	static Node *bitagg;
	static Type *bitaggt;

	a = peekinit();
	if(a == Z)
		return Z;

	if(debug['i']) {
		print("t = %T; o = %ld; n = %s\n", t, o, s->name);
		prtree(a, "init1 value");
	}

	if(exflag && a->op == OINIT)
		return doinit(s, t, o, nextinit());

	switch(t->etype) {
	default:
		diag(Z, "unknown type in initialization: %T to: %s", t, s->name);
		return Z;

	case TCHAR:
	case TUCHAR:
	case TINT:
	case TUINT:
	case TSHORT:
	case TUSHORT:
	case TLONG:
	case TULONG:
	case TVLONG:
	case TUVLONG:
	case TFLOAT:
	case TDOUBLE:
	case TCFLOAT:
	case TCDOUBLE:
	case TIND:
	single:
		if(a->op == OARRAY || a->op == OELEM)
			return Z;

		a = nextinit();
		if(a == Z)
			return Z;

		if(s->class == CAUTO) {
			l = new(ONAME, Z, Z);
			l->sym = s;
			l->type = t;
			l->etype = TVOID;
			if(s->type)
				l->etype = s->type->etype;
			l->xoffset = s->offset + o;
			l->class = s->class;
			if(t->nbits) {
				l = new(OBIT, l, Z);
				l->type = t;
			}

			l = new(OASI, l, a);
			return l;
		}

		if(iscmplx(t->etype)) {
			double c[2];
			int i;

			if(!cplxconst(a, &c[0], &c[1])) {
				diag(a, "initializer is not a constant: %s", s->name);
				return Z;
			}
			t1 = cplxbase(t->etype);
			for(i = 0; i < 2; i++) {
				if(c[i] == 0 && !fpnegzero(c[i]))
					continue;
				l = new(OCONST, Z, Z);
				l->type = t1;
				l->fconst = c[i];
				gextern(s, l, o + i*t1->width, t1->width);
			}
			return Z;
		}

		complex(a);
		if(a->type == T)
			return Z;

		if(a->op == OCONST) {
			if(vconst(a) && t->etype == TIND && a->type && a->type->etype != TIND){
				diag(a, "initialize pointer to an integer: %s", s->name);
				return Z;
			}
			if(!sametype(a->type, t)) {
				/* hoop jumping to save malloc */
				if(nodcast == Z)
					nodcast = new(OCAST, Z, Z);
				nod = *nodcast;
				nod.left = a;
				nod.type = t;
				nod.lineno = a->lineno;
				complex(&nod);
				if(nod.type)
					*a = nod;
			}
			if(a->op != OCONST) {
				diag(a, "initializer is not a constant: %s",
					s->name);
				return Z;
			}
			/*
			 * A zero initialiser needs no DATA record: the
			 * object goes in BSS, which is already zero. That
			 * is the fifth place the sign of zero was lost --
			 * -0.0 is not all-zero bits, and vconst() answers 0
			 * for it because it truncates to an int. Emit it.
			 */
			if(vconst(a) == 0
			&& !(typefd[a->type->etype] && fpnegzero(a->fconst)))
				return Z;

			if(t->nbits) {
				if(bitagg == Z)
					bitagg = a;
				a->vconst = (a->vconst & ((1ULL<<t->nbits) - 1)) << t->shift;
				a->vconst = bitagg->vconst = a->vconst | bitagg->vconst;
				return Z;
			}

			goto gext;
		}
		if(t->nbits) {
			diag(a, "initializer is not a constant: %s", s->name);
			return Z;
		}
		if(t->etype == TIND) {
			if(a->op == OCAST)
				warn(a, "CAST in initialization ignored");
			if(!sametype(t, a->type)) {
				/*
				 * Same relaxation as stcompat's: a pointer
				 * differing only in the signedness of what
				 * it points at is -Wpointer-sign, a warning
				 * everywhere else, and it reaches static
				 * initializers too. LibreSSL's
				 * apps/openssl/s_client.c has
				 *
				 *   unsigned int off;
				 *   ...
				 *   .opt.value = &cfg.off,
				 *
				 * against the union's "int *value".
				 */
				if(!ptrsignonly(t, a->type))
					diag(a, "initialization of incompatible pointers: %s\n%T and %T",
						s->name, t, a->type);
				else
					warn(a, "pointer signedness: %s\n%T and %T",
						s->name, t, a->type);
			}
		}

		while(a->op == OCAST)
			a = a->left;

		switch(a->op) {
		case OADDR:
			if(t->etype != TIND)
				warn(a, "initialize pointer to an integer: %s", s->name);
			a = a->left;
			break;
		case OADD:
			/*
			 * Constants will be folded before this point, which just leaves offsets
			 * from names.
			 */
			l = a->left;
			r = a->right;
			if(l->op == OADDR && r->op == OCONST || r->op == OADDR && l->op == OCONST)
				break;
		default:
			diag(a, "initializer is not a constant: %s", s->name);
			return Z;
		}

	gext:
		gextern(s, a, o, t->width);

		return Z;

	case TARRAY:
		w = t->link->width;
		if(a->op == OSTRING || a->op == OLSTRING)
		if(typei[t->link->etype]) {
			/*
			 * get rid of null if sizes match exactly
			 */
			a = nextinit();
			mw = t->width/w;
			so = a->type->width/a->type->link->width;
			if(mw && so > mw) {
				if(so != mw+1)
					diag(a, "string initialization larger than array");
				a->type->width -= a->type->link->width;
			}

			/*
			 * arrange strings to be expanded
			 * inside OINIT braces.
			 */
			a = new(OUSED, a, Z);
			return doinit(s, t, o, a);
		}

		mw = -w;
		l = Z;
		for(e=0;;) {
			/*
			 * peek ahead for element initializer
			 */
			a = peekinit();
			if(a == Z)
				break;
			Node *ap = a;
			Node *parent = Z;
			while(ap->left != Z && (ap->op == OELEM || ap->op == OARRAY)){
				parent = ap;
				ap = ap->left;
			}
			if(ap->op == OELEM && t->link->etype != TSTRUCT)
				break;
			if(ap->op == OARRAY) {
				if(e && exflag)
					break;
				r = ap->right;
				if(parent != Z)
					parent->left = Z;
				else
					nextinit();
				complex(r);
				if(r->op != OCONST) {
					diag(r, "initializer subscript must be constant");
					return Z;
				}
				e = r->vconst;
				if(t->width != 0)
					if(e < 0 || e*w >= t->width) {
						diag(a, "initialization index out of range: %ld", e);
						continue;
					}
			}

			so = e*w;
			if(so > mw)
				mw = so;
			if(t->width != 0)
				if(mw >= t->width)
					break;
			/*
			 * If the element type cannot use this designator, the
			 * designator belongs to an enclosing aggregate: stop,
			 * and let the caller re-dispatch it. init1 signals that
			 * by consuming nothing.
			 *
			 * Without this, a flat designator list that walks back
			 * out of an array, as in
			 *
			 *   { .file[0].desc = a, .file[1].desc = b }
			 *
			 * kept handing .file[1] to the element type, which does
			 * not have a member called file.
			 */
			pre = peekinit();
			r = init1(s, t->link, o+so, 1);
			l = newlist(l, r);
			if(pre != Z && peekinit() == pre)
			if(pre->op == OELEM || pre->op == OARRAY)
				break;
			e++;
		}
		if(t->width == 0)
			t->width = mw+w;
		return l;

	case TUNION:
	case TSTRUCT:
		/*
		 * peek ahead to find type of rhs.
		 * if its a structure, then treat
		 * this element as a variable
		 * rather than an aggregate.
		 */
		if(isstruct(a, t))
			goto single;

		if(t->width <= 0) {
			diag(Z, "incomplete structure: %s", s->name);
			return Z;
		}
		l = Z;
		bitfirst = 0;
		bitend = -1;

	again:
		for(t1 = t->link; t1 != T; t1 = t1->down) {
			Node *ap = a;
			Node *parent = Z;
			while(ap->left != Z && (ap->op == OELEM || ap->op == OARRAY)){
				parent = ap;
				ap = ap->left;
			}
			if(ap->op == OARRAY && t1->etype != TARRAY)
				break;
			if(ap->op == OELEM) {
				if(t1->sym != ap->sym)
					continue;
				if(parent != Z)
					parent->left = Z;
				else
					nextinit();
			}
			if(t1->nbits) {
				long fb;

				/*
				 * A NEW GROUP IS A GAP IN THE BITS, not a
				 * change of container offset, which is what
				 * this tested before.  Within a group `cc.y's
				 * `lastbit' makes the fields contiguous; a
				 * group boundary always leaves a gap -- either
				 * an ordinary member between them or an
				 * overflow into the next unit.  **And with the
				 * container's head shared the old test is
				 * wrong rather than merely indirect**: in
				 * `struct{unsigned a:1; char c; unsigned b:1;}'
				 * both groups round DOWN to the container at 0,
				 * so comparing offsets would merge them and
				 * emit `c's byte from the bit-field value.
				 */
				fb = t1->offset*8 + t1->shift;
				if(bitend != fb || !bitagg) {
					if(a->op == OELEM && bitend != -1)
						diag(a, "named bitfield static initializers not supported %F", a);
					gbitagg(s, bitagg, o, bitaggt, bitfirst, bitend);
					bitagg = Z;
					bitaggt = t1;
					bitfirst = fb;
				}
				bitend = fb + t1->nbits;
			}
			r = init1(s, t1, o+t1->offset, 1);
			l = newlist(l, r);
			a = peekinit();
			if(a == Z)
				break;
			if(a->op == OELEM || a->op == OARRAY) {
				/*
				 * A designator is interpreted relative to
				 * the object of the enclosing brace list
				 * (C99 6.7.8p17). If we were entered
				 * implicitly -- exflag -- we are not that
				 * list, so this designator is not ours even
				 * if we happen to have a member of that
				 * name. Stop, consuming nothing, and let the
				 * level that owns the braces match it.
				 *
				 * Restarting here instead is what made
				 * LibreSSL's ciphers.c fail:
				 *
				 *   .type = OPTION_VALUE,
				 *   .opt.value = &cfg.version,
				 *   .value = TLS1_2_VERSION,
				 *
				 * ".opt.value" enters the union to reach its
				 * "int *value", and ".value" then matched
				 * that same pointer a second time rather
				 * than the "const int value" beside the
				 * union in the struct:
				 *
				 *   ciphers.c:55 initialize pointer to an
				 *     integer: ciphers_options
				 *
				 * The union is incidental. Two members of
				 * the same name at different depths are
				 * enough -- see designated-init-test.c.
				 */
				if(exflag)
					break;
				goto again;
			}
		}
		/*
		 * A designator naming no member of this struct is an error
		 * only at a level that has its own braces: exflag is 0 for
		 * the outermost aggregate and for anything reached through
		 * doinit, which is the brace case.
		 *
		 * When exflag is set we were entered implicitly, without
		 * braces of our own, so a designator we cannot use is one
		 * that belongs to an enclosing aggregate. Return, consuming
		 * nothing, and let that level match it -- the array case
		 * above watches for exactly this. A designator that matches
		 * nothing anywhere still reaches the outermost level, where
		 * exflag is 0 and it is reported.
		 */
		if(a && (a->op == OELEM || a->op == OARRAY) && !exflag)
			diag(a, "structure element not found %F", a);
		if(bitend != -1) {
			gbitagg(s, bitagg, o, bitaggt, bitfirst, bitend);
			bitagg = Z;
		}
		return l;
	}
}

Node*
newlist(Node *l, Node *r)
{
	if(r == Z)
		return l;
	if(l == Z)
		return r;
	return new(OLIST, l, r);
}

/*
 * The alignment one member imposes on the struct containing it.
 *
 * `align(1, t, Ael1)' rounds 1 up to the next multiple of that
 * member's alignment, which IS that alignment -- the same identity
 * `__alignof__' already uses at com.c:907, rather than a second
 * expression of the same fact that could drift from it.
 *
 * It follows packflg for free: inside `#pragma pack on' every member
 * aligns to 1, so the struct's own alignment comes out 1 and its tail
 * padding with it, which is what packing means.
 */
static int
memberalign(Type *l)
{
	int a;

	if(l->nbits)
		a = align(1, tfield, Ael1);
	else
		a = align(1, l, Ael1);
	if(l->alignas_req > a)
		a = l->alignas_req;
	if(a < 1)
		a = 1;
	return a;
}

void
sualign(Type *t)
{
	Type *l;
	long o, w, nw, bw, gbit, fbit;
	int a, ma;

	/*
	 * `ma' EXISTS BECAUSE `o' IS CARRIED ACROSS ITERATIONS.
	 *
	 * In the TSTRUCT loop `o' holds the offset of the CURRENT
	 * BIT-FIELD UNIT: the first field of a group (`l->shift <= 0')
	 * sets it, and every later field of the same group reads it
	 * back. The max-member-alignment loop added for -J first wrote
	 * its result into `o' as well, which destroyed that offset --
	 * so the second and later fields of every bit-field group were
	 * placed at the ALIGNMENT of the previous member rather than at
	 * the unit's offset, landing on top of an earlier member.
	 *
	 * It cost a link failure three commits later, and it was NOT
	 * gated on `conformalign': the line runs on every compile, so
	 * it broke plain builds too. GNU make's `struct command_switch'
	 * is the one that named it -- `int c; enum type; void *; then
	 * env:1, toenv:1, no_makefile:1, specified:1' -- where the
	 * three later bits moved to offset 4, on top of `type', and
	 * `6l' answered `multiple initialization' for every entry whose
	 * two writes to those four bytes were both non-zero.
	 *
	 * *A variable reused for a second purpose in the same loop is a
	 * variable with one purpose too many*, and the compiler cannot
	 * warn: both uses are a `long' holding a small number.
	 *
	 * `gbit' IS CARRIED THE SAME WAY and for the same reason -- it
	 * is where bit 0 of the current group landed, in absolute bits
	 * -- so it is subject to exactly the hazard above.  Nothing but
	 * the conforming bit-field arm may write it.
	 */
	o = 0;
	gbit = 0;
	switch(t->etype) {

	case TSTRUCT:
		t->offset = 0;
		w = 0;
		bw = 0;
		a = 1;
		for(l = t->link; l != T; l = l->down) {
			if(l->nbits && conformalign) {
				/*
				 * CONFORMING, THE SECOND RULE: a bit-field
				 * group that FOLLOWS an ordinary member starts
				 * at the next available BIT, and its container
				 * is the `tfield'-aligned unit CONTAINING that
				 * bit -- rounded DOWN, not up.
				 *
				 * The FIRST rule, which landed earlier and is
				 * folded into this same arm below, shares a
				 * container's unused TAIL with the member that
				 * comes after. This shares its unused HEAD with
				 * the member that came before, which is the
				 * other half of the same gcc/SysV rule and the
				 * one `-J' left behind: `w = round(w,
				 * tfield->width)' at group start closed the
				 * head unconditionally, so `struct{char c;
				 * unsigned a:1; char d;}' was `d@5 size 8'
				 * where gcc says `d@2 size 4'.
				 *
				 * `gbit' IS THE WHOLE MECHANISM, and it exists
				 * because `l->shift' is not absolute.  `cc.y's
				 * OBIT arm counts `lastbit' from the GROUP's
				 * start, so a field's `shift' is its bit offset
				 * within the group, measured as though the
				 * group began on a container boundary.  `gbit'
				 * records where bit 0 of the group really went,
				 * in absolute bits from the struct's start, and
				 * `fbit = gbit + l->shift' is where this field
				 * really goes.  *The grammar's own numbers are
				 * relative and only this function knows the
				 * base*, which is why the fix cannot be a
				 * smaller change in cc.y.
				 *
				 * AND THE CROSSING TEST HAS TO BE REDONE HERE,
				 * which is the part reading the grammar does
				 * not give you.  `cc.y' already splits a group
				 * whose bits pass `tfield->width*8' -- but it
				 * tests against a container starting at bit 0
				 * of the group, and with the head shared the
				 * first container has fewer bits left than
				 * that.  So a field the grammar thought fitted
				 * may not: `struct{char c[3]; unsigned a:16;}'
				 * is one group of one field to the grammar, and
				 * bits 24..39 cross the 32-bit boundary.  C and
				 * the SysV ABI both say such a field begins at
				 * the next unit boundary, so `o' is bumped and
				 * `gbit' carried with it -- the carry being for
				 * the LATER fields of the same group, since the
				 * ones already placed are already right.
				 *
				 * gcc: that struct is size 8 with the field at
				 * bits 32..47, and `straddle'/`straddle2' in
				 * `sys/lib/tests/sualign-model.py' measure both
				 * shapes against it.
				 *
				 * ---------------------------------------------
				 * AND THE TAIL IS SHARED HERE TOO -- this arm
				 * is both rules, which is why `-9' is the only
				 * way back to either.  `w' advances to the
				 * group's last USED byte rather than past its
				 * container, so the next ordinary member may
				 * sit in what is left of it at its own
				 * alignment.
				 *
				 * `nw > w' RATHER THAN A BARE ASSIGNMENT, and
				 * the honest account is that it CANNOT FIRE
				 * TODAY.  I wrote first that kencc does not
				 * restart the container when an ordinary member
				 * comes BETWEEN two bit fields, so `nw' for the
				 * second could be below `w' and a bare
				 * assignment would move `w' BACKWARDS, putting
				 * a later member on top of an earlier one.
				 * **The GRAMMAR says otherwise**: `cc.y's
				 * `edecor: xdecor' arm does `lastbit = 0;
				 * firstbit = 1;' for every ordinary declarator,
				 * so `b' in `struct{unsigned a:1; char x;
				 * unsigned b:1; char y;}' starts a fresh group
				 * and `nw' only ever grows.
				 *
				 * *It stays because the invariant it protects
				 * -- `w' never retreats -- is not local to this
				 * function*: it holds only as long as that
				 * grammar action does, which is two files away,
				 * and one comparison is a cheaper guard than a
				 * rule nobody re-checks.  Marked as defensive
				 * rather than left to read as load-bearing,
				 * which is the almost-true-claim trap this tree
				 * has already paid for once.
				 */
				if(l->shift <= 0) {
					l->shift = -l->shift;
					gbit = w*8 - l->shift;
				}
				fbit = gbit + l->shift;
				/*
				 * round DOWN by division rather than by a
				 * mask: `round()' next door uses `%' for the
				 * same reason, and nothing here needs
				 * `tfield->width' to be a power of two.
				 */
				o = (fbit/8) / tfield->width * tfield->width;
				if(fbit + l->nbits > (o + tfield->width)*8) {
					o = round((fbit + 7)/8, tfield->width);
					gbit += o*8 - fbit;
					fbit = o*8;
				}
				l->offset = o;
				l->shift = fbit - o*8;
				if(o + tfield->width > bw)
					bw = o + tfield->width;
				nw = (fbit + l->nbits + 7)/8;
				if(nw > w)
					w = nw;
			} else if(l->nbits) {
				/*
				 * THE 9front RULE, kept for `pcc -9' and for
				 * native `6c': a group reserves the whole
				 * `tfield' unit, closed at both ends.  That is
				 * MSVC's allocation, and `6c' must keep it
				 * because `cmd2/vts' and `vtwin' link the
				 * host's own `libc.a'.
				 */
				if(l->shift <= 0) {
					l->shift = -l->shift;
					w = round(w, tfield->width);
					o = w;
					w += tfield->width;
				}
				l->offset = o;
			} else {
				if(l->width < 0 ||
				   l->width == 0 && l->down != T)
					if(l->sym)
						diag(Z, "incomplete structure element: %s",
							l->sym->name);
					else
						diag(Z, "incomplete structure element");
				w = align(w, l, Ael1);
				if(l->alignas_req > 0)
					w = round(w, l->alignas_req);
				l->offset = w;
				w = align(w, l, Ael2);
			}
			ma = memberalign(l);
			if(ma > a)
				a = ma;
		}
		/*
		 * AND THE STRUCT MUST STILL COVER THE LAST BIT-FIELD
		 * CONTAINER, which only the sharing rule can break.
		 *
		 * `sub.c's `makedot' types a bit-field reference as
		 * `tfield' itself, so EVERY read and write of one is a
		 * whole `tfield->width' access at `o' -- and with the
		 * tail now shared, `w' can stop at `o+1'.
		 *
		 * **UNDER `#pragma pack on' THAT IS A THREE-BYTE
		 * OVER-ACCESS PAST THE END OF THE OBJECT**, and a write
		 * at that, since setting a bit field is a
		 * read-modify-write of the container. The old rule could
		 * not produce it: it reserved the whole unit, so the
		 * size always covered it.
		 *
		 * *It costs nothing anywhere else, and the arithmetic
		 * rather than a measurement is what says so*: any struct
		 * holding a bit field has `talign >= tfield->width'
		 * (`memberalign' answers `align(1, tfield, Ael1)' for
		 * one), `o' is a multiple of that width, and `w >= o+1`,
		 * so `Asu2' already rounds to at least `o+width'. The
		 * line can only bite where `packflg' took `talign' to 1
		 * -- which is exactly where it is needed.
		 *
		 * AND WITH THE HEAD SHARED TOO, THAT SAME `makedot'
		 * ACCESS NOW COVERS THE MEMBER BEFORE THE GROUP.
		 * `struct{char c; unsigned a:1; char d;}' puts a's
		 * container at `o' = 0, so setting `a' is a 4-byte
		 * read-modify-write across `c' and `d' as well.  It stays
		 * in bounds (the guard above is what guarantees that) and
		 * it is correct single-threaded, since the RMW writes
		 * back what it read.  **What it is not is C11-clean**:
		 * 3.14 makes `c' and `d' separate memory locations from
		 * `a', so a concurrent write to either can be lost.
		 * *Recorded, not fixed* -- gcc had exactly this until C11
		 * forced it to narrow its accesses, and narrowing here is
		 * a change to `sub.c's `makedot' rather than to a layout
		 * rule.  Nothing in this tree has measured it.
		 */
		if(conformalign && bw > w)
			w = bw;
		t->talign = a;
		w = align(w, t, Asu2);
		t->width = w;
		acidtype(t);
		pickletype(t);
		return;

	case TUNION:
		t->offset = 0;
		w = 0;
		a = 1;
		for(l = t->link; l != T; l = l->down) {
			if(l->width <= 0)
				if(l->sym)
					diag(Z, "incomplete union element: %s",
						l->sym->name);
				else
					diag(Z, "incomplete union element");
			l->offset = 0;
			l->shift = 0;
			o = align(align(0, l, Ael1), l, Ael2);
			if(o > w)
				w = o;
			ma = memberalign(l);
			if(ma > a)
				a = ma;
		}
		t->talign = a;
		w = align(w, t, Asu2);
		t->width = w;
		acidtype(t);
		pickletype(t);
		return;

	default:
		diag(Z, "unknown type in sualign: %T", t);
		break;
	}
}

long
round(long v, int w)
{
	int r;

	if(w <= 0 || w > 8) {
		diag(Z, "rounding by %d", w);
		w = 1;
	}
	r = v%w;
	if(r)
		v += w-r;
	return v;
}

Type*
ofnproto(Node *n)
{
	Type *tl, *tr, *t;

	if(n == Z)
		return T;
	switch(n->op) {
	case OLIST:
		tl = ofnproto(n->left);
		tr = ofnproto(n->right);
		if(tl == T)
			return tr;
		tl->down = tr;
		return tl;

	case ONAME:
		t = copytyp(n->sym->type);
		t->down = T;
		return t;
	}
	return T;
}

#define	ANSIPROTO	1
#define	OLDPROTO	2

void
argmark(Node *n, int pass)
{
	Type *t;

	autoffset = align(0, thisfn->link, Aarg0);
	stkoff = 0;
	for(; n->left != Z; n = n->left) {
		if(n->op != OFUNC || n->left->op != ONAME)
			continue;
		walkparam(n->right, pass);
		if(pass != 0 && anyproto(n->right) == OLDPROTO) {
			t = typ(TFUNC, n->left->sym->type->link);
			t->down = typ(TOLD, T);
			t->down->down = ofnproto(n->right);
			tmerge(t, n->left->sym);
			n->left->sym->type = t;
		}
		break;
	}
	autoffset = 0;
	stkoff = 0;
}

void
walkparam(Node *n, int pass)
{
	Sym *s;
	Node *n1;

	if(n != Z && n->op == OPROTO && n->left == Z && n->type == types[TVOID])
		return;

loop:
	if(n == Z)
		return;
	switch(n->op) {
	default:
		diag(n, "argument not a name/prototype: %O", n->op);
		break;

	case OLIST:
		walkparam(n->left, pass);
		n = n->right;
		goto loop;

	case OPROTO:
		for(n1 = n; n1 != Z; n1=n1->left)
			if(n1->op == ONAME) {
				if(pass == 0) {
					s = n1->sym;
					push1(s);
					s->offset = -1;
					break;
				}
				dodecl(pdecl, CPARAM, n->type, n->left);
				break;
			}
		if(n1)
			break;
		if(pass == 0) {
			/*
			 * extension:
			 *	allow no name in argument declaration
			diag(Z, "no name in argument declaration");
			 */
			break;
		}
		dodecl(NODECL, CPARAM, n->type, n->left);
		pdecl(CPARAM, lastdcl, S);
		break;

	case ODOTDOT:
		break;
	
	case ONAME:
		s = n->sym;
		if(pass == 0) {
			push1(s);
			s->offset = -1;
			break;
		}
		if(s->offset != -1) {
			if(autoffset == 0) {
				firstarg = s;
				firstargtype = s->type;
			}
			autoffset = align(autoffset, s->type, Aarg1);
			s->offset = autoffset;
			autoffset = align(autoffset, s->type, Aarg2);
		} else
			dodecl(pdecl, CXXX, types[TINT], n);
		break;
	}
}

void
fndecls(int pass)
{
	static Sym *funcsym;
	Node *n;

	if(thisfnnode->etype != TFUNC)
		return;
	if(pass == 0){
		n = new(ONAME, Z, Z);
		n->type = typ(TARRAY, garbt(types[TCHAR], (Spec){0, BCONSTNT}));
		n->type->width = 0;
		n->sym = slookup("__func__");
		n->sym->type = n->type;
		funcsym = dodecl(adecl, CLOCAL, n->type, n)->sym;
	}else if(funcsym->aused){
		n = new(OSTRING, Z, Z);
		n->cstring = thisfnnode->sym->name;
		n->type = copytyp(funcsym->type);
		n->type->width = strlen(n->cstring)+1;
		n->etype = TARRAY;
		n->class = CSTATIC;
		doinit(funcsym, funcsym->type, 0L, n);
	}
}

void
markdcl(void)
{
	Decl *d;

	blockno++;
	d = push();
	d->val = DMARK;
	d->offset = autoffset;
	d->block = autobn;
	autobn = blockno;
}

Node*
revertdcl(void)
{
	Decl *d;
	Sym *s;
	Node *n, *n1;

	n = Z;
	for(;;) {
		d = dclstack;
		if(d == D) {
			diag(Z, "pop off dcl stack");
			break;
		}
		dclstack = d->link;
		s = d->sym;
		idecl(thisfnnode, d);
		switch(d->val) {
		case DMARK:
			autoffset = d->offset;
			autobn = d->block;
			return n;

		case DAUTO:
			if(debug['d'])
				print("revert1 \"%s\"\n", s->name);
			if(s->aused == 0) {
				nearln = s->varlineno;
				if(s->class == CAUTO)
					warn(Z, "auto declared and not used: %s", s->name);
				if(s->class == CPARAM)
					warn(Z, "param declared and not used: %s", s->name);
			}
			if(s->type && (s->type->garb & GVOLATILE)) {
				n1 = new(ONAME, Z, Z);
				n1->sym = s;
				n1->type = s->type;
				n1->etype = TVOID;
				if(n1->type != T)
					n1->etype = n1->type->etype;
				n1->xoffset = s->offset;
				n1->class = s->class;

				n1 = new(OADDR, n1, Z);
				n1 = new(OUSED, n1, Z);
				if(n == Z)
					n = n1;
				else
					n = new(OLIST, n1, n);
			}
			s->type = d->type;
			s->class = d->class;
			s->offset = d->offset;
			s->block = d->block;
			s->varlineno = d->varlineno;
			s->aused = d->aused;
			break;

		case DSUE:
			if(debug['d'])
				print("revert2 \"%s\"\n", s->name);
			s->suetag = d->type;
			s->sueblock = d->block;
			break;

		case DLABEL:
			if(debug['d'])
				print("revert3 \"%s\"\n", s->name);
			if(s->label && s->label->addable == 0)
				warn(s->label, "label declared and not used \"%s\"", s->name);
			s->label = Z;
			break;
		}
	}
	return n;
}

Type*
fnproto(Node *n)
{
	int r;

	r = anyproto(n->right);
	if(r == 0 || (r & OLDPROTO)) {
		if(r & ANSIPROTO)
			diag(n, "mixed ansi/old function declaration: %F", n->left);
		return T;
	}
	return fnproto1(n->right);
}

int
anyproto(Node *n)
{
	int r;

	r = 0;

loop:
	if(n == Z)
		return r;
	switch(n->op) {
	case OLIST:
		r |= anyproto(n->left);
		n = n->right;
		goto loop;

	case ODOTDOT:
	case OPROTO:
		return r | ANSIPROTO;
	}
	return r | OLDPROTO;
}

Type*
fnproto1(Node *n)
{
	Type *t;

	if(n == Z)
		return T;
	switch(n->op) {
	case OLIST:
		t = fnproto1(n->left);
		if(t != T)
			t->down = fnproto1(n->right);
		return t;

	case OPROTO:
		lastdcl = T;
		dodecl(NODECL, CXXX, n->type, n->left);
		t = typ(TXXX, T);
		if(lastdcl != T)
			*t = *paramconv(lastdcl, 1);
		return t;

	case ONAME:
		diag(n, "incomplete argument prototype");
		return typ(TINT, T);

	case ODOTDOT:
		return typ(TDOT, T);
	}
	diag(n, "unknown op in fnproto");
	return T;
}

void
dbgdecl(Sym *s)
{
	print("decl \"%s\": C=%s [B=%d:O=%ld] T=%T\n",
		s->name, cnames[s->class], s->block, s->offset, s->type);
}

Decl*
push(void)
{
	Decl *d;

	d = alloc(sizeof(*d));
	d->link = dclstack;
	dclstack = d;
	return d;
}

Decl*
push1(Sym *s)
{
	Decl *d;

	d = push();
	d->sym = s;
	d->val = DAUTO;
	d->type = s->type;
	d->class = s->class;
	d->offset = s->offset;
	d->block = s->block;
	d->varlineno = s->varlineno;
	d->aused = s->aused;
	return d;
}

int
sametype(Type *t1, Type *t2)
{

	if(t1 == t2)
		return 1;
	return rsametype(t1, t2, 5, 1);
}

int
rsametype(Type *t1, Type *t2, int n, int f)
{
	int et;

	n--;
	for(;;) {
		if(t1 == t2)
			return 1;
		if(t1 == T || t2 == T)
			return 0;
		if(n <= 0)
			return 1;
		et = t1->etype;
		if(et != t2->etype)
			return 0;
		if((t1->garb & GNORET) != (t2->garb & GNORET))
			return 0;
		if(et == TFUNC) {
			if(!rsametype(t1->link, t2->link, n, 0))
				return 0;
			t1 = t1->down;
			t2 = t2->down;
			while(t1 != T && t2 != T) {
				if(t1->etype == TOLD) {
					t1 = t1->down;
					continue;
				}
				if(t2->etype == TOLD) {
					t2 = t2->down;
					continue;
				}
				while(t1 != T || t2 != T) {
					if(!rsametype(t1, t2, n, 0))
						return 0;
					t1 = t1->down;
					t2 = t2->down;
				}
				break;
			}
			return 1;
		}
		if(et == TARRAY)
			if(t1->width != t2->width && t1->width != 0 && t2->width != 0)
				return 0;
		if(typesu[et]) {
			if(t1->link == T)
				snap(t1);
			if(t2->link == T)
				snap(t2);
			if(t1 != t2 && t1->link == T && t2->link == T){
				/* structs with missing or different tag names aren't considered equal */
				if(t1->tag == nil || t2->tag == nil ||
				   strcmp(t1->tag->name, t2->tag->name) != 0)
					return 0;
			}
			t1 = t1->link;
			t2 = t2->link;
			for(;;) {
				if(t1 == t2)
					return 1;
				if(!rsametype(t1, t2, n, 0))
					return 0;
				t1 = t1->down;
				t2 = t2->down;
			}
		}
		t1 = t1->link;
		t2 = t2->link;
		if((f || !debug['V']) && et == TIND) {
			if(t1 != T && t1->etype == TVOID)
				return 1;
			if(t2 != T && t2->etype == TVOID)
				return 1;
		}
	}
}

typedef struct Typetab Typetab;
struct Typetab{
	int m, n;
	Type **a;
};

static int
sigind(Type *t, Typetab *tt)
{
	Type **p, **e;

	/* linear search seems ok */
	e = tt->a+tt->n;
	for(p = tt->a; p < e; p++){
		if(sametype(*p, t))
			return p - tt->a;
	}
	if(tt->n == tt->m){
		tt->a = allocn(tt->a, tt->n*sizeof(Type*), 16*sizeof(Type*));
		tt->m += 16;
	}
	tt->a[tt->n++] = t;
	return -1;
}

static ulong
signat(Type *t, Typetab *tt)
{
	int i;
	Type *t1;
	long s;

	s = 0;
	for(; t; t=t->link) {
		s = s*thash1 + thash[t->etype];
		if(t->garb&GINCOMPLETE)
			return s;
		switch(t->etype) {
		default:
			return s;
		case TARRAY:
			s = s*thash2 + 0;	/* was t->width */
			break;
		case TFUNC:
			for(t1=t->down; t1; t1=t1->down)
				s = s*thash3 + signat(t1, tt);
			break;
		case TSTRUCT:
		case TUNION:
			if((i = sigind(t, tt)) >= 0){
				s = s*thash2 + i;
				return s;
			}
			for(t1=t->link; t1; t1=t1->down)
				s = s*thash3 + signat(t1, tt);
			return s;
		case TIND:
			break;
		}
	}
	return s;
}

ulong
signature(Type *t)
{
	static Typetab tt;

	tt.n = 0;	/* reset table */
	return signat(t, &tt);
}

ulong
sign(Sym *s)
{
	ulong v;
	Type *t;

	if(s->sig == SIGINTERN)
		return SIGNINTERN;
	if((t = s->type) == T)
		return 0;
	v = signature(t);
	if(v == 0)
		v = SIGNINTERN;
	return v;
}

void
snap(Type *t)
{
	if(typesu[t->etype])
	if(t->link == T && t->tag && t->tag->suetag) {
		t->link = t->tag->suetag->link;
		t->width = t->tag->suetag->width;
	}
}

Type*
dotag(Sym *s, int et, int bn)
{
	Decl *d;

	if(bn != 0 && bn != s->sueblock) {
		d = push();
		d->sym = s;
		d->val = DSUE;
		d->type = s->suetag;
		d->block = s->sueblock;
		s->suetag = T;
	}
	if(s->suetag == T) {
		s->suetag = typ(et, T);
		s->sueblock = autobn;
	}
	if(s->suetag->etype != et)
		diag(Z, "tag used for more than one type: %s",
			s->name);
	if(s->suetag->tag == S)
		s->suetag->tag = s;
	return s->suetag;
}

Node*
dcllabel(Sym *s, int f)
{
	Decl *d, d1;
	Node *n;

	n = s->label;
	if(n != Z) {
		if(f) {
			if(n->complex)
				diag(Z, "label reused: %s", s->name);
			n->complex = 1;	// declared
		} else
			n->addable = 1;	// used
		return n;
	}

	d = push();
	d->sym = s;
	d->val = DLABEL;
	dclstack = d->link;

	d1 = *firstdcl;
	*firstdcl = *d;
	*d = d1;

	firstdcl->link = d;
	firstdcl = d;

	n = new(OXXX, Z, Z);
	n->sym = s;
	n->complex = f;
	n->addable = !f;
	s->label = n;

	if(debug['d'])
		dbgdecl(s);
	return n;
}

Type*
paramconv(Type *t, int f)
{

	switch(t->etype) {
	case TARRAY:
		t = typ(TIND, t->link);
		t->width = types[TIND]->width;
		break;

	case TFUNC:
		t = typ(TIND, t);
		t->width = types[TIND]->width;
		break;

	case TFLOAT:
		if(!f)
			t = types[TDOUBLE];
		break;

	case TCHAR:
	case TSHORT:
		if(!f)
			t = types[TINT];
		break;

	case TUCHAR:
	case TUSHORT:
		if(!f)
			t = types[TUINT];
		break;
	}
	return t;
}

void
adecl(int c, Type *t, Sym *s)
{

	if(c == CSTATIC)
		c = CLOCAL;
	if(t->etype == TFUNC) {
		if(c == CXXX)
			c = CEXTERN;
		if(c == CLOCAL)
			c = CSTATIC;
		if(c == CAUTO || c == CEXREG)
			diag(Z, "function cannot be %s %s", cnames[c], s->name);
	}
	if(c == CXXX)
		c = CAUTO;
	if(s) {
		if(s->class == CSTATIC)
			if(c == CEXTERN || c == CGLOBL) {
				warn(Z, "just say static: %s", s->name);
				c = CSTATIC;
			}
		if(s->class == CAUTO || s->class == CPARAM || s->class == CLOCAL)
		if(s->block == autobn)
			diag(Z, "auto redeclaration of: %s", s->name);
		if(c != CPARAM)
			push1(s);
		s->block = autobn;
		s->offset = 0;
		s->type = t;
		s->class = c;
		s->aused = 0;
	}
	if(s != S && c == CLOCAL && alignasval > 0) {
		/* for the object that mkstatic() will make of it */
		snprint(symb, NSYMB, "%s$%d", s->name, s->block);
		lookup()->alignas_req = alignasval;
		if(alignasval > 8)
			warn(Z, "_Alignas(%d) of %s: aligned by 8", alignasval, s->name);
		alignasval = 0;
	}
	if(c == CAUTO && s != S && t->etype == TARRAY && t->vla && t->vlasizevar != Z) {
		/*
		 * the variable has no storage, it is *(pointer to array);
		 * see `name' in cc.y. typeof can give two of them one type.
		 */
		t = s->type = copytyp(t);
		t->vlaptr = vlaauto(typ(TIND, t),
			allocanode(vlacopy(t->vlasizevar)), ".vlap");
		return;
	}
	switch(c) {
	case CAUTO:
		autoffset = align(autoffset, t, Aaut3);
		/* _Alignas: round the end-of-allocation up so start is aligned.
		 * Variable starts at base-autoffset; base%req==0 → autoffset%req==0. */
		if(alignasval > 0) {
			autoffset = round(autoffset, alignasval);
			alignasval = 0;
		}
		stkoff = maxround(stkoff, autoffset);
		s->offset = -autoffset;
		break;

	case CPARAM:
		if(autoffset == 0) {
			firstarg = s;
			firstargtype = t;
		}
		autoffset = align(autoffset, t, Aarg1);
		if(s)
			s->offset = autoffset;
		autoffset = align(autoffset, t, Aarg2);
		alignasval = 0;	/* _Alignas on parameters is ignored */
		break;
	}
}

void
pdecl(int c, Type *t, Sym *s)
{
	if(s && s->offset != -1) {
		diag(Z, "not a parameter: %s", s->name);
		return;
	}
	t = paramconv(t, c==CPARAM);
	if(c == CXXX)
		c = CPARAM;
	if(c != CPARAM) {
		diag(Z, "parameter cannot have class: %s", s->name);
		c = CPARAM;
	}
	if(typesu[t->etype] && t->width <= 0)
		diag(Z, "incomplete structure: %s", t->tag->name);
	adecl(c, t, s);
}

void
xdecl(int c, Type *t, Sym *s)
{
	long o;

	o = 0;
	switch(c) {
	case CEXREG:
		o = exreg(t);
		if(o == 0)
			c = CEXTERN;
		if(s->class == CGLOBL)
			c = CGLOBL;
		break;

	case CEXTERN:
		if(s->class == CGLOBL)
			c = CGLOBL;
		break;

	case CXXX:
		c = CGLOBL;
		if(s->class == CEXTERN)
			s->class = CGLOBL;
		break;

	case CAUTO:
		diag(Z, "overspecified class: %s %s %s", s->name, cnames[c], cnames[s->class]);
		c = CEXTERN;
		break;

	case CTYPESTR:
		if(!typesuv[t->etype]) {
			diag(Z, "typestr must be struct/union: %s", s->name);
			break;
		}
		dclfunct(t, s);
		break;
	}

	if(s->class == CSTATIC)
		if(c == CEXTERN || c == CGLOBL) {
			warn(Z, "overspecified class: %s %s %s", s->name, cnames[c], cnames[s->class]);
			c = CSTATIC;
		}
	if(s->type != T)
		if(s->class != c || !sametype(t, s->type) || t->etype == TENUM) {
			/*
			 * Demote function redeclaration type mismatches to warnings.
			 * kencc's sametype() mismatches typedef chains vs direct types,
			 * so proto.h forward decls and .c definitions of the same function
			 * (both static and global) fail the check even when semantically
			 * identical. The definition's type wins via tmerge() below.
			 */
			if(t->etype == TFUNC &&
			   ((s->class == CSTATIC && c == CSTATIC) ||
			    (s->class == CGLOBL  && c == CGLOBL)))
				warn(Z, "redeclaration of: %s", s->name);
			else {
				diag(Z, "external redeclaration of: %s", s->name);
				Bprint(&diagbuf, "	%s %T %L\n", cnames[c], t, nearln);
				Bprint(&diagbuf, "	%s %T %L\n", cnames[s->class], s->type, s->varlineno);
			}
		}
	tmerge(t, s);
	s->type = t;
	s->class = c;
	s->block = 0;
	s->offset = o;
	/*
	 * _Alignas on a static or global object.  The linkers align by size
	 * (a long word from 8 bytes on), so gclean() rounds the size: globwidth().
	 */
	if(alignasval > 8)
		warn(Z, "_Alignas(%d) of %s: aligned by 8", alignasval, s->name);
	if(alignasval > s->alignas_req)
		s->alignas_req = alignasval;
	alignasval = 0;
}

long
globwidth(Sym *s)
{
	long w;

	w = s->type->width;
	if(s->alignas_req > 1)
		w = round(w, s->alignas_req > 8? 8: s->alignas_req);
	return w;
}

void
tmerge(Type *t1, Sym *s)
{
	Type *ta, *tb, *t2;

	t2 = s->type;
/*print("merge	%T; %T\n", t1, t2);/**/
	for(;;) {
		if(t1 == T || t2 == T || t1 == t2)
			break;
		if(t1->etype != t2->etype)
			break;
		switch(t1->etype) {
		case TFUNC:
			ta = t1->down;
			tb = t2->down;
			if(ta == T) {
				t1->down = tb;
				break;
			}
			if(tb == T)
				break;
			while(ta != T && tb != T) {
				if(ta == tb)
					break;
				/* ignore old-style flag */
				if(ta->etype == TOLD) {
					ta = ta->down;
					continue;
				}
				if(tb->etype == TOLD) {
					tb = tb->down;
					continue;
				}
				/* checking terminated by ... */
				if(ta->etype == TDOT && tb->etype == TDOT) {
					ta = T;
					tb = T;
					break;
				}
				if(!sametype(ta, tb))
					break;
				ta = ta->down;
				tb = tb->down;
			}
			if(ta != tb)
				diag(Z, "function inconsistently declared: %s", s->name);

			/* take new-style over old-style */
			ta = t1->down;
			tb = t2->down;
			if(ta != T && ta->etype == TOLD)
				if(tb != T && tb->etype != TOLD)
					t1->down = tb;
			break;

		case TARRAY:
			/* should we check array size change? */
			if(t2->width > t1->width)
				t1->width = t2->width;
			break;

		case TUNION:
		case TSTRUCT:
			return;
		}
		t1 = t1->link;
		t2 = t2->link;
	}
}

void
edecl(int c, Type *t, Sym *s)
{
	Type *t1;

	if(s == S) {
		if(!typesu[t->etype])
			diag(Z, "unnamed structure element must be struct/union");
		if(c != CXXX)
			diag(Z, "unnamed structure element cannot have class");
	} else
		if(c != CXXX)
			diag(Z, "structure element cannot have class: %s", s->name);
	t1 = t;
	t = copytyp(t1);
	t->sym = s;
	t->down = T;
	if(alignasval > 0) {
		t->alignas_req = alignasval;
		alignasval = 0;
	}
	if(lastfield) {
		t->shift = lastbit - lastfield;
		t->nbits = lastfield;
		if(firstbit)
			t->shift = -t->shift;
		if(typeu[t->etype])
			t->etype = tufield->etype;
		else
			t->etype = tfield->etype;
	}
	if(strf == T)
		strf = t;
	else
		strl->down = t;
	strl = t;
}

/*
 * this routine is very suspect.
 * ansi requires the enum type to
 * be represented as an 'int'
 * this means that 0x81234567
 * would be illegal. this routine
 * makes signed and unsigned go
 * to unsigned.
 */
Type*
maxtype(Type *t1, Type *t2)
{

	if(t1 == T)
		return t2;
	if(t2 == T)
		return t1;
	if(t1->etype > t2->etype)
		return t1;
	return t2;
}

void
doenum(Sym *s, Node *n)
{

	if(n) {
		complex(n);
		if(n->op != OCONST) {
			diag(n, "enum not a constant: %s", s->name);
			return;
		}
		en.cenum = n->type;
		/*
		 * An enumeration constant is an int when it fits one, whatever
		 * made it: enum { N = sizeof(x) } must not be an enum of 64
		 * bits, nor N unsigned (which on a 32-bit machine it was).
		 */
		if(conformalign)
		if(!typefd[en.cenum->etype])
		if(n->vconst == convvtox(n->vconst, TINT))
			en.cenum = types[TINT];
		en.tenum = maxtype(en.cenum, en.tenum);

		if(!typefd[en.cenum->etype])
			en.lastenum = n->vconst;
		else
			en.floatenum = n->fconst;
	}
	if(dclstack)
		push1(s);
	xdecl(CXXX, types[TENUM], s);

	if(en.cenum == T) {
		en.tenum = types[TINT];
		en.cenum = types[TINT];
		en.lastenum = 0;
	}
	s->tenum = en.cenum;

	if(!typefd[s->tenum->etype]) {
		s->vconst = convvtox(en.lastenum, s->tenum->etype);
		en.lastenum++;
	} else {
		s->fconst = en.floatenum;
		en.floatenum++;
	}

	if(debug['d'])
		dbgdecl(s);
	acidvar(s);
}

void
symadjust(Sym *s, Node *n, long del)
{

	switch(n->op) {
	default:
		if(n->left)
			symadjust(s, n->left, del);
		if(n->right)
			symadjust(s, n->right, del);
		return;

	case ONAME:
		if(n->sym == s)
			n->xoffset -= del;
		return;

	case OCONST:
	case OSTRING:
	case OLSTRING:
	case OINDREG:
	case OREGISTER:
		return;
	}
}

static int
covered1(long o, Node *n)
{
	if(n->op == OLIST)
		return covered1(o, n->left) || covered1(o, n->right);
	if(n->op == OASI)
		return covered1(o, n->left);
	if(n->op != ONAME)
		return 0;
	return o >= n->xoffset && o < n->xoffset+n->type->width;
}

static int
covered(long o, long w, Node *n)
{
	while(w > 0 && covered1(o, n)) {
		o++;
		w--;
	}
	return w == 0;
}

static Node*
initz(Node *q, Type *t, long o, Node *n)
{
	Node *p;

	if(covered(o, t->width, n))
		return n;

	p = new(ONAME, Z, Z);
	*p = *q;
	p->type = t;
	p->xoffset = o;

	q = new(OCONST, Z, Z);
	q->vconst = 0;
	q->type = t;

	return new(OLIST, new(OASI, p, q), n);
}

Node*
contig(Sym *s, Node *n, long v)
{
	Node *p, *r, *q, *m;
	long w;
	Type *zt;

	if(debug['i']) {
		print("contig v = %ld; s = %s\n", v, s->name);
		prtree(n, "doinit value");
	}

	if(n == Z)
		goto no;
	w = s->type->width;

	/*
	 * nightmare: an automatic array whose size
	 * increases when it is initialized
	 */
	if(v != w) {
		if(v != 0)
			diag(n, "automatic adjustable array: %s", s->name);
		v = s->offset;
		autoffset = align(autoffset, s->type, Aaut3);
		s->offset = -autoffset;
		stkoff = maxround(stkoff, autoffset);
		symadjust(s, n, v - s->offset);
	}
	if(n->op == OAS)
		diag(Z, "oops in contig");
	if(n->op == OASI)
		if(n->left->type)
		if(n->left->type->width == w)
			goto no;

	for(q=n; q->op != ONAME; q=q->left)
		;

	v = s->offset;

	/* unaligned front */
	while(w > 0 && (v % ewidth[TIND]) != 0) {
		zt = types[TCHAR];
		if(w >= ewidth[TLONG] && (v % ewidth[TLONG]) == 0)
			zt = types[TLONG];
		n = initz(q, zt, v, n);
		v += zt->width;
		w -= zt->width;
	}

	/* skip initialized words */
	while(w >= ewidth[TIND] && covered(v, ewidth[TIND], n)) {
		v += ewidth[TIND];
		w -= ewidth[TIND];
	}

	/* unaligned (or small) back */
	while(w > 0 && ((w % ewidth[TIND]) != 0 || w <= 16)) {
		zt = types[TCHAR];
		if(w >= ewidth[TLONG] && (w % ewidth[TLONG]) == 0)
			zt = types[TLONG];
		w -= zt->width;
		n = initz(q, zt, v + w, n);
	}

	if(w == 0)
		goto no;

/*
 * insert the following code, where long becomes vlong if pointers are fat
 *
	*(long**)&X = (long*)((char*)X + sizeof(X));
	do {
		*(long**)&X -= 1;
		**(long**)&X = 0;
	} while(*(long**)&X);
 */

	zt = ewidth[TIND] > ewidth[TLONG]? types[TVLONG]: types[TLONG];

	p = new(ONAME, Z, Z);
	*p = *q;
	p->type = typ(TIND, zt);
	p->xoffset = v;

	r = new(ONAME, Z, Z);
	*r = *p;
	r = new(OPOSTDEC, r, Z);

	q = new(ONAME, Z, Z);
	*q = *p;
	q = new(OIND, q, Z);

	m = new(OCONST, Z, Z);
	m->vconst = 0;
	m->type = zt;

	q = new(OAS, q, m);

	r = new(OLIST, r, q);

	q = new(ONAME, Z, Z);
	*q = *p;
	r = new(ODWHILE, q, r);

	q = new(ONAME, Z, Z);
	*q = *p;
	q->type = q->type->link;
	q->xoffset += w;
	q = new(OADDR, q, 0);

	q = new(OASI, p, q);
	r = new(OLIST, q, r);

	n = new(OLIST, r, n);

no:
	return n;
}
