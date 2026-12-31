#include <u.h>
#include <libc.h>
#include <bio.h>
#include <mach.h>

/*
 * riscv64-specific debugger interface: rv64imafd, which is what jl makes,
 * and in ja's syntax: the destination last
 */
static	char*	riscvexcep(Map*, Rgetter);
static	int	riscvfoll(Map*, uvlong, Rgetter, uvlong*);
static	int	riscvinst(Map*, uvlong, char, char*, int);
static	int	riscvdas(Map*, uvlong, char*, int);
static	int	riscvinstlen(Map*, uvlong);

Machdata riscv64mach =
{
	{0x73, 0x00, 0x10, 0x00},	/* break point: EBREAK */
	4,		/* break point size */
	leswab,		/* short to local byte order */
	leswal,		/* long to local byte order */
	leswav,		/* vlong to local byte order */
	risctrace,	/* C traceback */
	riscframe,	/* Frame finder */
	riscvexcep,	/* print exception */
	0,		/* breakpoint fixup */
	leieeesftos,	/* single precision float printer */
	leieeedftos,	/* double precision float printer */
	riscvfoll,	/* following addresses */
	riscvinst,	/* print instruction */
	riscvdas,	/* dissembler */
	riscvinstlen,	/* instruction size */
};

typedef struct Instr Instr;
struct Instr
{
	Map	*map;
	uvlong	addr;
	u32int	w;
	int	op;	/* w[6:0] */
	int	rd;
	int	f3;
	int	rs1;
	int	rs2;
	int	f7;
	long	imm;	/* of the format that op has */
};

static char *excname[] =
{
	[0]	"instruction address misaligned",
	[1]	"instruction access fault",
	[2]	"illegal instruction",
	[3]	"breakpoint",
	[4]	"load address misaligned",
	[5]	"load access fault",
	[6]	"store address misaligned",
	[7]	"store access fault",
	[8]	"system call",
	[12]	"instruction page fault",
	[13]	"load page fault",
	[15]	"store page fault",
};

static char*
riscvexcep(Map *map, Rgetter rget)
{
	uvlong c;

	c = (*rget)(map, "CAUSE");
	if(c >> 63)
		return "interrupt";
	if(c < nelem(excname) && excname[c] != nil)
		return excname[c];
	return "bogus exception type";
}

static int
decode(Map *map, uvlong pc, Instr *i)
{
	ulong l;
	s32int w;

	if(get4(map, pc, &l) < 0){
		werrstr("can't read instruction: %r");
		return -1;
	}
	w = l;
	i->map = map;
	i->addr = pc;
	i->w = w;
	i->op = w & 0x7F;
	i->rd = (w>>7) & 31;
	i->f3 = (w>>12) & 7;
	i->rs1 = (w>>15) & 31;
	i->rs2 = (w>>20) & 31;
	i->f7 = (w>>25) & 0x7F;
	switch(i->op){
	case 0x37:	/* U */
	case 0x17:
		i->imm = w & ~0xFFF;
		break;
	case 0x6F:	/* J */
		i->imm = (w>>31)<<20 | (w & 0xFF000) | ((w>>20)&1)<<11 | ((w>>21)&0x3FF)<<1;
		break;
	case 0x63:	/* B */
		i->imm = (w>>31)<<12 | ((w>>7)&1)<<11 | ((w>>25)&0x3F)<<5 | ((w>>8)&0xF)<<1;
		break;
	case 0x23:	/* S */
	case 0x27:
		i->imm = (w>>25)<<5 | i->rd;
		break;
	default:	/* I */
		i->imm = w>>20;
		break;
	}
	return 0;
}

static char *branch[8] = {"BEQ", "BNE", nil, nil, "BLT", "BGE", "BLTU", "BGEU"};
static char *load[8] = {"MOVB", "MOVH", "MOVW", "MOV", "MOVBU", "MOVHU", "MOVWU", nil};
static char *store[8] = {"MOVB", "MOVH", "MOVW", "MOV"};
static char *alu[8] = {"ADD", "SLL", "SLT", "SLTU", "XOR", "SRL", "OR", "AND"};
static char *mul[8] = {"MUL", "MULH", "MULHSU", "MULHU", "DIV", "DIVU", "REM", "REMU"};
static char *csr[8] = {nil, "CSRRW", "CSRRS", "CSRRC", nil, "CSRRWI", "CSRRSI", "CSRRCI"};

static char*
amo(int f5)
{
	switch(f5){
	case 0:		return "AMOADD";
	case 1:		return "SWAP";
	case 2:		return "LR";
	case 3:		return "SC";
	case 4:		return "AMOXOR";
	case 8:		return "AMOOR";
	case 12:	return "AMOAND";
	case 16:	return "AMOMIN";
	case 20:	return "AMOMAX";
	case 24:	return "AMOMINU";
	case 28:	return "AMOMAXU";
	}
	return nil;
}

static char*
target(Instr *i, uvlong a, char *buf, int n)
{
	if(symoff(buf, n, a, CANY) == 0)
		snprint(buf, n, "%#llux", a);
	return buf;
}

/* off(R), with the name of what is there if it is an automatic or in SB */
static char*
mem(Instr *i, char *buf, int n)
{
	Symbol s;
	char *p, *e;

	p = buf;
	e = buf+n;
	if(i->rs1 == 2 && findsym(i->addr, CTEXT, &s)){
		Symbol f;

		if(findlocal(&s, ".frame", &f) && getauto(&s, f.value-i->imm, CAUTO, &f)){
			seprint(p, e, "%s-%ld(SP)", f.name, i->imm);
			return buf;
		}
	}
	if(i->rs1 == 3 && mach->sb != 0){
		p += symoff(p, n, mach->sb+i->imm, CANY);
		seprint(p, e, "(SB)");
		return buf;
	}
	seprint(p, e, "%ld(R%d)", i->imm, i->rs1);
	return buf;
}

static void
freg(Instr *i, char *buf, char *e)
{
	static char *arith[4] = {"ADD", "SUB", "MUL", "DIV"};
	static char *cmp[4] = {"FLE", "FLT", "FEQ"};
	static char *ints[4] = {"W", "WU", "V", "VU"};
	int f, d;

	f = i->f7>>2;
	d = (i->f7&3) == 1? 'D': 'F';
	switch(f){
	case 0: case 1: case 2: case 3:
		seprint(buf, e, "%s%c\tF%d,F%d,F%d", arith[f], d, i->rs2, i->rs1, i->rd);
		return;
	case 11:
		seprint(buf, e, "SQRT%c\tF%d,F%d", d, i->rs1, i->rd);
		return;
	case 4:
		if(i->rs1 == i->rs2 && i->f3 == 0)
			seprint(buf, e, "MOV%c\tF%d,F%d", d, i->rs1, i->rd);
		else if(i->rs1 == i->rs2 && i->f3 == 1)
			seprint(buf, e, "NEG%c\tF%d,F%d", d, i->rs1, i->rd);
		else if(i->rs1 == i->rs2 && i->f3 == 2)
			seprint(buf, e, "ABS%c\tF%d,F%d", d, i->rs1, i->rd);
		else
			seprint(buf, e, "FSGNJ%d%c\tF%d,F%d,F%d", i->f3, d, i->rs2, i->rs1, i->rd);
		return;
	case 5:
		seprint(buf, e, "%s%c\tF%d,F%d,F%d", i->f3? "FMAX": "FMIN", d, i->rs2, i->rs1, i->rd);
		return;
	case 8:
		seprint(buf, e, "MOV%c%c\tF%d,F%d", i->rs2 == 1? 'D': 'F', d, i->rs1, i->rd);
		return;
	case 20:
		if(i->f3 > 2)
			break;
		seprint(buf, e, "%s%c\tF%d,F%d,R%d", cmp[i->f3], d, i->rs2, i->rs1, i->rd);
		return;
	case 24:
		seprint(buf, e, "MOV%c%s\t%d,F%d,R%d", d, ints[i->rs2&3], i->f3, i->rs1, i->rd);
		return;
	case 26:
		seprint(buf, e, "MOV%s%c\tR%d,F%d", ints[i->rs2&3], d, i->rs1, i->rd);
		return;
	case 28:
		if(i->f3 == 0)
			seprint(buf, e, "MOV%s\tF%d,R%d", d == 'D'? "": "W", i->rs1, i->rd);
		else
			seprint(buf, e, "FCLASS%c\tF%d,R%d", d, i->rs1, i->rd);
		return;
	case 30:
		seprint(buf, e, "MOV%s\tR%d,F%d", d == 'D'? "": "W", i->rs1, i->rd);
		return;
	}
	seprint(buf, e, "WORD\t$%#ux", i->w);
}

static int
riscvinst(Map *map, uvlong pc, char, char *buf, int n)
{
	Instr in, *i;
	char sym[128], *e, *w, *o;

	i = &in;
	if(decode(map, pc, i) < 0)
		return -1;
	e = buf+n;
	w = i->op == 0x1B || i->op == 0x3B? "W": "";
	switch(i->op){
	case 0x37:
		seprint(buf, e, "LUI\t$%#ux,R%d", i->w>>12, i->rd);
		return 4;
	case 0x17:
		seprint(buf, e, "AUIPC\t$%#llux,R%d", pc+i->imm, i->rd);
		return 4;
	case 0x6F:
		target(i, pc+i->imm, sym, sizeof sym);
		if(i->rd == 0)
			seprint(buf, e, "JMP\t%s", sym);
		else
			seprint(buf, e, "JAL\tR%d,%s", i->rd, sym);
		return 4;
	case 0x67:
		if(i->rd == 0 && i->rs1 == 1 && i->imm == 0)
			seprint(buf, e, "RET");
		else if(i->rd == 0)
			seprint(buf, e, "JMP\t%ld(R%d)", i->imm, i->rs1);
		else
			seprint(buf, e, "JAL\tR%d,%ld(R%d)", i->rd, i->imm, i->rs1);
		return 4;
	case 0x63:
		if((o = branch[i->f3]) == nil)
			break;
		target(i, pc+i->imm, sym, sizeof sym);
		if(i->rs2 == 0)
			seprint(buf, e, "%s\tR%d,%s", o, i->rs1, sym);
		else
			seprint(buf, e, "%s\tR%d,R%d,%s", o, i->rs2, i->rs1, sym);
		return 4;
	case 0x03:
		if((o = load[i->f3]) == nil)
			break;
		seprint(buf, e, "%s\t%s,R%d", o, mem(i, sym, sizeof sym), i->rd);
		return 4;
	case 0x07:
		seprint(buf, e, "MOV%c\t%s,F%d", i->f3 == 3? 'D': 'F', mem(i, sym, sizeof sym), i->rd);
		return 4;
	case 0x23:
		if((o = store[i->f3]) == nil)
			break;
		seprint(buf, e, "%s\tR%d,%s", o, i->rs2, mem(i, sym, sizeof sym));
		return 4;
	case 0x27:
		seprint(buf, e, "MOV%c\tF%d,%s", i->f3 == 3? 'D': 'F', i->rs2, mem(i, sym, sizeof sym));
		return 4;
	case 0x13:
	case 0x1B:
		o = alu[i->f3];
		if(i->f3 == 5 && (i->imm & 0x400))
			o = "SRA";
		if(i->f3 == 5 || i->f3 == 1)
			i->imm &= 0x3F;
		if(i->f3 == 0 && i->imm == 0 && i->op == 0x13)
			seprint(buf, e, "MOV\tR%d,R%d", i->rs1, i->rd);
		else if(i->f3 == 0 && i->rs1 == 0)
			seprint(buf, e, "MOV%s\t$%ld,R%d", w, i->imm, i->rd);
		else
			seprint(buf, e, "%s%s\t$%ld,R%d,R%d", o, w, i->imm, i->rs1, i->rd);
		return 4;
	case 0x33:
	case 0x3B:
		if(i->f7 == 1)
			o = mul[i->f3];
		else if(i->f7 == 0x20 && i->f3 == 0)
			o = "SUB";
		else if(i->f7 == 0x20 && i->f3 == 5)
			o = "SRA";
		else if(i->f7 == 0)
			o = alu[i->f3];
		else
			break;
		seprint(buf, e, "%s%s\tR%d,R%d,R%d", o, w, i->rs2, i->rs1, i->rd);
		return 4;
	case 0x2F:
		if((o = amo(i->f7>>2)) == nil)
			break;
		seprint(buf, e, "%s_%c\tR%d,R%d,R%d", o, i->f3 == 3? 'D': 'W', i->rs2, i->rs1, i->rd);
		return 4;
	case 0x0F:
		seprint(buf, e, i->f3 == 1? "FENCE_I": "FENCE");
		return 4;
	case 0x43:
	case 0x47:
	case 0x4B:
	case 0x4F:
		seprint(buf, e, "F%s%s%c\tF%d,F%d,F%d,F%d", i->op >= 0x4B? "N": "",
			i->op == 0x43 || i->op == 0x4F? "MADD": "MSUB",
			(i->f7&3) == 1? 'D': 'F', i->rs1, i->rs2, i->f7>>2, i->rd);
		return 4;
	case 0x53:
		freg(i, buf, e);
		return 4;
	case 0x73:
		if(i->w == 0x73)
			seprint(buf, e, "ECALL");
		else if(i->w == 0x100073)
			seprint(buf, e, "EBREAK");
		else if((o = csr[i->f3]) != nil)
			seprint(buf, e, "%s\tCSR(%#lux),%c%d,R%d", o, i->imm & 0xFFF,
				i->f3 > 4? '$': 'R', i->rs1, i->rd);
		else
			break;
		return 4;
	}
	seprint(buf, e, "WORD\t$%#ux", i->w);
	return 4;
}

static int
riscvdas(Map *map, uvlong pc, char *buf, int n)
{
	Instr i;

	if(decode(map, pc, &i) < 0)
		return -1;
	if(n > 8)
		buf = _hexify(buf, i.w, 7);
	*buf = 0;
	return 4;
}

static int
riscvinstlen(Map*, uvlong)
{
	return 4;
}

static uvlong
reg(Instr *i, Rgetter rget, int r)
{
	char name[4];

	if(r == 0)
		return 0;
	snprint(name, sizeof name, "R%d", r);
	return (*rget)(i->map, name);
}

static int
riscvfoll(Map *map, uvlong pc, Rgetter rget, uvlong *foll)
{
	Instr i;
	uvlong a, b;
	int t;

	if(decode(map, pc, &i) < 0)
		return -1;
	foll[0] = pc+4;
	switch(i.op){
	case 0x6F:
		foll[0] = pc+i.imm;
		break;
	case 0x67:
		foll[0] = (reg(&i, rget, i.rs1)+i.imm) & ~1ULL;
		break;
	case 0x63:
		a = reg(&i, rget, i.rs1);
		b = reg(&i, rget, i.rs2);
		switch(i.f3 & 6){
		default:
			t = a == b;
			break;
		case 4:
			t = (vlong)a < (vlong)b;
			break;
		case 6:
			t = a < b;
			break;
		}
		if(t != (i.f3 & 1))
			foll[0] = pc+i.imm;
		break;
	}
	return 1;
}
