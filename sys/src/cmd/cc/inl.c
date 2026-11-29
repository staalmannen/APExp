#include	"cc.h"

enum
{
	Maxinline = 50,
};

typedef	struct	Ifunc	Ifunc;

struct	Ifunc
{
	Node	*body;
	Type	*type;
	Decl	*decl;
	Node	*args;
};

static Node*	argsubst(Node*, Node*, Node*);
static Node*	copynode(Node*);
static Node*	copytree(Node*);
static Node*	doinline(Node*);
static Node*	findall(Node*, int);
static void	fixlabel(Node*, int);
static Sym*	gensym(Sym*, int);
static int	iexpand1(Sym*, Node*, int);
static void	reloadsym(Node*);
static void	relocate(Node*, Sym*, long);
static void	rename(Node*, Sym*, Sym*);
static Decl*	replaydcl(Node*, Decl*);

int
isinline(Type *t)
{
	return t && t->etype == TFUNC && t->link && t->link->garb & GINLINE;
}

void
markinl(Node *fn, Node *body)
{
	Ifunc *i;

	if(fn == Z)
		diag(fn, "markinl: no func");
	if(fn->op == OIND){
		markinl(fn->left, body);
		return;
	}

	if(fn->op != OFUNC){
		diag(fn, "markinl: not a function %O", fn->op);
		return;
	} else if(fn->left == Z || fn->left->sym == S){
		diag(fn, "markinl: no name");
		return;
	}

	i = fn->left->sym->ifunc;
	if(body == Z){
		i = alloc(sizeof(Ifunc));
		i->type = fn->left->type->link;
		i->decl = D;
		fn->left->sym->ifunc = i;
		return;
	}

	i->args = copytree(fn->right);
	i->body = copytree(body);
}

void
iexpand(Node *n)
{
	Node *nn;

	nn = Z;
	if(isinline(thisfn)){
		for(nn = n; n != Z; n = n->left){
			if(n->op == ONAME)
				break;
		}
	}

	iexpand1(nn != Z ? nn->sym : S, n, 0);
}

static int
iexpand1(Sym *s, Node *n, int depth)
{
	int bad;
	Node *d, *iblock;

	if(n == Z)
		return 0;

	bad = 0;
	if(depth >= Maxinline){
		diag(n, "max inline depth exceeded (%d)", depth);
		return -1;
	}

	if(n->op == OFUNC)
	if(n->left != Z)
	if(n->left->sym != S)
	if(n->left->sym->ifunc != 0){
		if(n->left->sym == s){
			warn(n, "cannot inline recursive call to %s\n", s->name);
			return -1;
		}

		if(debug['_'] && debug['v'])
			prtree(n, "pre inline");

		markdcl();

		iblock = doinline(n);
		if(iblock == Z)
			bad = -1;
		else
			bad = iexpand1(n->left->sym, iblock->left, depth+1);

		d = revertdcl();
		if(d != Z && iblock != Z)
			iblock->left = new(OLIST, d, iblock->left);

		if(debug['_'] && debug['v'])
			prtree(iblock->left, "inline");

		if(!bad)
			n->iblock = iblock;
	}

	return bad | iexpand1(s, n->left, depth) | iexpand1(s, n->right, depth);
}

static Node*
doinline(Node *n)
{
	Ifunc *i;
	Node *body, *args;

	i = n->left->sym->ifunc;
	body = copytree(i->body);
	args = copytree(n->right);

	body = argsubst(body, i->args, args);
	if(debug['_'] && debug['v'])
		prtree(body, "arg subst");

	fixlabel(body, autobn);
	if(debug['_'] && debug['v'])
		prtree(body, "fix labels");

	replaydcl(body, i->decl);
	if(debug['_'] && debug['v'])
		prtree(body, "replay stack");

	return new(OLIST, body, findall(body, ORETURN));
}

static Node*
argsubst(Node *body, Node *proto, Node *args)
{
	Sym *s;
	Node *p, *a, *n, *init, **t;

	init = Z;
	t = &init;

	while(proto != Z && args != Z){
		p = proto->op == OLIST ? proto->left : proto;
		a = args->op == OLIST ? args->left : args;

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
	if(init != Z){
		*t = body;
		body = init;
	}
	return body;
}

/* restore the shared Node in goto <n> and <n>: that is lost
   during copytree() */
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
		if(d->block < block){
			if(debug['_'])
				print("replaydcl: close block %d\n", autobn);

			/* revertdcl() return statements already added in parse */
			revertdcl();
			return d;
		}
		switch(d->val){
		default:
			warn(Z, "%L: unexpected decl type %d\n", nearln, d->val);
			break;

		case DMARK:
			markdcl();
			d = replaydcl(body, d);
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

				/* shift Node xoffset rather than overwriting,
				   to preserve struct+array init offsets */
				delta = d->offset - d->sym->offset;
				relocate(body, d->sym, delta);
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
copytree(Node *n)
{
	if(n == Z)
		return Z;
	n = copynode(n);
	n->left = copytree(n->left);
	n->right = copytree(n->right);
	return n;
}

static void
relocate(Node *n, Sym *s, long delta)
{
	for(; n != Z; n = n->right){
		relocate(n->left, s, delta);
		if(n->op == ONAME && n->sym == s)
			n->xoffset += delta;
	}
}

static void
rename(Node *n, Sym *from, Sym *to)
{
	for(; n != Z; n = n->right){
		rename(n->left, from, to);
		if(n->op == ONAME && n->sym == from){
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
