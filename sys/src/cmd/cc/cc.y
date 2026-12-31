%{
#include "cc.h"
static Node *generic_select(Node*, Node*);
static int dcl_ind_depth(Node*);
static Type *auto_deduct_type(Node*, Node*);
%}
%union	{
	Node*	node;
	Sym*	sym;
	Type*	type;
	struct
	{
		Type*	t;
		uchar	c;
		uchar	inl;
	} tycl;
	struct
	{
		Type*	t1;
		Type*	t2;
		Type*	t3;
		Type*	t4;
		uchar	c;
	} tyty;
	struct
	{
		char*	s;
		long	l;
	} sval;
	double	dval;
	vlong	vval;
	Spec	spec;
}
%type	<sym>	ltag
%type	<spec>	gctname gcname cname gname tname
%type	<spec>	gctnlist gcnlist zgnlist
%type	<type>	tlist sbody complex btype
%type	<tycl>	types
%type	<node>	zarglist arglist zcexpr
%type	<node>	asmops asmopl asmop asmclob asmclobl
%type	<node>	name block stmnt cexpr expr xuexpr pexpr
%type	<node>	zelist elist adecl slist uexpr string lstring
%type	<node>	xdecor xdecor2 labels label ulstmnt
%type	<node>	adlist autoadlist autoxdecor edecor tag qual qlist
%type	<node>	abdecor abdecor1 abdecor2 abdecor3
%type	<node>	zexpr lexpr init ilist forexpr
%type	<node>	boffset
%type	<node>	generic_assoc_list generic_assoc

%left	';'
%left	','
%right	'=' LPE LME LMLE LDVE LMDE LRSHE LLSHE LANDE LXORE LORE
%right	'?' ':'
%left	LOROR
%left	LANDAND
%left	'|'
%left	'^'
%left	'&'
%left	LEQ LNE
%left	'<' '>' LLE LGE
%left	LLSH LRSH
%left	'+' '-'
%left	'*' '/' '%'
%right	LMM LPP LMG '.' '[' '('

%token	<sym>	LNAME LTYPE
%token	<dval>	LFCONST LDCONST
%token	<vval>	LCONST LLCONST LUCONST LULCONST LVLCONST LUVLCONST
%token	<sval>	LSTRING LLSTRING
%token		LAUTO LBREAK LCASE LCHAR LCONTINUE LDEFAULT LDO
%token		LDOUBLE LELSE LEXTERN LFLOAT LFOR LGOTO
%token	LIF LINT LLONG LREGISTER LRETURN LSHORT LSIZEOF LUSED
%token	LSTATIC LSTRUCT LSWITCH LTYPEDEF LTYPESTR LUNION LUNSIGNED
%token	LWHILE LVOID LENUM LSIGNED LCONSTNT LVOLATILE LSET LSIGNOF
%token	LRESTRICT LINLINE LNORET LDOTDOTDOT LCOMPLEX LIMAGINARY LCOMPLEXF LCOMPLEXD
%token	LTYPEOF LTYPEOF_UNQUAL
%token	LBOOL
%token	LNULLPTR LSTATICASSERT
%token	LALIGNOF
%token	LALIGNAS
%token	LGENERIC LATOMIC LATOMICT LBCOMPAT LBOFFSETOF LASM
%%
prog:
|	prog xdecl
|	prog LSTATICASSERT '(' expr ',' LSTRING ')' ';'
	{
		/* C11 _Static_assert at file scope */
		complex($4);
		if($4->op == OCONST && !$4->vconst)
			diag($4, "_Static_assert failed: %s", $6.s);
	}
|	prog LSTATICASSERT '(' expr ')' ';'
	{
		/* C23 _Static_assert without message at file scope */
		complex($4);
		if($4->op == OCONST && !$4->vconst)
			diag($4, "_Static_assert failed");
	}

/*
 * external declarator
 */
xdecl:
	zctlist ';'
	{
		dodecl(xdecl, lastclass, lasttype, Z);
	}
|	zctlist xdlist ';'
|	zctlist xdecor
	{
		lastdcl = T;
		firstarg = S;
		thisfnnode = dodecl(xdecl, lastclass, lasttype, $2);
		thisfninl = lastinline;
		if(lastdcl == T || lastdcl->etype != TFUNC) {
			diag($2, "not a function");
			lastdcl = types[TFUNC];
		}
		thisfn = lastdcl;
		markdcl();
		firstdcl = dclstack;
		argmark($2, 0);

		if(thisfninl)
			markinl($2, Z);
	}
	pdecl
	{
		argmark($2, 1);
		fndecls(0);
	}
	block
	{
		Node *n;

		fndecls(1);

		if(!thisfninl)
			iexpand($6);

		n = revertdcl();
		if(n)
			$6 = new(OLIST, n, $6);

		if(thisfninl)
			markinl($2, $6);

		if(!debug['a'] && !debug['Z'])
			codgen($6, $2);

		thisfnnode = Z;
		thisfn = T;
		thisfninl = 0;
	}

xdlist:
	xdecor
	{
		dodecl(xdecl, lastclass, lasttype, $1);
	}
|	xdecor
	{
		$1 = dodecl(xdecl, lastclass, lasttype, $1);
	}
	'=' init
	{
		doinit($1->sym, $1->type, 0L, $4);
	}
|	xdlist ',' xdlist

xdecor:
	xdecor2
|	'*' zgnlist xdecor
	{
		$$ = new(OIND, $3, Z);
		$$->garb = simpleg($2);
	}

xdecor2:
	tag
|	'(' xdecor ')'
	{
		$$ = $2;
	}
|	xdecor2 '(' zarglist ')'
	{
		$$ = new(OFUNC, $1, $3);
	}
|	xdecor2 '[' zexpr ']'
	{
		$$ = new(OARRAY, $1, $3);
	}

/*
 * automatic declarator
 */
adecl:
	ctlist ';'
	{
		$$ = dodecl(adecl, lastclass, lasttype, Z);
	}
|	ctlist adlist ';'
	{
		$$ = $2;
	}
|	LAUTO autoadlist ';'
	{
		/* C23 auto type deduction: LAUTO without explicit type specifier */
		$$ = $2;
	}

adlist:
	xdecor
	{
		dodecl(adecl, lastclass, lasttype, $1);
		$$ = vlainit(Z);
	}
|	xdecor
	{
		$1 = dodecl(adecl, lastclass, lasttype, $1);
		if($1->type->etype == TARRAY && $1->type->vla)
			diag($1, "variable-length array cannot be initialised");
	}
	'=' init
	{
		long w;

		w = $1->sym->type->width;
		$$ = doinit($1->sym, $1->type, 0L, $4);
		$$ = vlainit(contig($1->sym, $$, w));
	}
|	adlist ',' adlist
	{
		$$ = $1;
		if($3 != Z) {
			$$ = $3;
			if($1 != Z)
				$$ = new(OLIST, $1, $3);
		}
	}

/*
 * C23 auto type deduction declarator list.
 * Entered when LAUTO appears without an accompanying type specifier.
 * The variable type is deduced from the initializer expression.
 * Backward compat: auto x; (no init) declares an int, as in C89.
 */
/*
 * C23 auto type deduction: the FIRST declarator, and LNAME-rooted.
 *
 * THIS EXISTS BECAUSE `auto size_t x;' DID NOT COMPILE, which is
 * ordinary C89 and also ordinary C23. `autoadlist' used to begin with
 * `xdecor', and `xdecor -> xdecor2 -> tag -> ltag -> LNAME | LTYPE',
 * so after LAUTO the parser could SHIFT a typedef name as the
 * variable being declared. That collided with `cname: LAUTO', the
 * storage-class reduction, and **yacc resolves shift/reduce in favour
 * of SHIFT** -- so `auto size_t x;' took the deduction path, read
 * `size_t' as the NAME, and died on the next token:
 *
 *	array_new_aligned.c:25 syntax error, last name: __T41392176
 *
 * EDG's generated C writes `auto <type> <name>;' for every local --
 * **116,079 of them across 103 of its 133 files** -- so one
 * shift/reduce conflict blocked essentially the whole port.
 *
 * `-std=' WOULD NOT HAVE FIXED THIS, and that is the finding rather
 * than the fix. The conflict is resolved when yacc BUILDS THE TABLE,
 * so no runtime flag has a say; and there is no dialect disagreement
 * to arbitrate, because C23 kept `auto' as a storage-class specifier
 * and its type inference applies only where `auto' is the SOLE type
 * specifier. **Both standards want the same answer here.**
 *
 * The grammar can decide on its own, because `size_t' is LTYPE and
 * `x' is LNAME -- different tokens. Rooting the first declarator at
 * LNAME removes LTYPE from the shift set, so that lookahead reduces
 * to the storage class, which is what both dialects ask for.
 *
 * `*' still shifts, and that is CORRECT rather than left over:
 * `auto *p = &x;' is C23 deduction, while `auto *p;' as a storage
 * class would need implicit int, gone since C99. Arrays and
 * functions are absent deliberately -- C23 does not deduce them.
 */
autoxdecor:
	LNAME
	{
		$$ = new(ONAME, Z, Z);
		$$->sym = $1;
		$$->type = $1->type;
		$$->etype = TVOID;
		if($$->type != T)
			$$->etype = $$->type->etype;
		$$->xoffset = $1->offset;
		$$->class = $1->class;
	}
|	'*' zgnlist autoxdecor
	{
		$$ = new(OIND, $3, Z);
		$$->garb = simpleg($2);
	}

autoadlist:
	autoxdecor
	{
		/* auto x; — C89 compat: declare as int, no initializer */
		dodecl(adecl, CAUTO, types[TINT], $1);
		$$ = Z;
	}
|	autoxdecor '=' init
	{
		/* auto x = expr; — C23 type deduction */
		Node *initn = $3, *decl;
		Type *t;
		long w;

		if(initn == Z || initn->op == OINIT) {
			diag(Z, "auto: cannot deduce type from braced initializer");
			t = types[TINT];
		} else {
			complex(initn);
			t = auto_deduct_type(initn, $1);
		}
		decl = dodecl(adecl, CAUTO, t, $1);
		if(decl == Z) {
			$$ = Z;
		} else {
			w = decl->sym->type->width;
			$$ = doinit(decl->sym, decl->type, 0L, $3);
			$$ = contig(decl->sym, $$, w);
		}
	}
|	autoadlist ',' xdecor
	{
		/* auto x = e, y; — continuation: bare declarator → int */
		dodecl(adecl, CAUTO, types[TINT], $3);
		$$ = $1;
	}
|	autoadlist ',' xdecor '=' init
	{
		/* auto x = e1, y = e2; — multiple deductions */
		Node *initn = $5, *decl, *rhs;
		Type *t;
		long w;

		if(initn == Z || initn->op == OINIT) {
			diag(Z, "auto: cannot deduce type from braced initializer");
			t = types[TINT];
		} else {
			complex(initn);
			t = auto_deduct_type(initn, $3);
		}
		decl = dodecl(adecl, CAUTO, t, $3);
		rhs = Z;
		if(decl != Z) {
			w = decl->sym->type->width;
			rhs = doinit(decl->sym, decl->type, 0L, $5);
			rhs = contig(decl->sym, rhs, w);
		}
		$$ = $1;
		if(rhs != Z) {
			if($1 != Z)
				$$ = new(OLIST, $1, rhs);
			else
				$$ = rhs;
		}
	}

/*
 * parameter declarator
 */
pdecl:
|	pdecl ctlist pdlist ';'

pdlist:
	xdecor
	{
		dodecl(pdecl, lastclass, lasttype, $1);
	}
|	pdlist ',' pdlist

/*
 * structure element declarator
 */
edecl:
	tlist
	{
		lasttype = $1;
	}
	zedlist ';'
|	edecl tlist
	{
		lasttype = $2;
	}
	zedlist ';'
|	edecl LSTATICASSERT '(' expr ',' LSTRING ')' ';'
	{
		/* C11 _Static_assert inside struct/union body */
		complex($4);
		if($4->op == OCONST && !$4->vconst)
			diag($4, "_Static_assert failed: %s", $6.s);
	}
|	edecl LSTATICASSERT '(' expr ')' ';'
	{
		/* C23 _Static_assert without message inside struct/union body */
		complex($4);
		if($4->op == OCONST && !$4->vconst)
			diag($4, "_Static_assert failed");
	}

zedlist:					/* extension */
	{
		lastfield = 0;
		edecl(CXXX, lasttype, S);
	}
|	edlist

edlist:
	edecor
	{
		dodecl(edecl, CXXX, lasttype, $1);
	}
|	edlist ',' edlist

edecor:
	xdecor
	{
		lastbit = 0;
		firstbit = 1;
	}
|	tag ':' lexpr
	{
		$$ = new(OBIT, $1, $3);
	}
|	':' lexpr
	{
		$$ = new(OBIT, Z, $2);
	}

/*
 * abstract declarator
 */
abdecor:
	{
		$$ = (Z);
	}
|	abdecor1

abdecor1:
	'*' zgnlist
	{
		$$ = new(OIND, (Z), Z);
		$$->garb = simpleg($2);
	}
|	'*' zgnlist abdecor1
	{
		$$ = new(OIND, $3, Z);
		$$->garb = simpleg($2);
	}
|	abdecor2

abdecor2:
	abdecor3
|	abdecor2 '(' zarglist ')'
	{
		$$ = new(OFUNC, $1, $3);
	}
|	abdecor2 '[' zexpr ']'
	{
		$$ = new(OARRAY, $1, $3);
	}

abdecor3:
	'(' ')'
	{
		$$ = new(OFUNC, (Z), Z);
	}
|	'[' zexpr ']'
	{
		$$ = new(OARRAY, (Z), $2);
	}
|	'(' abdecor1 ')'
	{
		$$ = $2;
	}

init:
	expr
|	'{' ilist '}'
	{
		$$ = new(OINIT, invert($2), Z);
	}

qual:
	'[' lexpr ']'
	{
		$$ = new(OARRAY, Z, $2);
	}
|	'.' ltag
	{
		$$ = new(OELEM, Z, Z);
		$$->sym = $2;
	}
|	qual '.' ltag
	{
		$$ = new(OELEM, $1, Z);
		$$->sym = $3;
	}
|	qual '[' lexpr ']'
	{
		$$ = new(OARRAY, $1, $3);
	}
|	qual '='

qlist:
	init ','
|	qlist init ','
	{
		$$ = new(OLIST, $1, $2);
	}
|	qual
|	qlist qual
	{
		$$ = new(OLIST, $1, $2);
	}

ilist:
	qlist
|	init
|	qlist init
	{
		$$ = new(OLIST, $1, $2);
	}

zarglist:
	{
		$$ = Z;
	}
|	arglist
	{
		$$ = invert($1);
	}


arglist:
	name
|	tlist abdecor
	{
		$$ = new(OPROTO, $2, Z);
		$$->type = $1;
	}
|	tlist xdecor
	{
		$$ = new(OPROTO, $2, Z);
		$$->type = $1;
	}
|	LDOTDOTDOT
	{
		$$ = new(ODOTDOT, Z, Z);
	}
|	arglist ',' arglist
	{
		$$ = new(OLIST, $1, $3);
	}

block:
	'{' slist '}'
	{
		$$ = invert($2);
	//	if($2 != Z)
	//		$$ = new(OLIST, $2, $$);
		if($$ == Z)
			$$ = new(OLIST, Z, Z);
	}

slist:
	{
		$$ = Z;
	}
|	slist adecl
	{
		$$ = new(OLIST, $1, $2);
	}
|	slist stmnt
	{
		$$ = new(OLIST, $1, $2);
	}
|	slist LSTATICASSERT '(' expr ',' LSTRING ')' ';'
	{
		/* C11 _Static_assert at function scope */
		complex($4);
		if($4->op == OCONST && !$4->vconst)
			diag($4, "_Static_assert failed: %s", $6.s);
		$$ = $1;
	}
|	slist LSTATICASSERT '(' expr ')' ';'
	{
		/* C23 _Static_assert without message */
		complex($4);
		if($4->op == OCONST && !$4->vconst)
			diag($4, "_Static_assert failed");
		$$ = $1;
	}

labels:
	label
|	labels label
	{
		$$ = new(OLIST, $1, $2);
	}

label:
	LCASE expr LDOTDOTDOT expr ':'	/* extension */
	{
		$$ = new(OCASE, $2, $4);
	}
|	LCASE expr ':'
	{
		$$ = new(OCASE, $2, Z);
	}
|	LDEFAULT ':'
	{
		$$ = new(OCASE, Z, Z);
	}
|	LNAME ':'
	{
		$$ = new(OLABEL, dcllabel($1, 1), Z);
	}

stmnt:
	error ';'
	{
		$$ = Z;
	}
|	ulstmnt
|	labels ulstmnt
	{
		$$ = new(OLIST, $1, $2);
	}

forexpr:
	zcexpr
|	ctlist adlist
	{
		$$ = $2;
	}
|	LAUTO autoadlist
	{
		/* C23 auto type deduction in for-loop initializer */
		$$ = $2;
	}

ulstmnt:
	zcexpr ';'
|	{
		markdcl();
	}
	block
	{
		$$ = revertdcl();
		if($$)
			$$ = new(OLIST, $$, $2);
		else
			$$ = $2;
	}
|	LIF '(' cexpr ')' stmnt
	{
		$$ = new(OIF, $3, new(OLIST, $5, Z));
		if($5 == Z)
			warn($3, "empty if body");
	}
|	LIF '(' cexpr ')' stmnt LELSE stmnt
	{
		$$ = new(OIF, $3, new(OLIST, $5, $7));
		if($5 == Z)
			warn($3, "empty if body");
		if($7 == Z)
			warn($3, "empty else body");
	}
|	{ markdcl(); } LFOR '(' forexpr ';' zcexpr ';' zcexpr ')' stmnt
	{
		$$ = revertdcl();
		if($$){
			if($4)
				$4 = new(OLIST, $$, $4);
			else
				$4 = $$;
		}
		$$ = new(OFOR, new(OLIST, $6, new(OLIST, $4, $8)), $10);
	}
|	LWHILE '(' cexpr ')' stmnt
	{
		$$ = new(OWHILE, $3, $5);
	}
|	LDO stmnt LWHILE '(' cexpr ')' ';'
	{
		$$ = new(ODWHILE, $5, $2);
	}
|	LRETURN zcexpr ';'
	{
		$$ = new(ORETURN, $2, Z);
		$$->type = thisfn->link;
	}
|	LSWITCH '(' cexpr ')' stmnt
	{
		$$ = new(OCONST, Z, Z);
		$$->vconst = 0;
		$$->type = types[TINT];
		$3 = new(OSUB, $$, $3);

		$$ = new(OCONST, Z, Z);
		$$->vconst = 0;
		$$->type = types[TINT];
		$3 = new(OSUB, $$, $3);

		$$ = new(OSWITCH, $3, $5);
	}
|	LBREAK ';'
	{
		$$ = new(OBREAK, Z, Z);
	}
|	LCONTINUE ';'
	{
		$$ = new(OCONTINUE, Z, Z);
	}
|	LGOTO ltag ';'
	{
		$$ = new(OGOTO, dcllabel($2, 0), Z);
	}
|	LUSED '(' zelist ')' ';'
	{
		$$ = new(OUSED, $3, Z);
	}
|	LSET '(' zelist ')' ';'
	{
		$$ = new(OSET, $3, Z);
	}

|	LASM '(' string ')' ';'
	{
		$$ = asmstmt($3, Z, Z, Z);
		$$->xoffset = 1;	/* no operands: % is a % */
	}
|	LASM '(' string ':' asmops ')' ';'
	{
		$$ = asmstmt($3, $5, Z, Z);
	}
|	LASM '(' string ':' asmops ':' asmops ')' ';'
	{
		$$ = asmstmt($3, $5, $7, Z);
	}
|	LASM '(' string ':' asmops ':' asmops ':' asmclob ')' ';'
	{
		$$ = asmstmt($3, $5, $7, $9);
	}

asmops:
	{
		$$ = Z;
	}
|	asmopl

asmopl:
	asmop
	{
		$$ = new(OLIST, $1, Z);
	}
|	asmopl ',' asmop
	{
		$$ = asmappend($1, $3);
	}

asmop:
	string '(' cexpr ')'
	{
		$$ = asmoperand(S, $1, $3);
	}
|	'[' ltag ']' string '(' cexpr ')'
	{
		$$ = asmoperand($2, $4, $6);
	}

asmclob:
	{
		$$ = Z;
	}
|	asmclobl

asmclobl:
	string
	{
		$$ = new(OLIST, $1, Z);
	}
|	asmclobl ',' string
	{
		$$ = asmappend($1, $3);
	}

zcexpr:
	{
		$$ = Z;
	}
|	cexpr

zexpr:
	{
		$$ = Z;
	}
|	lexpr

lexpr:
	expr
	{
		$$ = new(OCAST, $1, Z);
		$$->type = types[TLONG];
	}

cexpr:
	expr
|	cexpr ',' cexpr
	{
		$$ = new(OCOMMA, $1, $3);
	}

expr:
	xuexpr
|	expr '*' expr
	{
		$$ = new(OMUL, $1, $3);
	}
|	expr '/' expr
	{
		$$ = new(ODIV, $1, $3);
	}
|	expr '%' expr
	{
		$$ = new(OMOD, $1, $3);
	}
|	expr '+' expr
	{
		$$ = new(OADD, $1, $3);
	}
|	expr '-' expr
	{
		$$ = new(OSUB, $1, $3);
	}
|	expr LRSH expr
	{
		$$ = new(OASHR, $1, $3);
	}
|	expr LLSH expr
	{
		$$ = new(OASHL, $1, $3);
	}
|	expr '<' expr
	{
		$$ = new(OLT, $1, $3);
	}
|	expr '>' expr
	{
		$$ = new(OGT, $1, $3);
	}
|	expr LLE expr
	{
		$$ = new(OLE, $1, $3);
	}
|	expr LGE expr
	{
		$$ = new(OGE, $1, $3);
	}
|	expr LEQ expr
	{
		$$ = new(OEQ, $1, $3);
	}
|	expr LNE expr
	{
		$$ = new(ONE, $1, $3);
	}
|	expr '&' expr
	{
		$$ = new(OAND, $1, $3);
	}
|	expr '^' expr
	{
		$$ = new(OXOR, $1, $3);
	}
|	expr '|' expr
	{
		$$ = new(OOR, $1, $3);
	}
|	expr LANDAND expr
	{
		$$ = new(OANDAND, $1, $3);
	}
|	expr LOROR expr
	{
		$$ = new(OOROR, $1, $3);
	}
|	expr '?' cexpr ':' expr
	{
		$$ = new(OCOND, $1, new(OLIST, $3, $5));
	}
|	expr '=' expr
	{
		$$ = new(OAS, $1, $3);
	}
|	expr LPE expr
	{
		$$ = new(OASADD, $1, $3);
	}
|	expr LME expr
	{
		$$ = new(OASSUB, $1, $3);
	}
|	expr LMLE expr
	{
		$$ = new(OASMUL, $1, $3);
	}
|	expr LDVE expr
	{
		$$ = new(OASDIV, $1, $3);
	}
|	expr LMDE expr
	{
		$$ = new(OASMOD, $1, $3);
	}
|	expr LLSHE expr
	{
		$$ = new(OASASHL, $1, $3);
	}
|	expr LRSHE expr
	{
		$$ = new(OASASHR, $1, $3);
	}
|	expr LANDE expr
	{
		$$ = new(OASAND, $1, $3);
	}
|	expr LXORE expr
	{
		$$ = new(OASXOR, $1, $3);
	}
|	expr LORE expr
	{
		$$ = new(OASOR, $1, $3);
	}

xuexpr:
	uexpr
|	'(' tlist abdecor ')' xuexpr
	{
		$$ = new(OCAST, $5, Z);
		dodecl(NODECL, CXXX, $2, $3);
		$$->type = lastdcl;
		$$->xcast = 1;
	}
|	'(' tlist abdecor ')' '{' ilist '}'
	{
		/* C99 compound literal (§6.5.2.5).
		 * dodecl resolves tlist+abdecor into lastdcl as usual;
		 * compoundlit() allocates a hidden auto and calls doinit(). */
		dodecl(NODECL, CXXX, $2, $3);
		$$ = compoundlit(lastdcl, new(OINIT, invert($6), Z));
	}
|	'(' tlist abdecor ')' '{' ilist ',' '}'
	{
		/* trailing-comma variant */
		dodecl(NODECL, CXXX, $2, $3);
		$$ = compoundlit(lastdcl, new(OINIT, invert($6), Z));
	}

uexpr:
	pexpr
|	'*' xuexpr
	{
		$$ = new(OIND, $2, Z);
	}
|	'&' xuexpr
	{
		$$ = new(OADDR, $2, Z);
	}
|	'+' xuexpr
	{
		$$ = new(OPOS, $2, Z);
	}
|	'-' xuexpr
	{
		$$ = new(ONEG, $2, Z);
	}
|	'!' xuexpr
	{
		$$ = new(ONOT, $2, Z);
	}
|	'~' xuexpr
	{
		$$ = new(OCOM, $2, Z);
	}
|	LPP xuexpr
	{
		$$ = new(OPREINC, $2, Z);
	}
|	LMM xuexpr
	{
		$$ = new(OPREDEC, $2, Z);
	}
|	LSIZEOF uexpr
	{
		$$ = new(OSIZE, $2, Z);
	}
|	LSIGNOF uexpr
	{
		$$ = new(OSIGN, $2, Z);
	}
|	LALIGNOF uexpr
	{
		/* _Alignof(expr): alignment of the expression's type */
		$$ = new(OALIGNOF, $2, Z);
	}

pexpr:
	'(' cexpr ')'
	{
		$$ = $2;
	}
|	LNULLPTR
	{
		/* C23 nullptr: null pointer constant of type void* */
		$$ = new(OCONST, Z, Z);
		$$->type = types[TIND];
		$$->vconst = 0;
		$$->cstring = "nullptr";
	}
|	LSIZEOF '(' tlist abdecor ')'
	{
		Node *vp;

		vp = vlapend;
		vlapend = Z;
		vlaexpr = 1;
		$$ = new(OSIZE, Z, Z);
		dodecl(NODECL, CXXX, $3, $4);
		$$->type = lastdcl;
		vlaexpr = 0;
		if(vlapend != Z)
			$$ = new(OCOMMA, vlapend, $$);
		vlapend = vp;
	}
|	LSIGNOF '(' tlist abdecor ')'
	{
		$$ = new(OSIGN, Z, Z);
		dodecl(NODECL, CXXX, $3, $4);
		$$->type = lastdcl;
	}
|	LALIGNOF '(' tlist abdecor ')'
	{
		/* _Alignof(type-name): alignment requirement of type */
		$$ = new(OALIGNOF, Z, Z);
		dodecl(NODECL, CXXX, $3, $4);
		$$->type = lastdcl;
	}
|	LBCOMPAT '(' btype ',' btype ')'
	{
		Type *t1, *t2;

		/* __builtin_types_compatible_p(type, type) */
		t1 = $3;
		t2 = $5;
		$$ = new(OCONST, Z, Z);
		$$->type = types[TINT];
		$$->vconst = t1 != T && t2 != T && sametype(t1, t2) && !(t1->isbool ^ t2->isbool);
	}
|	LBOFFSETOF '(' btype ',' boffset ')'
	{
		Node *p;

		/* __builtin_offsetof(type, member): &((type*)0)->member */
		for(p = $5; p->left != Z; p = p->left)
			;
		p->op = OIND;
		p->left = new(OCAST, new(OCONST, Z, Z), Z);
		p->left->type = typ(TIND, $3);
		p->left->left->type = types[TINT];
		p->left->left->vconst = 0;
		$$ = new(OCAST, new(OADDR, $5, Z), Z);
		$$->type = types[TIND]->width == 8? types[TUVLONG]: types[TULONG];
	}
|	LGENERIC '(' expr ',' generic_assoc_list ')'
	{
		/*
		 * C11 _Generic: resolve at compile time.
		 * complex() the controlling expr to get its type,
		 * apply lvalue conversion, then walk the association
		 * list to find the matching branch.
		 */
		complex($3);
		$$ = generic_select($3, $5);
		if($$ == Z) {
			diag($3, "_Generic: no matching association for type %T",
			     $3->type);
			$$ = $3;
		}
	}
|	pexpr '(' zelist ')'
	{
		/* as with gcc: any `alloca' but a static one is the compiler's */
		if($1->op == ONAME && $3 != Z
		&& ($1->class == CEXTERN || $1->class == CGLOBL)
		&& gdynstk != nil && strcmp($1->sym->name, "alloca") == 0) {
			$$ = allocanode($3);
		} else if($1->op == ONAME && $3 != Z && strcmp($1->sym->name, "__builtin_alloca") == 0) {
			$$ = allocanode($3);
		} else {
			$$ = new(OFUNC, $1, Z);
			if($1->op == ONAME)
			if($1->type == T && !isbuiltin($1->sym->name))
				dodecl(xdecl, CXXX, types[TINT], $$);
			$$->right = invert($3);
		}
	}
|	pexpr '[' cexpr ']'
	{
		$$ = new(OIND, new(OADD, $1, $3), Z);
	}
|	pexpr LMG ltag
	{
		$$ = new(ODOT, new(OIND, $1, Z), Z);
		$$->sym = $3;
	}
|	pexpr '.' ltag
	{
		$$ = new(ODOT, $1, Z);
		$$->sym = $3;
	}
|	pexpr LPP
	{
		$$ = new(OPOSTINC, $1, Z);
	}
|	pexpr LMM
	{
		$$ = new(OPOSTDEC, $1, Z);
	}
|	name
|	LCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TINT];
		$$->vconst = $1;
		$$->cstring = strdup(symb);
	}
|	LLCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TLONG];
		$$->vconst = $1;
		$$->cstring = strdup(symb);
	}
|	LUCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TUINT];
		$$->vconst = $1;
		$$->cstring = strdup(symb);
	}
|	LULCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TULONG];
		$$->vconst = $1;
		$$->cstring = strdup(symb);
	}
|	LDCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TDOUBLE];
		$$->fconst = $1;
		$$->cstring = strdup(symb);
	}
|	LFCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TFLOAT];
		$$->fconst = $1;
		$$->cstring = strdup(symb);
	}
|	LVLCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TVLONG];
		$$->vconst = $1;
		$$->cstring = strdup(symb);
	}
|	LUVLCONST
	{
		$$ = new(OCONST, Z, Z);
		$$->type = types[TUVLONG];
		$$->vconst = $1;
		$$->cstring = strdup(symb);
	}
|	string
|	lstring

string:
	LSTRING
	{
		$$ = new(OSTRING, Z, Z);
		$$->type = typ(TARRAY, types[TCHAR]);
		$$->type->width = $1.l + 1;
		$$->cstring = $1.s;
		$$->sym = symstring;
		$$->etype = TARRAY;
		$$->class = CSTATIC;
	}
|	string LSTRING
	{
		char *s;
		int n;

		n = $1->type->width - 1;
		s = alloc(n+$2.l+MAXALIGN);

		memcpy(s, $1->cstring, n);
		memcpy(s+n, $2.s, $2.l);
		s[n+$2.l] = 0;

		$$ = $1;
		$$->type->width += $2.l;
		$$->cstring = s;
	}

lstring:
	LLSTRING
	{
		$$ = new(OLSTRING, Z, Z);
		$$->type = typ(TARRAY, types[TRUNE]);
		$$->type->width = $1.l + sizeof(Rune);
		$$->rstring = (Rune*)$1.s;
		$$->sym = symstring;
		$$->etype = TARRAY;
		$$->class = CSTATIC;
	}
|	lstring LLSTRING
	{
		char *s;
		int n;

		n = $1->type->width - sizeof(Rune);
		s = alloc(n+$2.l+MAXALIGN);

		memcpy(s, $1->rstring, n);
		memcpy(s+n, $2.s, $2.l);
		*(Rune*)(s+n+$2.l) = 0;

		$$ = $1;
		$$->type->width += $2.l;
		$$->rstring = (Rune*)s;
	}

zelist:
	{
		$$ = Z;
	}
|	elist

elist:
	expr
|	elist ',' elist
	{
		$$ = new(OLIST, $1, $3);
	}

sbody:
	'{'
	{
		$<tyty>$.t1 = strf;
		$<tyty>$.t2 = strl;
		$<tyty>$.t4 = strpad;
		$<tyty>$.t3 = lasttype;
		$<tyty>$.c = lastclass;
		strf = T;
		strl = T;
		strpad = T;
		lastbit = 0;
		firstbit = 1;
		lastclass = CXXX;
		lasttype = T;
	}
	edecl '}'
	{
		$$ = strf;
		strf = $<tyty>2.t1;
		strl = $<tyty>2.t2;
		strpad = $<tyty>2.t4;
		lasttype = $<tyty>2.t3;
		lastclass = $<tyty>2.c;
	}

zctlist:
	{
		lastclass = CXXX;
		lasttype = types[TINT];
		lastinline = 0;
	}
|	ctlist

types:
	complex
	{
		$$.t = $1;
		$$.c = CXXX;
		$$.inl = 0;
	}
|	tname
	{
		$$.t = simplet($1);
		$$.c = CXXX;
		$$.inl = 0;
	}
|	gcnlist
	{
		$$.t = simplet($1);
		$$.c = simplec($1);
		$$.t = garbt($$.t, $1);
		$$.inl = ($1.class & BINLINE) != 0;
	}
|	complex gctnlist
	{
		$$.t = $1;
		$$.c = simplec($2);
		$$.t = garbt($$.t, $2);
		if($2.type)
			diag(Z, "duplicate types given: %T and %Q", $1, $2);
		$$.inl = ($2.class & BINLINE) != 0;
	}
|	tname gctnlist
	{
		$$.t = simplet(typebitor($1, $2));
		$$.c = simplec($2);
		$$.t = garbt($$.t, $2);
		$$.inl = ($2.class & BINLINE) != 0;
	}
|	tname LCOMPLEXD
	{
		/* e.g. double _Complex after "double" reduced to tname */
		$$.t = types[TCDOUBLE];
		$$.c = CXXX;
		$$.inl = 0;
	}
|	tname LCOMPLEXF
	{
		$$.t = types[TCFLOAT];
		$$.c = CXXX;
		$$.inl = 0;
	}
|	tname gctnlist LCOMPLEXD
	{
		/* e.g. long double _Complex: tname=long, gctnlist=double, LCOMPLEXD */
		$$.t = types[TCDOUBLE];
		$$.c = simplec($2);
		$$.inl = ($2.class & BINLINE) != 0;
	}
|	tname gctnlist LCOMPLEXF
	{
		$$.t = types[TCFLOAT];
		$$.c = simplec($2);
		$$.inl = ($2.class & BINLINE) != 0;
	}
|	gcnlist complex zgnlist
	{
		$$.t = $2;
		$$.c = simplec($1);
		$$.t = garbt($$.t, typebitor($1, $3));
		$$.inl = ($1.class & BINLINE) != 0;
	}
|	gcnlist tname
	{
		$$.t = simplet($2);
		$$.c = simplec($1);
		$$.t = garbt($$.t, $1);
		$$.inl = ($1.class & BINLINE) != 0;
	}
|	gcnlist tname gctnlist
	{
		$$.t = simplet(typebitor($2, $3));
		$$.c = simplec(typebitor($1, $3));
		$$.t = garbt($$.t, typebitor($1, $3));
		$$.inl = (($1.class|$3.class) & BINLINE) != 0;
	}
|	gcnlist tname gctnlist LCOMPLEXD
	{
		$$.t = types[TCDOUBLE];
		$$.c = simplec(typebitor($1, $3));
		$$.inl = (($1.class|$3.class) & BINLINE) != 0;
	}
|	gcnlist tname gctnlist LCOMPLEXF
	{
		$$.t = types[TCFLOAT];
		$$.c = simplec(typebitor($1, $3));
		$$.inl = (($1.class|$3.class) & BINLINE) != 0;
	}
|	gcnlist tname LCOMPLEXD
	{
		$$.t = types[TCDOUBLE];
		$$.c = simplec($1);
		$$.inl = ($1.class & BINLINE) != 0;
	}
|	gcnlist tname LCOMPLEXF
	{
		$$.t = types[TCFLOAT];
		$$.c = simplec($1);
		$$.inl = ($1.class & BINLINE) != 0;
	}

tlist:
	types
	{
		$$ = $1.t;
		if($1.c != CXXX)
			diag(Z, "illegal combination of class 4: %s", cnames[$1.c]);
	}

ctlist:
	types
	{
		lasttype = $1.t;
		lastclass = $1.c;
		lastinline = $1.inl;
	}

complex:
	/*
	 * bool/_Bool. In "complex" rather than "tname" because that rule
	 * yields a bit in a type mask, and the mask has no spare bit --
	 * BNORET is already 1<<31 in a 32-bit long. "complex" hands back
	 * a Type* directly, which is what typebool needs to be: unsigned
	 * char's representation under a distinct identity, so com.c can
	 * give conversions to it C99 6.3.1.2's meaning.
	 */
	LBOOL
	{
		$$ = typebool;
	}
|	LSTRUCT ltag
	{
		dotag($2, TSTRUCT, 0);
		$$ = $2->suetag;
	}
|	LSTRUCT ltag
	{
		dotag($2, TSTRUCT, autobn);
	}
	sbody
	{
		$$ = $2->suetag;
		if($$->link != T)
			diag(Z, "redeclare tag: %s", $2->name);
		$$->link = $4;
		sualign($$);
	}
|	LSTRUCT sbody
	{
		taggen++;
		sprint(symb, "_%d_", taggen);
		$$ = dotag(lookup(), TSTRUCT, autobn);
		$$->link = $2;
		sualign($$);
	}
|	LUNION ltag
	{
		dotag($2, TUNION, 0);
		$$ = $2->suetag;
	}
|	LUNION ltag
	{
		dotag($2, TUNION, autobn);
	}
	sbody
	{
		$$ = $2->suetag;
		if($$->link != T)
			diag(Z, "redeclare tag: %s", $2->name);
		$$->link = $4;
		sualign($$);
	}
|	LUNION sbody
	{
		taggen++;
		sprint(symb, "_%d_", taggen);
		$$ = dotag(lookup(), TUNION, autobn);
		$$->link = $2;
		sualign($$);
	}
|	LENUM ltag
	{
		dotag($2, TENUM, 0);
		$$ = $2->suetag;
		if($$->link == T) {
			$$->link = types[TINT];
			$$->garb |= GINCOMPLETE;
		}
		$$ = $$->link;
	}
|	LENUM ltag
	{
		dotag($2, TENUM, autobn);
	}
	'{'
	{
		en.tenum = T;
		en.cenum = T;
		en.negenum = 0;
	}
	enum '}'
	{
		$$ = $2->suetag;
		if($$->link != T && !($$->garb & GINCOMPLETE))
			diag(Z, "redeclare tag: %s", $2->name);
		$$->garb &= ~GINCOMPLETE;
		if(en.tenum == T) {
			diag(Z, "enum type ambiguous: %s", $2->name);
			en.tenum = types[TINT];
		}
		$$->link = enumtype();
		$$ = $$->link;
	}
|	LENUM '{'
	{
		en.tenum = T;
		en.cenum = T;
		en.negenum = 0;
	}
	enum '}'
	{
		$$ = enumtype();
	}
|	LTYPE
	{
		$$ = tcopy($1->type);
	}
|	LCOMPLEX
	{
		/* bare _Complex defaults to _Complex double */
		$$ = types[TCDOUBLE];
	}
|	LCOMPLEX LDOUBLE
	{
		$$ = types[TCDOUBLE];
	}
|	LCOMPLEX LFLOAT
	{
		$$ = types[TCFLOAT];
	}
|	LCOMPLEX LINT
	{
		/* _Complex int -> _Complex double */
		$$ = types[TCDOUBLE];
	}
|	LCOMPLEXF
	{
		/* float _Complex, combined by lexer */
		$$ = types[TCFLOAT];
	}
|	LCOMPLEXD
	{
		/* double _Complex, long _Complex, long double _Complex, combined by lexer */
		$$ = types[TCDOUBLE];
	}
|	LDOUBLE LCOMPLEXD
	{
		/* double _Complex where lasttok combined after parser read LDOUBLE */
		$$ = types[TCDOUBLE];
	}
|	LFLOAT LCOMPLEXF
	{
		/* float _Complex where lasttok combined after parser read LFLOAT */
		$$ = types[TCFLOAT];
	}
|	LFLOAT LCOMPLEXD
	{
		/* float _Complex falling back to double complex */
		$$ = types[TCDOUBLE];
	}
|	LLONG LCOMPLEXD
	{
		/* long _Complex or long double _Complex */
		$$ = types[TCDOUBLE];
	}
|	LIMAGINARY
	{
		$$ = types[TCDOUBLE];
	}
|	LIMAGINARY LDOUBLE
	{
		$$ = types[TCDOUBLE];
	}
|	LIMAGINARY LFLOAT
	{
		$$ = types[TCFLOAT];
	}
|	LTYPEOF '(' cexpr ')'
	{
		/* typeof(expr) as type specifier: __typeof__(x) y;
		 * Evaluate the expression for its type, discard the value. */
		complex($3);
		$$ = $3->type != T ? $3->type : types[TINT];
		/* as with gcc: a copy of an atomic object is an ordinary one */
		if($$->garb & GATOMIC) {
			$$ = copytyp($$);
			$$->garb &= ~GATOMIC;
		}
	}
|	LATOMICT '(' tlist abdecor ')'
	{
		/* _Atomic(type) */
		dodecl(NODECL, CXXX, $3, $4);
		$$ = copytyp(lastdcl);
		$$->garb |= GATOMIC;
		atomseen = 1;
	}
|	LTYPEOF_UNQUAL '(' cexpr ')'
	{
		/* typeof_unqual(expr): strip const/volatile from top-level type. */
		complex($3);
		$$ = $3->type != T ? $3->type : types[TINT];
		if($$->garb & GQUAL) {
			$$ = copytyp($$);
			$$->garb &= ~GQUAL;
		}
	}
|	LTYPEOF '(' tlist abdecor ')'
	{
		/* typeof(type) as type specifier: __typeof__(int (*)(void)) fp;
		 * dodecl resolves tlist+abdecor into lastdcl. */
		dodecl(NODECL, CXXX, $3, $4);
		$$ = lastdcl;
	}
|	LTYPEOF_UNQUAL '(' tlist abdecor ')'
	{
		/* typeof_unqual(type): strip const/volatile. */
		dodecl(NODECL, CXXX, $3, $4);
		$$ = lastdcl;
		if($$->garb & GQUAL) {
			$$ = copytyp($$);
			$$->garb &= ~GQUAL;
		}
	}

gctnlist:
	gctname
|	gctnlist gctname
	{
		$$ = typebitor($1, $2);
	}

zgnlist:
	{
		$$ = (Spec){0, 0};
	}
|	zgnlist gname
	{
		$$ = typebitor($1, $2);
	}

gctname:
	tname
|	gname
|	cname

gcnlist:
	gcname
|	gcnlist gcname
	{
		$$ = typebitor($1, $2);
	}

gcname:
	gname
|	cname

enum:
	LNAME
	{
		doenum($1, Z);
	}
|	LNAME '=' expr
	{
		doenum($1, $3);
	}
|	enum ','
|	enum ',' enum

tname:	/* type words */
	LCHAR { $$ = (Spec){BCHAR, 0}; }
|	LSHORT { $$ = (Spec){BSHORT, 0}; }
|	LINT { $$ = (Spec){BINT, 0}; }
|	LLONG { $$ = (Spec){BLONG, 0}; }
|	LSIGNED { $$ = (Spec){BSIGNED, 0}; }
|	LUNSIGNED { $$ = (Spec){BUNSIGNED, 0}; }
|	LFLOAT { $$ = (Spec){BFLOAT, 0}; }
|	LDOUBLE { $$ = (Spec){BDOUBLE, 0}; }
|	LVOID { $$ = (Spec){BVOID, 0}; }

cname:	/* class words */
	LAUTO { $$ = (Spec){0, BAUTO}; }
|	LSTATIC { $$ = (Spec){0, BSTATIC}; }
|	LEXTERN { $$ = (Spec){0, BEXTERN}; }
|	LTYPEDEF { $$ = (Spec){0, BTYPEDEF}; }
|	LTYPESTR { $$ = (Spec){0, BTYPESTR}; }
|	LREGISTER { $$ = (Spec){0, BREGISTER}; }

gname:	/* garbage words */
	LCONSTNT { $$ = (Spec){0, BCONSTNT}; }
|	LVOLATILE { $$ = (Spec){0, BVOLATILE}; }
|	LATOMIC { $$ = (Spec){0, BATOMIC}; }
|	LRESTRICT { $$ = (Spec){0, 0}; }
|	LNORET { $$ = (Spec){0, BNORET}; }
|	LINLINE { $$ = (Spec){0, BINLINE}; }
|	LALIGNAS '(' cexpr ')'
	{
		/* _Alignas(constant-expression) */
		complex($3);
		if($3->op != OCONST)
			diag($3, "_Alignas: not a constant expression");
		else {
			long a = $3->vconst;
			if(a < 0 || (a & (a-1)) != 0)
				diag($3, "_Alignas: argument must be a power of 2");
			else if(a > 0)	/* 0 is allowed and does nothing */
				alignasval = a;
		}
		$$ = (Spec){0, 0};
	}
|	LALIGNAS '(' tlist abdecor ')'
	{
		/* _Alignas(type-name): same alignment as the given type */
		dodecl(NODECL, CXXX, $3, $4);
		/* align(1, T, Ael1) is the Alignof formula from com.c OALIGNOF */
		alignasval = align(1, lastdcl, Ael1);
		$$ = (Spec){0, 0};
	}

name:
	LNAME
	{
		$$ = new(ONAME, Z, Z);
		if($1->class == CLOCAL)
			$1 = mkstatic($1);
		$$->sym = $1;
		$$->type = $1->type;
		$$->etype = TVOID;
		if($$->type != T)
			$$->etype = $$->type->etype;
		$$->xoffset = $1->offset;
		$$->class = $1->class;
		$1->aused = 1;
		if($1->class == CAUTO && $1->type != T && $1->type->etype == TARRAY
		&& $1->type->vlaptr != Z) {
			*$$ = *$1->type->vlaptr;
			$$ = new(OIND, $$, Z);
		}
	}
tag:
	ltag
	{
		$$ = new(ONAME, Z, Z);
		$$->sym = $1;
		$$->type = $1->type;
		$$->etype = TVOID;
		if($$->type != T)
			$$->etype = $$->type->etype;
		$$->xoffset = $1->offset;
		$$->class = $1->class;
	}
btype:
	tlist abdecor
	{
		dodecl(NODECL, CXXX, $1, $2);
		$$ = lastdcl;
	}

boffset:
	ltag
	{
		$$ = new(ODOT, new(OXXX, Z, Z), Z);
		$$->sym = $1;
	}
|	boffset '.' ltag
	{
		$$ = new(ODOT, $1, Z);
		$$->sym = $3;
	}
|	boffset '[' cexpr ']'
	{
		$$ = new(OIND, new(OADD, $1, $3), Z);
	}

ltag:
	LNAME
|	LTYPE
/*
 * C11 §6.5.1.1 _Generic selection expression.
 *
 * _Generic(ctrl, type1: val1, ..., default: valn)
 *
 * The controlling expression is evaluated for its type only (like sizeof).
 * The matching association's value is the result; others are discarded.
 * We build the association list as OLIST of OCAST nodes:
 *   OCAST->type  = association type (T = null for default:)
 *   OCAST->left  = value expression
 *
 * The grammar action calls generic_select() to walk the list and
 * return the selected value node.  Non-selected nodes never reach tcom().
 */
generic_assoc_list:
	generic_assoc
|	generic_assoc_list ',' generic_assoc
	{
		$$ = new(OLIST, $1, $3);
	}

generic_assoc:
	tlist abdecor ':' expr
	{
		/*
		 * type-name : expression association.
		 * Pack as OCAST: type in ->type, value in ->left.
		 */
		Node *assoc;
		dodecl(NODECL, CXXX, $1, $2);
		assoc = new(OCAST, $4, Z);
		assoc->type = lastdcl;
		$$ = assoc;
	}
|	LDEFAULT ':' expr
	{
		/*
		 * default : expression association.
		 * type T (null) signals "default".
		 */
		Node *assoc;
		assoc = new(OCAST, $3, Z);
		assoc->type = T;
		$$ = assoc;
	}



%%

/*
 * generic_select: walk the _Generic association list and return the
 * value expression whose type matches the controlling expression's type.
 *
 * Association list is an OLIST tree of OCAST nodes:
 *   assoc->type  = type-name (T = default)
 *   assoc->left  = value expression
 *
 * Type matching follows C11 §6.5.1.1p2:
 *   - Qualified and unqualified versions of a type are compatible
 *     (garb qualifiers are stripped before comparison).
 *   - Array types decay to pointer types (lvalue conversion).
 *   - Function types decay to pointer-to-function.
 *   - At most one non-default association may match (we pick first).
 */
static Type*
generic_ctrl_type(Type *t)
{
	if(t == T)
		return T;
	/* array decay */
	if(t->etype == TARRAY)
		return typ(TIND, t->link);
	/* function decay */
	if(t->etype == TFUNC)
		return typ(TIND, t);
	/* strip qualifiers for matching */
	if(t->garb & GQUAL) {
		Type *u = copytyp(t);
		u->garb &= ~GQUAL;
		return u;
	}
	return t;
}

static Node*
generic_select(Node *ctrl, Node *list)
{
	Node *assoc, *deflt, *p;
	Type *ct;

	if(ctrl == Z || ctrl->type == T)
		return Z;

	ct = generic_ctrl_type(ctrl->type);
	deflt = Z;

	/* Walk OLIST tree (left-folded by the grammar) */
	p = list;
	for(;;) {
		if(p == Z)
			break;
		if(p->op == OLIST) {
			assoc = p->right;
			p = p->left;
		} else {
			assoc = p;
			p = Z;
		}
		if(assoc == Z || assoc->op != OCAST)
			continue;
		if(assoc->type == T) {
			/* default association */
			deflt = assoc->left;
			continue;
		}
		if(sametype(ct, assoc->type))
			return assoc->left;
		/* Also match with qualifiers stripped from assoc type */
		if(assoc->type->garb & GQUAL) {
			Type *u = copytyp(assoc->type);
			u->garb &= ~GQUAL;
			if(sametype(ct, u))
				return assoc->left;
		}
	}
	return deflt;
}

/*
 * dcl_ind_depth — count OIND (pointer declarator) levels in a declarator tree.
 *
 * Used by auto_deduct_type() to compensate for the TIND wrapping that
 * dodecl() will apply: if the declarator is "*p", dodecl wraps the base
 * type in one TIND, so we must strip one TIND from the initializer type.
 */
static int
dcl_ind_depth(Node *n)
{
	int d = 0;
	while(n != Z && n->op == OIND) {
		d++;
		n = n->left;
	}
	return d;
}

/*
 * auto_deduct_type — compute the base type to pass to dodecl() for
 * C23 auto type deduction (§6.7.10.2).
 *
 * initn  — initializer expression, already passed through complex()
 * xdcor  — the declarator tree (e.g., ONAME, or OIND over ONAME for "*p")
 *
 * The declarator may have N OIND levels; dodecl() will wrap the base type
 * with N TIND layers.  We strip N TIND layers from the initializer type so
 * the reconstructed type matches the initializer.
 *
 * Example: auto *p = ptr;  (ptr : int*)
 *   dcl_ind_depth(*p) = 1
 *   strip 1 TIND from int* → int
 *   dodecl wraps int with * → int*  ✓
 *
 * Top-level const/volatile qualifiers are stripped per C23 §6.7.10.2.
 */
static Type*
auto_deduct_type(Node *initn, Node *xdcor)
{
	Type *t;
	int depth, i;

	t = (initn->type != T) ? initn->type : types[TINT];
	/* array decay: T[] → T* (in case complex() left an array type) */
	if(t->etype == TARRAY)
		t = typ(TIND, t->link);
	/* strip top-level const/volatile per C23 §6.7.10.2 */
	if(t->garb & GQUAL) {
		t = copytyp(t);
		t->garb &= ~GQUAL;
	}
	/* strip TIND layers to match the declarator's pointer depth */
	depth = dcl_ind_depth(xdcor);
	for(i = 0; i < depth; i++) {
		if(t == T || t->etype != TIND) {
			diag(Z, "auto: pointer declarator depth exceeds initializer type");
			return types[TINT];
		}
		t = t->link;
	}
	return t;
}
