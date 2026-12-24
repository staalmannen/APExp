#include	"cc.h"

enum
{
	Maxinline = 50,

	/* in nodes of the tree; see wanted() */
	Inlsmall = 15,
	Inlsize = 40,
	Inlgrow = 2000,
};

typedef	struct	Ifunc	Ifunc;

struct	Ifunc
{
	Node	*body;
	Type	*type;
	Decl	*decl;
	Node	*args;
	long	size;	/* nodes in body */
};

static long	grown;		/* nodes expanded in the function being compiled */

static Node**	argsubst(Node*, Node*, Node*, int, Node**);
static Node*	copynode(Node*);
static int	dynamic(Node*);
static Node*	copyall(Node*);
static Node*	doinline(Node*, int);
static Node*	findall(Node*, int);
static void	fixlabel(Node*, int);
static Sym*	gensym(Sym*, int);
static int	iexpand1(Sym*, Node*, int, int);
static void	reloadsym(Node*);
static long	nnodes(Node*);
static void	relocate(Node*, Sym*, Sym*, long, long, long);
static void	rename(Node*, Sym*, Sym*);
static Decl*	replaydcl(Node*, Decl*);

void
markinl(Node *fn, Node *body)
{
	Ifunc *i;
	Type *t;

	if(fn == Z)
		diag(fn, "markinl: no func");
	/*
	 * the function is where its name is, as in argmark(): what it returns
	 * is around it, T (*f(int))[3] or int (*f(int))(char)
	 */
	while(fn != Z && (fn->op != OFUNC || fn->left == Z || fn->left->op != ONAME))
		fn = fn->left;
	if(fn == Z || fn->left->sym == S){
		diag(fn, "markinl: no name");
		return;
	}

	i = fn->left->sym->ifunc;
	if(body == Z){
		/*
		 * a variadic function cannot be expanded: the extra
		 * arguments have nowhere to go and va_start has no
		 * frame to walk.  Nor can an old-style one, whose
		 * arguments are not converted to anything.  Both stay
		 * ordinary calls.
		 */
		for(t = fn->left->type->down; t != T; t = t->down)
			if(t->etype == TDOT || t->etype == TOLD)
				return;
		i = alloc(sizeof(Ifunc));
		i->type = fn->left->type->link;
		i->decl = D;
		fn->left->sym->ifunc = i;
		return;
	}

	if(i == nil)
		return;
	if(dynamic(body)){
		fn->left->sym->ifunc = nil;	/* an ordinary call */
		return;
	}
	i->args = copyall(fn->right);
	i->body = copyall(body);
	i->size = nnodes(body);
}

static long
nnodes(Node *n)
{
	long k;

	for(k = 0; n != Z; n = n->right)
		k += 1 + nnodes(n->left);
	return k;
}

/*
 * does the function use alloca or have a VLA?  Expanded in a loop, it would
 * take more stack in every turn, as nothing returns; and the size of a VLA
 * is a variable that its type points to, which relocate() does not see.
 */
static int
dynamic(Node *n)
{
	for(; n != Z; n = n->right){
		if(n->op == OALLOCA)
			return 1;
		if(n->op == ONAME && n->sym != S)
			return strncmp(n->sym->name, ".vla", 4) == 0 || strcmp(n->sym->name, "alloca") == 0;
		if(dynamic(n->left))
			return 1;
	}
	return 0;
}

/* the declared return type of the inline function n calls */
Type*
iretype(Node *n)
{
	Ifunc *i;

	if(n->left == Z || n->left->sym == S)
		return T;
	i = n->left->sym->ifunc;
	return i != nil ? i->type : T;
}

/*
 * the caller's blocks are closed, so autoffset is only past the variables of
 * its outermost one; what is expanded in an inner block must not lie on the
 * variables of that.  The caller's revertdcl() puts autoffset back.
 */
void
iexpand(Node *n)
{
	autoffset = stkoff;
	grown = 0;
	iexpand1(S, n, 0, 0);
}

/*
 * A large function is better called: the call is little of its cost, and
 * every copy is compiled again.  And inline functions that call inline
 * functions multiply: without a limit one file of re2c, 4 MB of C from EDG,
 * was 24 MB of object after 29 s, and is 1.5 MB after half a second.  The
 * smallest are most often no longer than the call.
 */
static int
wanted(Ifunc *i)
{
	if(i->body == Z)
		return 1;		/* recursive: iexpand1 says so */
	if(debug['_'])
		return 1;		/* for inline-test.c */
	if(i->size > Inlsize)
		return 0;
	if(grown + i->size > (i->size > Inlsmall ? Inlgrow : 4*Inlgrow))
		return 0;
	grown += i->size;
	return 1;
}

/*
 * done: n is inside an ODOTDOT, i.e. a tree tcom has already been
 * run on.  isstruct() does that to a struct initialiser while the
 * declaration is parsed, long before iexpand sees the function, and
 * tcom is not idempotent (a second pass over a lowered `f->prev'
 * loses the member).  The arguments copied out of such a call are
 * marked ODOTDOT in turn, which tcom takes as already done.
 */
static int
iexpand1(Sym *s, Node *n, int depth, int done)
{
	int bad;
	long stk;
	Ifunc *i;
	Node *d, *iblock;

	if(n == Z)
		return 0;
	if(n->op == ODOTDOT)
		done = 1;

	bad = 0;
	if(depth >= Maxinline){
		diag(n, "max inline depth exceeded (%d)", depth);
		return -1;
	}

	if(n->op == OFUNC)
	if(n->left != Z)
	if(n->left->sym != S)
	if(n->left->sym->ifunc != 0)
	if(wanted(n->left->sym->ifunc)){
		i = n->left->sym->ifunc;
		if(n->left->sym == s || i->body == Z){
			warn(n, "cannot inline recursive call to %s\n", n->left->sym->name);
			return -1;
		}

		if(debug['_'] && debug['v'])
			prtree(n, "pre inline");

		markdcl();

		/* calls in it go below all of it, inner blocks too */
		stk = stkoff;
		stkoff = autoffset;
		iblock = doinline(n, done);
		autoffset = stkoff;
		if(iblock == Z)
			bad = -1;
		else
			bad = iexpand1(n->left->sym, iblock->left, depth+1, 0);

		if(stkoff < stk)
			stkoff = stk;
		d = revertdcl();
		if(d != Z && iblock != Z)
			iblock->left = new(OLIST, d, iblock->left);

		if(debug['_'] && debug['v'])
			prtree(iblock->left, "inline");

		if(!bad)
			n->iblock = iblock;
	}

	return bad | iexpand1(s, n->left, depth, done) |
		iexpand1(s, n->right, depth, done);
}

static Node*
doinline(Node *n, int done)
{
	Ifunc *i;
	Node *body, *args, *init, **t;

	i = n->left->sym->ifunc;
	body = copyall(i->body);
	args = copyall(n->right);

	/*
	 * the arguments join the body last.  replaydcl moves what the body
	 * says about its locals, and knows them by name and offset: `pr' in
	 * find(&pr) may have both in common with a `pr' of find's own.
	 */
	t = argsubst(body, i->args, args, done, &init);
	if(debug['_'] && debug['v'])
		prtree(body, "arg subst");

	fixlabel(body, autobn);
	if(debug['_'] && debug['v'])
		prtree(body, "fix labels");

	replaydcl(body, i->decl);
	if(debug['_'] && debug['v'])
		prtree(body, "replay stack");

	args = findall(body, ORETURN);
	if(init != Z){
		*t = body;
		body = init;
	}
	return new(OLIST, body, args);
}

/* *init: the arguments' evaluation; the result is where the body goes in it */
static Node**
argsubst(Node *body, Node *proto, Node *args, int done, Node **init)
{
	Sym *s;
	Node *p, *a, *n, **t;

	*init = Z;
	t = init;

	while(proto != Z && args != Z){
		p = proto->op == OLIST ? proto->left : proto;
		a = args->op == OLIST ? args->left : args;
		if(done)
			a = new(ODOTDOT, a, Z);

		for(n = p; n != Z; n = n->left){
			if(n->op == ONAME)
				break;
		}

		/* initialize arguments so they are evaluated
		   left-to-right */
		if(n == Z){
			/* args may have side effects */
			*t = new(OLIST, a, Z);
			t = &(*t)->right;
		} else {
			/* rename param so init can refer to
			   shadowed vars in arg */
			s = gensym(n->sym, autobn);
			adecl(CAUTO, n->type, s);
			s->aused = 1;
			rename(body, n->sym, s);

			n = copynode(n);
			n->sym = s;
			reloadsym(n);
			*t = new(OLIST, new(OASI, n, a), Z);
			t = &(*t)->right;
		}

		proto = proto->op == OLIST ? proto->right : Z;
		args = args->op == OLIST ? args->right : Z;
	}
	if(proto != Z && proto->type->etype != TVOID)
		diag(body, "not enough arguments");
	if(args != Z)
		diag(body, "too many arguments");
	return t;
}

/* restore the shared Node in goto <n> and <n>: that is lost
   during copyall() */
static void
fixlabel(Node *n, int block)
{
	Sym *s;
	if(n == Z)
		return;
	switch(n->op){
	case OGOTO:
	case OLABEL:
		if(n->left == Z || (s = n->left->sym) == S){
			diag(n, "%O with no label", n->op);
			return;
		}
		s = gensym(s, block);
		n->left = dcllabel(s, n->op == OLABEL);
		return;
	}
	fixlabel(n->left, block);
	fixlabel(n->right, block);
}

/* record symbols to replay on new stack during expansion */
void
idecl(Node *fn, Decl *d)
{
	int v;
	Sym *s;
	Ifunc *f;

	if(fn == Z || fn->sym == S || d == D)
		return;
	if((f = fn->sym->ifunc) == nil)
		return;

	s = d->sym;
	switch(v = d->val){
	case DMARK:
		d = alloc(sizeof *d);
		d->val = DMARK;
		d->block = autobn;
		d->offset = autoffset;
		break;

	case DLABEL:
		/* handled separately in fixlabel */
		return;

	default:
		if(s->class != CAUTO)
			return;

		d = alloc(sizeof *d);
		d->sym = s;
		d->val = v;
		d->class = s->class;
		d->varlineno = s->varlineno;
		d->aused = s->aused;

		if(v == DSUE){
			d->type = s->suetag;
			d->block = s->sueblock;
		} else {
			d->type = s->type;
			d->block = s->block;
			d->offset = s->offset;
		}

		if(debug['_']){
			print("idecl \"%s\": C=%s [B=%d:O=%ld] T=%T\n",
				s->name, cnames[d->class], d->block, d->offset, d->type);
		}
		break;
	}
	d->link = f->decl;
	f->decl = d;
}

static Decl *
replaydcl(Node *body, Decl *d)
{
	long delta;
	int block;

	if(d == D || d->val != DMARK){
		diag(body, "malformed decl list");
		return D;
	}
	if(debug['_'])
		print("replaydcl: open block %d\n", autobn);
	block = d->block;
	d = d->link;

	while(d != D){
		if(debug['_']){
			print("replaydcl:- %s C=%s [B=%d:O=%ld] T=%T\n",
				d->val == DMARK ? "MARK" : d->sym->name,
				cnames[d->class], d->block, d->offset,
				d->type);
		}
		/*
		 * an entry from an outer block ends this one.  the
		 * caller opened this block and closes it, so every
		 * markdcl() here is paired with a revertdcl() whether
		 * the list ends inside a nested block or not.
		 */
		if(d->block < block)
			return d;
		switch(d->val){
		default:
			warn(Z, "%L: unexpected decl type %d\n", nearln, d->val);
			break;

		case DMARK:
			markdcl();
			d = replaydcl(body, d);
			if(debug['_'])
				print("replaydcl: close block %d\n", autobn);
			/* revertdcl() return statements already added in parse */
			revertdcl();
			continue;

		case DSUE:
			dotag(d->sym, d->type->etype, autobn);
			break;

		case DAUTO:
			switch(d->class){
			case CAUTO:
				adecl(CAUTO, d->type, d->sym);

				/* warned during parse, don't rub it in */
				d->sym->aused = 1;

				/*
				 * shift Node xoffset rather than overwriting,
				 * to preserve struct+array init offsets.  the
				 * nodes move from the old slot to the new one,
				 * so the delta is new minus old.  they also
				 * move to a fresh Sym: the same name declared
				 * in two sibling blocks is one Sym, and its
				 * second replay must not shift the first's
				 * nodes again.
				 */
				delta = d->sym->offset - d->offset;
				relocate(body, d->sym, gensym(d->sym, autobn),
					d->offset, d->type ? d->type->width : 0,
					delta);
				break;

			case CLOCAL:
				/* local static vars stay the same */
				break;

			default:
				fatal(body, "unexpected class %s", cnames[d->class]);
				abort();
			}
			break;
		}
		if(debug['_']){
			print("replaydcl:+ %s C=%s [B=%d:O=%ld] T=%T\n",
				d->sym->name, cnames[d->sym->class], d->sym->block,
				d->sym->offset, d->sym->type);
		}
		d = d->link;
	}

	return d;
}

static Node*
findall(Node *n, int op)
{
	Node *l, *r, **tail;
	if(n == Z)
		return Z;
	if(n->op == op)
		return new(OLIST, n, Z);

	l = findall(n->left, op);
	r = findall(n->right, op);

	if(l == Z)
		return r;
	if(r == Z)
		return l;

	for(tail = &l; *tail != Z; tail = &(*tail)->right)
		;
	*tail = r;

	return l;
}

static Node*
copynode(Node *n)
{
	Node *p;
	p = new(OXXX, Z, Z);
	*p = *n;
	if(p->type != T)
		p->type = copytyp(p->type);
	return p;
}

static Node *
copyall(Node *n)
{
	if(n == Z)
		return Z;
	n = copynode(n);
	n->left = copyall(n->left);
	n->right = copyall(n->right);
	return n;
}

/*
 * move the nodes naming s in its old slot [off, off+width) to ns,
 * delta bytes away.  a node already moved names ns, so it is
 * never matched twice.
 */
static void
relocate(Node *n, Sym *s, Sym *ns, long off, long width, long delta)
{
	for(; n != Z; n = n->right){
		relocate(n->left, s, ns, off, width, delta);
		if(n->op != ONAME || n->sym != s)
			continue;
		if(n->xoffset != off)
		if(n->xoffset < off || n->xoffset >= off + width)
			continue;
		n->sym = ns;
		n->xoffset += delta;
	}
}

static void
rename(Node *n, Sym *from, Sym *to)
{
	for(; n != Z; n = n->right){
		rename(n->left, from, to);
		/* not a variable of an inner block with the same name */
		if(n->op == ONAME && n->sym == from && n->class == CPARAM){
			n->sym = to;
			reloadsym(n);
		}
	}
}

static void
reloadsym(Node *n)
{
	n->xoffset = n->sym->offset;
	n->class = n->sym->class;
}

static Sym *
gensym(Sym *s, int block)
{
	Sym *s1;
	snprint(symb, NSYMB, "%s$%d", s->name, block);
	s1 = lookup();
	s1->block = s->block;
	s1->class = s->class;
	s1->offset = s->offset;
	s1->type = s->type;
	s1->varlineno = s->varlineno;
	return s1;
}
