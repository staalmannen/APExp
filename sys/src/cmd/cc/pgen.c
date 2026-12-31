#include "gc.h"
#include "dwtypes.h"

void
codgen(Node *n, Node *nn)
{
	Prog *sp;
	Node *n1, nod, nod1;
	long frame;

	cursafe = 0;
	curarg = 0;
	maxargsafe = 0;
	hasdoubled = 0;

	/*
	 * no point in giving invalid code to the backend.
	 */
	if(nerrors != 0)
		return;
	/*
	 * isolate name
	 */
	for(n1 = nn;; n1 = n1->left) {
		if(n1 == Z) {
			diag(nn, "cant find function name");
			return;
		}
		if(n1->op == ONAME)
			break;
	}
	nearln = nn->lineno;
	if(dynstack)
		(*gdynstk)(nil);
	frame = stkoff;
	gpseudo(ATEXT, n1->sym, nodconst(stkoff));
	sp = p;

	if(typecmplx[thisfn->link->etype]) {
		if(nodret == Z) {
			nodret = new(ONAME, Z, Z);
			nodret->sym = slookup(".ret");
			nodret->class = CPARAM;
			nodret->type = types[TIND];
			nodret->etype = TIND;
			nodret = new(OIND, nodret, Z);
		}
		n1 = nodret->left;
		if(n1->type == T || n1->type->link != thisfn->link) {
			n1->type = typ(TIND, thisfn->link);
			n1->etype = n1->type->etype;
			nodret = new(OIND, n1, Z);
			complex(nodret);
		}
	}

	/*
	 * isolate first argument
	 */
	if(REGARG >= 0) {	
		if(typecmplx[thisfn->link->etype]) {
			nod1 = *nodret->left;
			nodreg(&nod, &nod1, REGARG);
			gmove(&nod, &nod1);
		} else
		if(firstarg && typeword[firstargtype->etype]) {
			nod1 = znode;
			nod1.op = ONAME;
			nod1.sym = firstarg;
			nod1.type = firstargtype;
			nod1.class = CPARAM;
			nod1.xoffset = align(0, firstargtype, Aarg1);
			nod1.etype = firstargtype->etype;
			xcom(&nod1);
			nodreg(&nod, &nod1, REGARG);
			gmove(&nod, &nod1);
		}
	}

	canreach = 1;
	warnreach = 1;
	gen(n);
	if(canreach && thisfn->link->etype != TVOID){
		/*
		 * C99 §5.1.2.2.3: reaching the closing } of main() is
		 * equivalent to return 0.  Synthesise that silently.
		 * For all other non-void functions, warn (not error) —
		 * ported code frequently omits return on unreachable paths.
		 * Use -B to suppress even the warning.
		 */
		if(strcmp(n1->sym->name, "main") == 0 &&
		   thisfn->link->etype == TINT) {
			/* emit: return 0 */
			Node ret, zero;
			ret = znode;
			ret.op = ORETURN;
			ret.type = thisfn->link;
			zero = znode;
			zero.op = OCONST;
			zero.type = thisfn->link;
			zero.vconst = 0;
			ret.left = &zero;
			gen(&ret);
		} else {
			if(!debug['B'])
				warn(Z, "no return at end of function: %s",
				     n1->sym->name);
		}
	}
	noretval(3);
	gbranch(ORETURN);

	if(!debug['N'] || debug['R'] || debug['P'])
		regopt(sp);
	
	if(thechar=='6' || thechar=='7' || thechar=='j' || thechar=='9' || hasdoubled)	/* [sic] */
		maxargsafe = round(maxargsafe, 8);
	sp->to.offset += maxargsafe + stkoff - frame;	/* and tmpauto() */
	if(dynstack)
		(*gdynstk)(sp);
	dynstack = 0;
	dwtypes_emit_func(n1->sym);
	if(asmdone != nil)
		(*asmdone)();
}

/*
 * does this declare a VLA?  Its storage lasts to the end of the block; what
 * is done about that is to give it back in every turn of a loop and after it.
 */
static int
hasvla(Node *n)
{
	for(; n != Z; n = n->right) {
		switch(n->op) {
		case ONAME:
		case OCONST:
		case OSTRING:
		case OLSTRING:
		case OREGISTER:
			return 0;
		case OAS:
			if(n->left != Z && n->left->op == ONAME && n->left->sym != S
			&& strncmp(n->left->sym->name, ".vlap", 5) == 0)
				return 1;
			break;
		}
		if(hasvla(n->left))
			return 1;
	}
	return 0;
}

void
supgen(Node *n)
{
	int owarn;
	long spc;
	Prog *sp;

	if(n == Z)
		return;
	suppress++;
	owarn = warnreach;
	warnreach = 0;
	spc = pc;
	sp = lastp;
	gen(n);
	lastp = sp;
	pc = spc;
	sp->link = nil;
	suppress--;
	warnreach = owarn;
}

Node*
uncomma(Node *n)
{
	while(n != Z && n->op == OCOMMA) {
		cgen(n->left, Z);
		n = n->right;
	}
	return n;
}

void
gen(Node *n)
{
	Node *l, *r, nod, rn, nsp;
	int vla;
	long scs;
	Prog *sp, *spc, *spb;
	Case *cn;
	long sbc, scc;
	int snbreak, sncontin;
	int f, o, oldreach;
	vlong i, end;

loop:
	if(n == Z)
		return;
	nearln = n->lineno;
	o = n->op;
	if(debug['G'])
		if(o != OLIST)
			print("%L %O\n", nearln, o);

	if(!canreach) {
		switch(o) {
		case OLABEL:
		case OCASE:
		case OLIST:
		case OCOMMA:
		case OBREAK:
		case OFOR:
		case OWHILE:
		case ODWHILE:
			/* all handled specially - see switch body below */
			break;
		default:
			if(warnreach) {
				warn(n, "unreachable code %O", o);
				warnreach = 0;
			}
		}
	}

	switch(o) {

	default:
		complexvoid(n);
		cgen(n, Z);
		break;

	case OFUNC:
		if(n->iblock != Z){
			igen(n, Z);
			break;
		}
		complex(n);
		cgen(n, Z);
		if(n->type == nil || (n->type->garb & GNORET) == 0)
			break;

		canreach = 0;
		warnreach = !suppress;
		/* existing assumption that branches are at least two jumps */
		scc = pc;
		gbranch(OGOTO);
		patch(p, pc);
		gbranch(OGOTO);
		patch(p, scc);
		break;

	case OLIST:
	case OCOMMA:
		gen(n->left);
		n = n->right;
		goto loop;

	case ORETURN:
		canreach = 0;
		warnreach = !suppress;
		complex(n);
		if(n->type == T)
			break;
		l = uncomma(n->left);
		if(l == Z) {
			noretval(3);
			gbranch(ORETURN);
			break;
		}
		if(typecmplx[n->type->etype]) {
			nod = znode;
			nod.op = OAS;
			nod.left = nodret;
			nod.right = l;
			nod.type = n->type;
			nod.complex = l->complex;
			cgen(&nod, Z);
			noretval(3);
			gbranch(ORETURN);
			break;
		}
		if(newvlongcode && !typefd[n->type->etype]){
			regret(&rn, n);
			regfree(&rn);
			nod = znode;
			nod.op = OAS;
			nod.left = &rn;
			nod.right = l;
			nod.type = n->type;
			nod.complex = l->complex;
			cgen(&nod, Z);
			noretval(2);
			gbranch(ORETURN);
			break;
		}
		regret(&nod, n);
		cgen(l, &nod);
		regfree(&nod);
		if(typefd[n->type->etype])
			noretval(1);
		else
			noretval(2);
		gbranch(ORETURN);
		break;

	case OLABEL:
		canreach = 1;
		l = n->left;
		if(l) {
			l->pc = pc;
			if(l->label)
				patch(l->label, pc);
		}
		gbranch(OGOTO);	/* prevent self reference in reg */
		patch(p, pc);
		break;

	case OGOTO:
		canreach = 0;
		warnreach = !suppress;
		n = n->left;
		if(n == Z)
			return;
		if(n->complex == 0) {
			diag(Z, "label undefined: %s", n->sym->name);
			return;
		}
		if(suppress)
			return;
		gbranch(OGOTO);
		if(n->pc) {
			patch(p, n->pc);
			return;
		}
		if(n->label)
			patch(n->label, pc-1);
		n->label = p;
		return;

	case OCASE:
		canreach = 1;
		l = n->left;
		r = n->right;
		if(cases == C)
			diag(n, "case/default outside a switch");
		if(l == Z) {
			casf();
			cases->val = 0;
			cases->def = 1;
			cases->label = pc;
			cases->isv = 0;
			break;
		}
		complex(l);
		if(l->type == T)
			break;
		if(l->op != OCONST || !typeswitch[l->type->etype]) {
			diag(n, "case expression must be integer constant");
			break;
		}
		if(r != Z){
			complex(r);
			if(r->op != OCONST || !typeswitch[r->type->etype]) {
				diag(n, "case expression must be integer constant");
				break;
			}
			if(r->vconst < l->vconst){
				diag(n, "case range must be increasing");
				break;
			}
			end = r->vconst;
		} else
			end = l->vconst;

		/* not i <= end: always true when end is the largest vlong */
		for(i = l->vconst; ; i++){
			casf();
			cases->val = i;
			cases->def = 0;
			cases->label = pc;
			cases->isv = typev[l->type->etype];
			if(i == end)
				break;
		}
		break;

	case OSWITCH:
		l = n->left;
		complex(l);
		if(l->type == T)
			break;
		if(!typeswitch[l->type->etype]) {
			diag(n, "switch expression must be integer");
			break;
		}

		gbranch(OGOTO);		/* entry */
		sp = p;

		cn = cases;
		cases = C;
		casf();

		sbc = breakpc;
		breakpc = pc;
		snbreak = nbreak;
		nbreak = 0;
		gbranch(OGOTO);
		spb = p;

		gen(n->right);		/* body */
		if(canreach){
			gbranch(OGOTO);
			patch(p, breakpc);
			nbreak++;
		}

		patch(sp, pc);
		regalloc(&nod, l, Z);
		/* always signed */
		if(typev[l->type->etype])
			nod.type = types[TVLONG];
		else
			nod.type = types[TLONG];
		cgen(l, &nod);
		doswit(&nod);
		regfree(&nod);
		patch(spb, pc);

		cases = cn;
		breakpc = sbc;
		canreach = nbreak!=0;
		if(canreach == 0)
			warnreach = !suppress;
		nbreak = snbreak;
		break;

	case OWHILE:
	case ODWHILE:
		l = n->left;
		vla = dynstack && hasvla(n->right);
		scs = cursafe;
		if(vla)
			(*gspsave)(&nsp);
		gbranch(OGOTO);		/* entry */
		sp = p;

		scc = continpc;
		continpc = pc;
		gbranch(OGOTO);
		spc = p;

		sbc = breakpc;
		breakpc = pc;
		snbreak = nbreak;
		nbreak = 0;
		gbranch(OGOTO);
		spb = p;

		patch(spc, pc);
		if(vla)
			(*gsprestore)(&nsp);
		if(n->op == OWHILE)
			patch(sp, pc);
		bcomplex(l, Z);		/* test */
		patch(p, breakpc);
		if(l->op != OCONST || vconst(l) == 0)
			nbreak++;

		if(n->op == ODWHILE)
			patch(sp, pc);
		gen(n->right);		/* body */
		gbranch(OGOTO);
		patch(p, continpc);

		patch(spb, pc);
		if(vla)
			(*gsprestore)(&nsp);
		cursafe = scs;
		continpc = scc;
		breakpc = sbc;
		canreach = nbreak!=0;
		if(canreach == 0)
			warnreach = !suppress;
		nbreak = snbreak;
		break;

	case OFOR:
		l = n->left;
		if(!canreach && l->right->left && warnreach) {
			warn(n, "unreachable code FOR");
			warnreach = 0;
		}
		gen(l->right->left);	/* init */
		vla = dynstack && hasvla(n->right);
		scs = cursafe;
		if(vla)
			(*gspsave)(&nsp);
		gbranch(OGOTO);		/* entry */
		sp = p;

		/* 
		 * if there are no incoming labels in the 
		 * body and the top's not reachable, warn
		 */
		if(!canreach && warnreach && deadheads(n)) {
			warn(n, "unreachable code %O", o);
			warnreach = 0;
		}

		scc = continpc;
		continpc = pc;
		gbranch(OGOTO);
		spc = p;

		sbc = breakpc;
		breakpc = pc;
		snbreak = nbreak;
		nbreak = 0;
		sncontin = ncontin;
		ncontin = 0;
		gbranch(OGOTO);
		spb = p;

		patch(spc, pc);
		if(vla)
			(*gsprestore)(&nsp);
		gen(l->right->right);	/* inc */
		patch(sp, pc);	
		if(l->left != Z) {	/* test */
			bcomplex(l->left, Z);
			patch(p, breakpc);
			if(l->left->op != OCONST || vconst(l->left) == 0)
				nbreak++;
		}
		canreach = 1;
		gen(n->right);		/* body */
		if(canreach){
			gbranch(OGOTO);
			patch(p, continpc);
			ncontin++;
		}
		if(!ncontin && l->right->right && warnreach) {
			warn(l->right->right, "unreachable FOR inc");
			warnreach = 0;
		}

		patch(spb, pc);
		if(vla)
			(*gsprestore)(&nsp);
		cursafe = scs;
		continpc = scc;
		breakpc = sbc;
		canreach = nbreak!=0;
		if(canreach == 0)
			warnreach = !suppress;
		nbreak = snbreak;
		ncontin = sncontin;
		break;

	case OCONTINUE:
		if(continpc < 0) {
			diag(n, "continue not in a loop");
			break;
		}
		gbranch(OGOTO);
		patch(p, continpc);
		ncontin++;
		canreach = 0;
		warnreach = !suppress;
		break;

	case OBREAK:
		if(breakpc < 0) {
			diag(n, "break not in a loop");
			break;
		}
		/*
		 * Don't complain about unreachable break statements.
		 * There are breaks hidden in yacc's output and some people
		 * write return; break; in their switch statements out of habit.
		 * However, don't confuse the analysis by inserting an 
		 * unreachable reference to breakpc either.
		 */
		if(!canreach)
			break;
		gbranch(OGOTO);
		patch(p, breakpc);
		nbreak++;
		canreach = 0;
		warnreach = !suppress;
		break;

	case OIF:
		l = n->left;
		if(bcomplex(l, n->right)) {
			if(typefd[l->type->etype])
				f = !l->fconst;
			else
				f = !l->vconst;
			if(debug['c'])
				print("%L const if %s\n", nearln, f ? "false" : "true");
			if(f) {
				canreach = 1;
				supgen(n->right->left);
				oldreach = canreach;
				canreach = 1;
				gen(n->right->right);
				/*
				 * treat constant ifs as regular ifs for 
				 * reachability warnings.
				 */
				if(!canreach && oldreach && debug['w'] < 2)
					warnreach = 0;
			}
			else {
				canreach = 1;
				gen(n->right->left);
				oldreach = canreach;
				canreach = 1;
				supgen(n->right->right);
				/*
				 * treat constant ifs as regular ifs for 
				 * reachability warnings.
				 */
				if(!oldreach && canreach && debug['w'] < 2)
					warnreach = 0;
				canreach = oldreach;
			}
		}
		else {
			sp = p;
			canreach = 1;
			if(n->right->left != Z)
				gen(n->right->left);
			oldreach = canreach;
			canreach = 1;
			if(n->right->right != Z) {
				gbranch(OGOTO);
				patch(sp, pc);
				sp = p;
				gen(n->right->right);
			}
			patch(sp, pc);
			canreach = canreach || oldreach;
			if(canreach == 0)
				warnreach = !suppress;
		}
		break;

	case OSET:
	case OUSED:
		usedset(n->left, o);
		break;
	}
}

void
usedset(Node *n, int o)
{
	if(n == Z)
		return;
	if(n->op == OLIST) {
		usedset(n->left, o);
		usedset(n->right, o);
		return;
	}
	complex(n);
	switch(n->op) {
	case OADDR:	/* volatile */
		gins(ANOP, n, Z);
		break;
	case ONAME:
		if(o == OSET)
			gins(ANOP, Z, n);
		else
			gins(ANOP, n, Z);
		break;
	}
}

int
bcomplex(Node *n, Node *c)
{
	Node *b, nod;


	complextest(n);
	if(n->type != T)
	if(tcompat(n, T, n->type, tnot))
		n->type = T;
	if(n->type == T) {
		gbranch(OGOTO);
		return 0;
	}
	if(c != Z && n->op == OCONST && deadheads(c))
		return 1;
	/* this is not quite right yet, so ignore it for now */
	if(0 && newvlongcode && typev[n->type->etype] && machcap(Z)) {
		b = &nod;
		b->op = ONE;
		b->left = n;
		b->right = new(0, Z, Z);
		*b->right = *nodconst(0);
		b->right->type = n->type;
		b->type = types[TLONG];
		cgen(b, Z);
		return 0;
	}
	bool64(n);
	boolgen(n, 1, Z);
	return 0;
}

/* generate an inline block. return is converted to 
   { .ret = val; goto End; } */
void
igen(Node *n, Node *nn)
{
	int r;
	Type *rt;
	Node *p, *ret, *val, *sub;
	Node jmp, end, label;

	jmp = end = label = znode;
	/* gen() takes the line from the node; 6l -g wants every one */
	jmp.lineno = end.lineno = label.lineno = n->lineno;
	end.complex = 1;

	jmp.op = OGOTO;
	jmp.left = &end;

	label.op = OLABEL;
	label.left = &end;

	for(p = n->iblock->right; p != Z; p = p->right){
		ret = p->left;
		val = ret->left;

		sub = &jmp;
		if(nn != Z && val != Z) {
			/*
			 * `return v' becomes `nn = v', and nn need not have
			 * the function's return type: tcom folds a cast of
			 * the call into the call node, and `p += f()' hands
			 * over a register typed like p.  A real call only
			 * moves bits, so make both conversions explicit:
			 * v to the declared return type (what the return
			 * itself does), then to nn's type.  Each `return'
			 * was type-checked as written when the backup copy
			 * of the function was compiled.
			 */
			rt = iretype(n);
			if(rt != T && !typesu[rt->etype]) {
				val = new(OCAST, val, Z);
				val->type = rt;
				if(nn->type != T && !sametype(rt, nn->type)) {
					val = new(OCAST, val, Z);
					val->type = nn->type;
				}
			}
			sub = new(OLIST, new(OAS, new(ODOTDOT, nn, Z), val), sub);
		}
		else if(val != Z) {
			/* the result is not wanted, but USED evaluates nothing */
			if(!side(val))
				val = new(OUSED, val, Z);
			sub = new(OLIST, val, sub);
		}

		*ret = *sub;
	}
	if(debug['_'] && debug['v'])
		prtree(n->iblock->left, "igen");

	r = canreach;
	canreach = 1;
	gen(n->iblock->left);
	gen(&label);
	canreach = r;
}
