#include "gc.h"

/*
 * The assembler inside 6c and 8c, for GNU's asm statement: AT&T syntax to
 * machine code.  The other half, what an asm's operands are, is gasm.c.
 *
 * It writes bytes, not Plan 9's instructions: [68]l know no bswap, cmpxchg8b
 * or roundsd, and what they call by another name or in another order would
 * need a table as long as this one.  Only jumps and calls are left to the
 * linker.  asm-xcheck.sh compares what comes out with GNU as.
 *
 * Not here: AVX, MMX and 3DNow, .intel_syntax, macros, sections, and a
 * symbol as an operand (pass it as one of the asm statement's).
 * All that is unknown is an error.
 */

enum
{
	Mline	= 512,
	Mops	= 4,

	/* kinds of operand */
	Oreg	= 1,
	Oxmm,
	Ost,
	Oimm,
	Omem,
	Osym,

	/* kinds of instruction */
	Kzero	= 0,	/* the opcode is all of it */
	Kzerow,		/* the same with REX.W */
	Kalu,
	Kmov,
	Kmovabs,
	Ktest,
	Kxchg,
	Klea,
	Kun,		/* one r/m; b, w, l, q */
	Kimul,
	Kshift,
	Kshd,
	Kbt,
	Krm,		/* r/m to r; w, l, q */
	Kmr,		/* r to r/m; b, w, l, q */
	Kmem,		/* one m, no size */
	Kreg,		/* one r; w, l, q */
	Kbswap,
	Kext,		/* movz, movs; op, from, to */
	Kextn,		/* the same, the sizes are the operands' */
	Kset,
	Kcmov,
	Kjcc,
	Kjmp,
	Kcall,
	Kloop,
	Kpush,
	Kpop,
	Kstr,
	Kpfx,
	Kint,
	Kin,
	Kout,
	Ksse,		/* xmm/m to xmm */
	Kssest,		/* the same and back; n is the opcode of that */
	Ksto,		/* xmm to m */
	Kssei,		/* imm, xmm/m, xmm */
	Kpshift,	/* imm or xmm/m, xmm; n is the opcode of the first */
	Ktosse,		/* r/m to xmm; l, q */
	Kfromsse,	/* xmm/m to r; l, q */
	Kmask,		/* xmm to r */
	Kpins,		/* imm, r/m, xmm; n is REX.W */
	Kpext,		/* imm, xmm, r/m; n is REX.W */
	Kmovd,
	Kmovq,
	Kfmem,		/* x87, one m */
	Kfst,		/* x87, %st(i) or none, which is 1 */
	Kfst0,		/* the same, or %st(i), %st */
	Kfarith,	/* x87, %st(i),%st or %st,%st(i) */
	Kfstsw,
	Kmovbe,
	Kcrc,
};

typedef struct Ins Ins;
typedef struct Opnd Opnd;

struct Ins
{
	char	*name;
	uchar	kind;
	uchar	pfx;
	ulong	op;
	uchar	n;
};

struct Opnd
{
	uchar	kind;
	uchar	reg;
	uchar	size;		/* of a register */
	uchar	high;		/* %ah ... */
	uchar	seg;		/* prefix */
	uchar	star;
	uchar	scale;
	schar	base;		/* -1 is none */
	schar	index;
	vlong	val;
	char	sym[NSYMB];
};

static Ins ins[] =
{
	"add",	Kalu, 0, 0, 0,
	"or",	Kalu, 0, 0, 1,
	"adc",	Kalu, 0, 0, 2,
	"sbb",	Kalu, 0, 0, 3,
	"and",	Kalu, 0, 0, 4,
	"sub",	Kalu, 0, 0, 5,
	"xor",	Kalu, 0, 0, 6,
	"cmp",	Kalu, 0, 0, 7,
	"mov",	Kmov, 0, 0, 0,
	"movabs", Kmovabs, 0, 0, 0,
	"test",	Ktest, 0, 0, 0,
	"xchg",	Kxchg, 0, 0, 0,
	"lea",	Klea, 0, 0, 0,
	"not",	Kun, 0, 0xF6, 2,
	"neg",	Kun, 0, 0xF6, 3,
	"mul",	Kun, 0, 0xF6, 4,
	"imul",	Kimul, 0, 0xF6, 5,
	"div",	Kun, 0, 0xF6, 6,
	"idiv",	Kun, 0, 0xF6, 7,
	"inc",	Kun, 0, 0xFE, 0,
	"dec",	Kun, 0, 0xFE, 1,
	"rol",	Kshift, 0, 0, 0,
	"ror",	Kshift, 0, 0, 1,
	"rcl",	Kshift, 0, 0, 2,
	"rcr",	Kshift, 0, 0, 3,
	"shl",	Kshift, 0, 0, 4,
	"sal",	Kshift, 0, 0, 4,
	"shr",	Kshift, 0, 0, 5,
	"sar",	Kshift, 0, 0, 7,
	"shld",	Kshd, 0, 0x0FA4, 0,
	"shrd",	Kshd, 0, 0x0FAC, 0,
	"bt",	Kbt, 0, 0x0FA3, 4,
	"bts",	Kbt, 0, 0x0FAB, 5,
	"btr",	Kbt, 0, 0x0FB3, 6,
	"btc",	Kbt, 0, 0x0FBB, 7,
	"bsf",	Krm, 0, 0x0FBC, 0,
	"bsr",	Krm, 0, 0x0FBD, 0,
	"tzcnt", Krm, 0xF3, 0x0FBC, 0,
	"lzcnt", Krm, 0xF3, 0x0FBD, 0,
	"popcnt", Krm, 0xF3, 0x0FB8, 0,
	"cmpxchg", Kmr, 0, 0x0FB0, 0,
	"xadd",	Kmr, 0, 0x0FC0, 0,
	"cmpxchg8b", Kmem, 0, 0x0FC7, 1,
	"cmpxchg16b", Kmem, 0x48, 0x0FC7, 1,
	"bswap", Kbswap, 0, 0, 0,
	"rdrand", Kreg, 0, 0x0FC7, 6,
	"rdseed", Kreg, 0, 0x0FC7, 7,
	"movbe", Kmovbe, 0, 0, 0,
	"crc32", Kcrc, 0, 0, 0,

	"movzb", Kextn, 0, 0x0FB6, 1,
	"movzw", Kextn, 0, 0x0FB6, 2,
	"movzx", Kextn, 0, 0x0FB6, 0,
	"movsx", Kextn, 0, 0x0FBE, 0,
	"movsbw", Kext, 0, 0x0FBE, 0x12,
	"movsbl", Kext, 0, 0x0FBE, 0x14,
	"movsbq", Kext, 0, 0x0FBE, 0x18,
	"movswl", Kext, 0, 0x0FBF, 0x24,
	"movswq", Kext, 0, 0x0FBF, 0x28,
	"movslq", Kext, 0, 0x63, 0x48,
	"movzbw", Kext, 0, 0x0FB6, 0x12,
	"movzbl", Kext, 0, 0x0FB6, 0x14,
	"movzbq", Kext, 0, 0x0FB6, 0x18,
	"movzwl", Kext, 0, 0x0FB7, 0x24,
	"movzwq", Kext, 0, 0x0FB7, 0x28,

	"jmp",	Kjmp, 0, 0, 4,
	"jmpq",	Kjmp, 0, 0, 4,
	"call",	Kcall, 0, 0, 2,
	"callq", Kcall, 0, 0, 2,
	"calll", Kcall, 0, 0, 2,
	"loopne", Kloop, 0, ALOOPNE, 0,
	"loopnz", Kloop, 0, ALOOPNE, 0,
	"loope", Kloop, 0, ALOOPEQ, 0,
	"loopz", Kloop, 0, ALOOPEQ, 0,
	"loop",	Kloop, 0, ALOOP, 0,
	"jrcxz", Kloop, 1, AJCXZ, 0,
	"jecxz", Kloop, 2, AJCXZ, 0,

	"push",	Kpush, 0, 0, 0,
	"pop",	Kpop, 0, 0, 0,
	"pushf", Kzero, 0, 0x9C, 0,
	"pushfq", Kzero, 1, 0x9C, 0,
	"pushfl", Kzero, 2, 0x9C, 0,
	"popf",	Kzero, 0, 0x9D, 0,
	"popfq", Kzero, 1, 0x9D, 0,
	"popfl", Kzero, 2, 0x9D, 0,
	"pusha", Kzero, 2, 0x60, 0,
	"pushal", Kzero, 2, 0x60, 0,
	"popa",	Kzero, 2, 0x61, 0,
	"popal", Kzero, 2, 0x61, 0,

	"movs",	Kstr, 0, 0xA4, 0,
	"cmps",	Kstr, 0, 0xA6, 0,
	"stos",	Kstr, 0, 0xAA, 0,
	"lods",	Kstr, 0, 0xAC, 0,
	"scas",	Kstr, 0, 0xAE, 0,

	"lock",	Kpfx, 0, 0xF0, 0,
	"rep",	Kpfx, 0, 0xF3, 0,
	"repe",	Kpfx, 0, 0xF3, 0,
	"repz",	Kpfx, 0, 0xF3, 0,
	"repne", Kpfx, 0, 0xF2, 0,
	"repnz", Kpfx, 0, 0xF2, 0,
	"notrack", Kpfx, 0, 0x3E, 0,

	"int",	Kint, 0, 0, 0,
	"in",	Kin, 0, 0xE4, 0,
	"out",	Kout, 0, 0xE6, 0,

	"cbtw",	Kzero, 0x66, 0x98, 0,
	"cbw",	Kzero, 0x66, 0x98, 0,
	"cwtl",	Kzero, 0, 0x98, 0,
	"cwde",	Kzero, 0, 0x98, 0,
	"cltq",	Kzerow, 0, 0x98, 0,
	"cdqe",	Kzerow, 0, 0x98, 0,
	"cwtd",	Kzero, 0x66, 0x99, 0,
	"cwd",	Kzero, 0x66, 0x99, 0,
	"cltd",	Kzero, 0, 0x99, 0,
	"cdq",	Kzero, 0, 0x99, 0,
	"cqto",	Kzerow, 0, 0x99, 0,
	"cqo",	Kzerow, 0, 0x99, 0,
	"cpuid", Kzero, 0, 0x0FA2, 0,
	"rdtsc", Kzero, 0, 0x0F31, 0,
	"rdtscp", Kzero, 0, 0x0F01F9, 0,
	"rdmsr", Kzero, 0, 0x0F32, 0,
	"wrmsr", Kzero, 0, 0x0F30, 0,
	"rdpmc", Kzero, 0, 0x0F33, 0,
	"xgetbv", Kzero, 0, 0x0F01D0, 0,
	"xsetbv", Kzero, 0, 0x0F01D1, 0,
	"syscall", Kzero, 1, 0x0F05, 0,
	"sysenter", Kzero, 0, 0x0F34, 0,
	"swapgs", Kzero, 1, 0x0F01F8, 0,
	"wbinvd", Kzero, 0, 0x0F09, 0,
	"ud2",	Kzero, 0, 0x0F0B, 0,
	"int3",	Kzero, 0, 0xCC, 0,
	"hlt",	Kzero, 0, 0xF4, 0,
	"nop",	Kzero, 0, 0x90, 0,
	"pause", Kzero, 0xF3, 0x90, 0,
	"ret",	Kzero, 0, 0xC3, 0,
	"retq",	Kzero, 1, 0xC3, 0,
	"leave", Kzero, 0, 0xC9, 0,
	"leaveq", Kzero, 1, 0xC9, 0,
	"cld",	Kzero, 0, 0xFC, 0,
	"std",	Kzero, 0, 0xFD, 0,
	"clc",	Kzero, 0, 0xF8, 0,
	"stc",	Kzero, 0, 0xF9, 0,
	"cmc",	Kzero, 0, 0xF5, 0,
	"cli",	Kzero, 0, 0xFA, 0,
	"sti",	Kzero, 0, 0xFB, 0,
	"sahf",	Kzero, 0, 0x9E, 0,
	"lahf",	Kzero, 0, 0x9F, 0,
	"emms",	Kzero, 0, 0x0F77, 0,
	"lfence", Kzero, 0, 0x0FAEE8, 0,
	"mfence", Kzero, 0, 0x0FAEF0, 0,
	"sfence", Kzero, 0, 0x0FAEF8, 0,
	"endbr64", Kzero, 0xF3, 0x0F1EFA, 0,
	"endbr32", Kzero, 0xF3, 0x0F1EFB, 0,

	"fxsave", Kmem, 0, 0x0FAE, 0,
	"fxrstor", Kmem, 0, 0x0FAE, 1,
	"ldmxcsr", Kmem, 0, 0x0FAE, 2,
	"stmxcsr", Kmem, 0, 0x0FAE, 3,
	"clflush", Kmem, 0, 0x0FAE, 7,
	"clflushopt", Kmem, 0x66, 0x0FAE, 7,
	"prefetchnta", Kmem, 0, 0x0F18, 0,
	"prefetcht0", Kmem, 0, 0x0F18, 1,
	"prefetcht1", Kmem, 0, 0x0F18, 2,
	"prefetcht2", Kmem, 0, 0x0F18, 3,
	"prefetchw", Kmem, 0, 0x0F0D, 1,
	"invlpg", Kmem, 0, 0x0F01, 7,

	"movaps", Kssest, 0, 0x0F28, 0x29,
	"movapd", Kssest, 0x66, 0x0F28, 0x29,
	"movups", Kssest, 0, 0x0F10, 0x11,
	"movupd", Kssest, 0x66, 0x0F10, 0x11,
	"movss", Kssest, 0xF3, 0x0F10, 0x11,
	"movsd", Kssest, 0xF2, 0x0F10, 0x11,
	"movdqa", Kssest, 0x66, 0x0F6F, 0x7F,
	"movdqu", Kssest, 0xF3, 0x0F6F, 0x7F,
	"movlps", Kssest, 0, 0x0F12, 0x13,
	"movlpd", Kssest, 0x66, 0x0F12, 0x13,
	"movhps", Kssest, 0, 0x0F16, 0x17,
	"movhpd", Kssest, 0x66, 0x0F16, 0x17,
	"movhlps", Ksse, 0, 0x0F12, 0,
	"movlhps", Ksse, 0, 0x0F16, 0,
	"movntps", Ksto, 0, 0x0F2B, 0,
	"movntpd", Ksto, 0x66, 0x0F2B, 0,
	"movntdq", Ksto, 0x66, 0x0FE7, 0,
	"lddqu", Ksse, 0xF2, 0x0FF0, 0,
	"movd",	Kmovd, 0, 0, 0,
	"movq",	Kmovq, 0, 0, 0,

	"sqrtps", Ksse, 0, 0x0F51, 0,
	"sqrtpd", Ksse, 0x66, 0x0F51, 0,
	"sqrtss", Ksse, 0xF3, 0x0F51, 0,
	"sqrtsd", Ksse, 0xF2, 0x0F51, 0,
	"rsqrtps", Ksse, 0, 0x0F52, 0,
	"rsqrtss", Ksse, 0xF3, 0x0F52, 0,
	"rcpps", Ksse, 0, 0x0F53, 0,
	"rcpss", Ksse, 0xF3, 0x0F53, 0,
	"andps", Ksse, 0, 0x0F54, 0,
	"andpd", Ksse, 0x66, 0x0F54, 0,
	"andnps", Ksse, 0, 0x0F55, 0,
	"andnpd", Ksse, 0x66, 0x0F55, 0,
	"orps",	Ksse, 0, 0x0F56, 0,
	"orpd",	Ksse, 0x66, 0x0F56, 0,
	"xorps", Ksse, 0, 0x0F57, 0,
	"xorpd", Ksse, 0x66, 0x0F57, 0,
	"addps", Ksse, 0, 0x0F58, 0,
	"addpd", Ksse, 0x66, 0x0F58, 0,
	"addss", Ksse, 0xF3, 0x0F58, 0,
	"addsd", Ksse, 0xF2, 0x0F58, 0,
	"mulps", Ksse, 0, 0x0F59, 0,
	"mulpd", Ksse, 0x66, 0x0F59, 0,
	"mulss", Ksse, 0xF3, 0x0F59, 0,
	"mulsd", Ksse, 0xF2, 0x0F59, 0,
	"subps", Ksse, 0, 0x0F5C, 0,
	"subpd", Ksse, 0x66, 0x0F5C, 0,
	"subss", Ksse, 0xF3, 0x0F5C, 0,
	"subsd", Ksse, 0xF2, 0x0F5C, 0,
	"minps", Ksse, 0, 0x0F5D, 0,
	"minpd", Ksse, 0x66, 0x0F5D, 0,
	"minss", Ksse, 0xF3, 0x0F5D, 0,
	"minsd", Ksse, 0xF2, 0x0F5D, 0,
	"divps", Ksse, 0, 0x0F5E, 0,
	"divpd", Ksse, 0x66, 0x0F5E, 0,
	"divss", Ksse, 0xF3, 0x0F5E, 0,
	"divsd", Ksse, 0xF2, 0x0F5E, 0,
	"maxps", Ksse, 0, 0x0F5F, 0,
	"maxpd", Ksse, 0x66, 0x0F5F, 0,
	"maxss", Ksse, 0xF3, 0x0F5F, 0,
	"maxsd", Ksse, 0xF2, 0x0F5F, 0,
	"ucomiss", Ksse, 0, 0x0F2E, 0,
	"ucomisd", Ksse, 0x66, 0x0F2E, 0,
	"comiss", Ksse, 0, 0x0F2F, 0,
	"comisd", Ksse, 0x66, 0x0F2F, 0,
	"unpcklps", Ksse, 0, 0x0F14, 0,
	"unpcklpd", Ksse, 0x66, 0x0F14, 0,
	"unpckhps", Ksse, 0, 0x0F15, 0,
	"unpckhpd", Ksse, 0x66, 0x0F15, 0,
	"haddpd", Ksse, 0x66, 0x0F7C, 0,
	"haddps", Ksse, 0xF2, 0x0F7C, 0,

	"cvtps2pd", Ksse, 0, 0x0F5A, 0,
	"cvtpd2ps", Ksse, 0x66, 0x0F5A, 0,
	"cvtss2sd", Ksse, 0xF3, 0x0F5A, 0,
	"cvtsd2ss", Ksse, 0xF2, 0x0F5A, 0,
	"cvtdq2ps", Ksse, 0, 0x0F5B, 0,
	"cvtps2dq", Ksse, 0x66, 0x0F5B, 0,
	"cvttps2dq", Ksse, 0xF3, 0x0F5B, 0,
	"cvtdq2pd", Ksse, 0xF3, 0x0FE6, 0,
	"cvttpd2dq", Ksse, 0x66, 0x0FE6, 0,
	"cvtpd2dq", Ksse, 0xF2, 0x0FE6, 0,
	"cvtsi2ss", Ktosse, 0xF3, 0x0F2A, 0,
	"cvtsi2sd", Ktosse, 0xF2, 0x0F2A, 0,
	"cvttss2si", Kfromsse, 0xF3, 0x0F2C, 0,
	"cvttsd2si", Kfromsse, 0xF2, 0x0F2C, 0,
	"cvtss2si", Kfromsse, 0xF3, 0x0F2D, 0,
	"cvtsd2si", Kfromsse, 0xF2, 0x0F2D, 0,
	"movmskps", Kmask, 0, 0x0F50, 0,
	"movmskpd", Kmask, 0x66, 0x0F50, 0,
	"pmovmskb", Kmask, 0x66, 0x0FD7, 0,

	"cmpps", Kssei, 0, 0x0FC2, 0,
	"cmppd", Kssei, 0x66, 0x0FC2, 0,
	"cmpss", Kssei, 0xF3, 0x0FC2, 0,
	"cmpsd", Kssei, 0xF2, 0x0FC2, 0,
	"shufps", Kssei, 0, 0x0FC6, 0,
	"shufpd", Kssei, 0x66, 0x0FC6, 0,
	"pshufd", Kssei, 0x66, 0x0F70, 0,
	"pshufhw", Kssei, 0xF3, 0x0F70, 0,
	"pshuflw", Kssei, 0xF2, 0x0F70, 0,
	"roundps", Kssei, 0x66, 0x0F3A08, 0,
	"roundpd", Kssei, 0x66, 0x0F3A09, 0,
	"roundss", Kssei, 0x66, 0x0F3A0A, 0,
	"roundsd", Kssei, 0x66, 0x0F3A0B, 0,
	"palignr", Kssei, 0x66, 0x0F3A0F, 0,
	"pclmulqdq", Kssei, 0x66, 0x0F3A44, 0,
	"aeskeygenassist", Kssei, 0x66, 0x0F3ADF, 0,
	"pinsrw", Kpins, 0x66, 0x0FC4, 0,
	"pinsrb", Kpins, 0x66, 0x0F3A20, 0,
	"pinsrd", Kpins, 0x66, 0x0F3A22, 0,
	"pinsrq", Kpins, 0x66, 0x0F3A22, 1,
	"pextrb", Kpext, 0x66, 0x0F3A14, 0,
	"pextrd", Kpext, 0x66, 0x0F3A16, 0,
	"pextrq", Kpext, 0x66, 0x0F3A16, 1,

	"punpcklbw", Ksse, 0x66, 0x0F60, 0,
	"punpcklwd", Ksse, 0x66, 0x0F61, 0,
	"punpckldq", Ksse, 0x66, 0x0F62, 0,
	"packsswb", Ksse, 0x66, 0x0F63, 0,
	"pcmpgtb", Ksse, 0x66, 0x0F64, 0,
	"pcmpgtw", Ksse, 0x66, 0x0F65, 0,
	"pcmpgtd", Ksse, 0x66, 0x0F66, 0,
	"packuswb", Ksse, 0x66, 0x0F67, 0,
	"punpckhbw", Ksse, 0x66, 0x0F68, 0,
	"punpckhwd", Ksse, 0x66, 0x0F69, 0,
	"punpckhdq", Ksse, 0x66, 0x0F6A, 0,
	"packssdw", Ksse, 0x66, 0x0F6B, 0,
	"punpcklqdq", Ksse, 0x66, 0x0F6C, 0,
	"punpckhqdq", Ksse, 0x66, 0x0F6D, 0,
	"pcmpeqb", Ksse, 0x66, 0x0F74, 0,
	"pcmpeqw", Ksse, 0x66, 0x0F75, 0,
	"pcmpeqd", Ksse, 0x66, 0x0F76, 0,
	"paddq", Ksse, 0x66, 0x0FD4, 0,
	"pmullw", Ksse, 0x66, 0x0FD5, 0,
	"psubusb", Ksse, 0x66, 0x0FD8, 0,
	"psubusw", Ksse, 0x66, 0x0FD9, 0,
	"pminub", Ksse, 0x66, 0x0FDA, 0,
	"pand",	Ksse, 0x66, 0x0FDB, 0,
	"paddusb", Ksse, 0x66, 0x0FDC, 0,
	"paddusw", Ksse, 0x66, 0x0FDD, 0,
	"pmaxub", Ksse, 0x66, 0x0FDE, 0,
	"pandn", Ksse, 0x66, 0x0FDF, 0,
	"pavgb", Ksse, 0x66, 0x0FE0, 0,
	"pavgw", Ksse, 0x66, 0x0FE3, 0,
	"pmulhuw", Ksse, 0x66, 0x0FE4, 0,
	"pmulhw", Ksse, 0x66, 0x0FE5, 0,
	"psubsb", Ksse, 0x66, 0x0FE8, 0,
	"psubsw", Ksse, 0x66, 0x0FE9, 0,
	"pminsw", Ksse, 0x66, 0x0FEA, 0,
	"por",	Ksse, 0x66, 0x0FEB, 0,
	"paddsb", Ksse, 0x66, 0x0FEC, 0,
	"paddsw", Ksse, 0x66, 0x0FED, 0,
	"pmaxsw", Ksse, 0x66, 0x0FEE, 0,
	"pxor",	Ksse, 0x66, 0x0FEF, 0,
	"pmuludq", Ksse, 0x66, 0x0FF4, 0,
	"pmaddwd", Ksse, 0x66, 0x0FF5, 0,
	"psadbw", Ksse, 0x66, 0x0FF6, 0,
	"psubb", Ksse, 0x66, 0x0FF8, 0,
	"psubw", Ksse, 0x66, 0x0FF9, 0,
	"psubd", Ksse, 0x66, 0x0FFA, 0,
	"psubq", Ksse, 0x66, 0x0FFB, 0,
	"paddb", Ksse, 0x66, 0x0FFC, 0,
	"paddw", Ksse, 0x66, 0x0FFD, 0,
	"paddd", Ksse, 0x66, 0x0FFE, 0,
	"pshufb", Ksse, 0x66, 0x0F3800, 0,
	"pmaddubsw", Ksse, 0x66, 0x0F3804, 0,
	"ptest", Ksse, 0x66, 0x0F3817, 0,
	"pabsb", Ksse, 0x66, 0x0F381C, 0,
	"pabsw", Ksse, 0x66, 0x0F381D, 0,
	"pabsd", Ksse, 0x66, 0x0F381E, 0,
	"pmulld", Ksse, 0x66, 0x0F3840, 0,
	"aesimc", Ksse, 0x66, 0x0F38DB, 0,
	"aesenc", Ksse, 0x66, 0x0F38DC, 0,
	"aesenclast", Ksse, 0x66, 0x0F38DD, 0,
	"aesdec", Ksse, 0x66, 0x0F38DE, 0,
	"aesdeclast", Ksse, 0x66, 0x0F38DF, 0,
	"psrlw", Kpshift, 0x71, 0x0FD1, 2,
	"psrld", Kpshift, 0x72, 0x0FD2, 2,
	"psrlq", Kpshift, 0x73, 0x0FD3, 2,
	"psraw", Kpshift, 0x71, 0x0FE1, 4,
	"psrad", Kpshift, 0x72, 0x0FE2, 4,
	"psllw", Kpshift, 0x71, 0x0FF1, 6,
	"pslld", Kpshift, 0x72, 0x0FF2, 6,
	"psllq", Kpshift, 0x73, 0x0FF3, 6,
	"psrldq", Kpshift, 0x73, 0, 3,
	"pslldq", Kpshift, 0x73, 0, 7,

	"flds",	Kfmem, 0, 0xD9, 0,
	"fldl",	Kfmem, 0, 0xDD, 0,
	"fldt",	Kfmem, 0, 0xDB, 5,
	"fsts",	Kfmem, 0, 0xD9, 2,
	"fstl",	Kfmem, 0, 0xDD, 2,
	"fstps", Kfmem, 0, 0xD9, 3,
	"fstpl", Kfmem, 0, 0xDD, 3,
	"fstpt", Kfmem, 0, 0xDB, 7,
	"filds", Kfmem, 0, 0xDF, 0,
	"fildl", Kfmem, 0, 0xDB, 0,
	"fildq", Kfmem, 0, 0xDF, 5,
	"fildll", Kfmem, 0, 0xDF, 5,
	"fists", Kfmem, 0, 0xDF, 2,
	"fistl", Kfmem, 0, 0xDB, 2,
	"fistps", Kfmem, 0, 0xDF, 3,
	"fistpl", Kfmem, 0, 0xDB, 3,
	"fistpq", Kfmem, 0, 0xDF, 7,
	"fistpll", Kfmem, 0, 0xDF, 7,
	"fldcw", Kfmem, 0, 0xD9, 5,
	"fnstcw", Kfmem, 0, 0xD9, 7,
	"fstcw", Kfmem, 0x9B, 0xD9, 7,
	"fldenv", Kfmem, 0, 0xD9, 4,
	"fnstenv", Kfmem, 0, 0xD9, 6,
	"fstenv", Kfmem, 0x9B, 0xD9, 6,
	"fnsave", Kfmem, 0, 0xDD, 6,
	"frstor", Kfmem, 0, 0xDD, 4,
	"fadds", Kfmem, 0, 0xD8, 0,
	"faddl", Kfmem, 0, 0xDC, 0,
	"fmuls", Kfmem, 0, 0xD8, 1,
	"fmull", Kfmem, 0, 0xDC, 1,
	"fcoms", Kfmem, 0, 0xD8, 2,
	"fcoml", Kfmem, 0, 0xDC, 2,
	"fcomps", Kfmem, 0, 0xD8, 3,
	"fcompl", Kfmem, 0, 0xDC, 3,
	"fsubs", Kfmem, 0, 0xD8, 4,
	"fsubl", Kfmem, 0, 0xDC, 4,
	"fsubrs", Kfmem, 0, 0xD8, 5,
	"fsubrl", Kfmem, 0, 0xDC, 5,
	"fdivs", Kfmem, 0, 0xD8, 6,
	"fdivl", Kfmem, 0, 0xDC, 6,
	"fdivrs", Kfmem, 0, 0xD8, 7,
	"fdivrl", Kfmem, 0, 0xDC, 7,
	"fnstsw", Kfstsw, 0, 0, 0,
	"fstsw", Kfstsw, 0x9B, 0, 0,

	"fld",	Kfst, 0, 0xD9C0, 0,
	"fst",	Kfst, 0, 0xDDD0, 0,
	"fstp",	Kfst, 0, 0xDDD8, 0,
	"fxch",	Kfst, 0, 0xD9C8, 1,
	"ffree", Kfst, 0, 0xDDC0, 0,
	"fucom", Kfst, 0, 0xDDE0, 1,
	"fucomp", Kfst, 0, 0xDDE8, 1,
	"fcom",	Kfst, 0, 0xD8D0, 1,
	"fcomp", Kfst, 0, 0xD8D8, 1,
	"fcomi", Kfst0, 0, 0xDBF0, 1,
	"fcomip", Kfst0, 0, 0xDFF0, 1,
	"fucomi", Kfst0, 0, 0xDBE8, 1,
	"fucomip", Kfst0, 0, 0xDFE8, 1,
	"faddp", Kfst0, 1, 0xDEC0, 1,
	"fmulp", Kfst0, 1, 0xDEC8, 1,
	"fsubp", Kfst0, 1, 0xDEE0, 1,
	"fsubrp", Kfst0, 1, 0xDEE8, 1,
	"fdivp", Kfst0, 1, 0xDEF0, 1,
	"fdivrp", Kfst0, 1, 0xDEF8, 1,
	"fadd",	Kfarith, 0, 0xD8C0, 0,
	"fmul",	Kfarith, 0, 0xD8C8, 0,
	"fsub",	Kfarith, 0, 0xD8E0, 0,
	"fsubr", Kfarith, 0, 0xD8E8, 0,
	"fdiv",	Kfarith, 0, 0xD8F0, 0,
	"fdivr", Kfarith, 0, 0xD8F8, 0,
	"fucompp", Kzero, 0, 0xDAE9, 0,
	"fcompp", Kzero, 0, 0xDED9, 0,
	"fnclex", Kzero, 0, 0xDBE2, 0,
	"fclex", Kzero, 0, 0x9BDBE2, 0,
	"fninit", Kzero, 0, 0xDBE3, 0,
	"finit", Kzero, 0, 0x9BDBE3, 0,
	"fwait", Kzero, 0, 0x9B, 0,
	"wait",	Kzero, 0, 0x9B, 0,
	"fnop",	Kzero, 0, 0xD9D0, 0,
	"fchs",	Kzero, 0, 0xD9E0, 0,
	"fabs",	Kzero, 0, 0xD9E1, 0,
	"ftst",	Kzero, 0, 0xD9E4, 0,
	"fxam",	Kzero, 0, 0xD9E5, 0,
	"fld1",	Kzero, 0, 0xD9E8, 0,
	"fldl2t", Kzero, 0, 0xD9E9, 0,
	"fldl2e", Kzero, 0, 0xD9EA, 0,
	"fldpi", Kzero, 0, 0xD9EB, 0,
	"fldlg2", Kzero, 0, 0xD9EC, 0,
	"fldln2", Kzero, 0, 0xD9ED, 0,
	"fldz",	Kzero, 0, 0xD9EE, 0,
	"f2xm1", Kzero, 0, 0xD9F0, 0,
	"fyl2x", Kzero, 0, 0xD9F1, 0,
	"fptan", Kzero, 0, 0xD9F2, 0,
	"fpatan", Kzero, 0, 0xD9F3, 0,
	"fxtract", Kzero, 0, 0xD9F4, 0,
	"fprem1", Kzero, 0, 0xD9F5, 0,
	"fdecstp", Kzero, 0, 0xD9F6, 0,
	"fincstp", Kzero, 0, 0xD9F7, 0,
	"fprem", Kzero, 0, 0xD9F8, 0,
	"fyl2xp1", Kzero, 0, 0xD9F9, 0,
	"fsqrt", Kzero, 0, 0xD9FA, 0,
	"fsincos", Kzero, 0, 0xD9FB, 0,
	"frndint", Kzero, 0, 0xD9FC, 0,
	"fscale", Kzero, 0, 0xD9FD, 0,
	"fsin",	Kzero, 0, 0xD9FE, 0,
	"fcos",	Kzero, 0, 0xD9FF, 0,
	nil,
};

static struct { char *name; uchar cc; } conds[] =
{
	"o", 0, "no", 1, "b", 2, "c", 2, "nae", 2, "ae", 3, "nc", 3, "nb", 3,
	"e", 4, "z", 4, "ne", 5, "nz", 5, "be", 6, "na", 6, "a", 7, "nbe", 7,
	"s", 8, "ns", 9, "p", 10, "pe", 10, "np", 11, "po", 11, "l", 12, "nge", 12,
	"ge", 13, "nl", 13, "le", 14, "ng", 14, "g", 15, "nle", 15,
	nil,
};

static short jops[] =
{
	AJOS, AJOC, AJCS, AJCC, AJEQ, AJNE, AJLS, AJHI,
	AJMI, AJPL, AJPS, AJPC, AJLT, AJGE, AJLE, AJGT,
};

static char *regs[] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" };
static char *regs8[] = { "al", "cl", "dl", "bl", "spl", "bpl", "sil", "dil" };
static char *regsh[] = { "ah", "ch", "dh", "bh" };

/* what the text has become */
typedef struct Item Item;
struct Item
{
	int	type;		/* 'b' byte, 'l' label, 'j' jump or call */
	int	val;		/* the byte, or the instruction */
	char	*name;
	Prog	*prog;
	long	pc;
};

static Item	*item;
static int	nitem;
static int	mitem;

static char	*bad;		/* what is wrong */
static char	badbuf[200];
static char	*lp;		/* where the operand is read */
static int	opsize;

static void
fail(char *fmt, ...)
{
	va_list arg;

	if(bad != nil)
		return;
	va_start(arg, fmt);
	vseprint(badbuf, badbuf+sizeof badbuf, fmt, arg);
	va_end(arg);
	bad = badbuf;
}

static Item*
add(int type, int val, char *name)
{
	Item *i;

	if(nitem >= mitem) {
		i = alloc((2*mitem+256) * sizeof(Item));
		if(nitem > 0)
			memmove(i, item, nitem * sizeof(Item));
		item = i;
		mitem = 2*mitem+256;
	}
	i = &item[nitem++];
	i->type = type;
	i->val = val;
	i->name = nil;
	if(name != nil) {
		i->name = alloc(strlen(name)+1);
		strcpy(i->name, name);
	}
	i->prog = P;
	i->pc = 0;
	return i;
}

static void
put(int b)
{
	add('b', b&0xff, nil);
}

static void
putn(vlong v, int n)
{
	while(--n >= 0) {
		put(v);
		v >>= 8;
	}
}

static void
blank(void)
{
	while(*lp == ' ' || *lp == '\t')
		lp++;
}

static int
isname(int c)
{
	return c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9'
		|| c == '_' || c == '.';
}

static vlong expr(int);

static vlong
prim(void)
{
	vlong v;
	int c, base, d;

	blank();
	c = *lp;
	if(c == '-') {
		lp++;
		return -prim();
	}
	if(c == '+') {
		lp++;
		return prim();
	}
	if(c == '~') {
		lp++;
		return ~prim();
	}
	if(c == '(') {
		lp++;
		v = expr(0);
		blank();
		if(*lp != ')')
			fail("no ) in \"%s\"", lp);
		else
			lp++;
		return v;
	}
	if(c < '0' || c > '9') {
		fail("not a number: \"%s\"", lp);
		return 0;
	}
	base = 10;
	if(c == '0') {
		base = 8;
		if(lp[1] == 'x' || lp[1] == 'X') {
			base = 16;
			lp += 2;
		}
	}
	v = 0;
	for(;; lp++) {
		c = *lp;
		if(c >= '0' && c <= '9')
			d = c - '0';
		else if(c >= 'a' && c <= 'f')
			d = c - 'a' + 10;
		else if(c >= 'A' && c <= 'F')
			d = c - 'A' + 10;
		else
			break;
		if(d >= base)
			break;
		v = v*base + d;
	}
	if(isname(*lp))
		fail("not a number: \"%s\"", lp);
	return v;
}

/* gas has * / % << >> bind tightest, then | & ^, then + - */
static vlong
expr(int lev)
{
	vlong v, r;
	int c;

	if(lev == 2)
		v = prim();
	else
		v = expr(lev+1);
	while(bad == nil) {
		blank();
		c = *lp;
		if(lev == 2) {
			if((c == '<' || c == '>') && lp[1] == c)
				lp++;
			else if(c != '*' && c != '/' && c != '%')
				break;
		} else if(lev == 1) {
			if(c != '|' && c != '&' && c != '^')
				break;
		} else if(c != '+' && c != '-')
			break;
		lp++;
		if(c == '+' && lp[0] == '(' && (lp[1] == '%' || lp[1] == ','))
			break;		/* 8+(%rax) */
		r = lev == 2? prim(): expr(lev+1);
		if((c == '/' || c == '%') && r == 0) {
			fail("division by zero");
			break;
		}
		switch(c) {
		case '<':	v <<= r; break;
		case '>':	v = (uvlong)v >> r; break;
		case '*':	v *= r; break;
		case '/':	v /= r; break;
		case '%':	v %= r; break;
		case '|':	v |= r; break;
		case '&':	v &= r; break;
		case '^':	v ^= r; break;
		case '+':	v += r; break;
		case '-':	v -= r; break;
		}
	}
	return v;
}

/* a register's name, without the % */
int
x86reg(char *s, int *size, int *high)
{
	int i, n;

	*high = 0;
	for(i = 0; i < 8; i++) {
		if(strcmp(s, regs8[i]) == 0) {
			*size = 1;
			if(i >= 4 && thechar == '8')
				return -1;
			return i;
		}
		if(strcmp(s, regs[i]) == 0) {
			*size = 2;
			return i;
		}
		if(s[0] == 'e' && strcmp(s+1, regs[i]) == 0) {
			*size = 4;
			return i;
		}
		if(s[0] == 'r' && strcmp(s+1, regs[i]) == 0 && thechar == '6') {
			*size = 8;
			return i;
		}
	}
	for(i = 0; i < 4; i++)
		if(strcmp(s, regsh[i]) == 0) {
			*size = 1;
			*high = 1;
			return i+4;
		}
	if(s[0] == 'r' && s[1] >= '0' && s[1] <= '9' && thechar == '6') {
		n = 0;
		for(s++; *s >= '0' && *s <= '9'; s++)
			n = n*10 + *s - '0';
		*size = 8;
		if(s[0] != 0) {
			if(s[1] != 0)
				return -1;
			if(s[0] == 'd')
				*size = 4;
			else if(s[0] == 'w')
				*size = 2;
			else if(s[0] == 'b')
				*size = 1;
			else
				return -1;
		}
		if(n >= 8 && n < 16)
			return n;
	}
	return -1;
}

/* the name of register r at a size, with the % */
char*
x86rname(int r, int size, int high)
{
	static char buf[8];
	char *e;

	e = buf+sizeof buf;
	if(high)
		seprint(buf, e, "%%%s", regsh[r&3]);
	else if(r >= 8)
		seprint(buf, e, "%%r%d%s", r, size == 8? "": size == 4? "d": size == 2? "w": "b");
	else if(size == 1)
		seprint(buf, e, "%%%s", regs8[r]);
	else
		seprint(buf, e, "%%%s%s", size == 8? "r": size == 4? "e": "", regs[r]);
	return buf;
}

static void
getname(char *b, int n)
{
	int i;

	i = 0;
	while(isname(*lp) && i < n-1)
		b[i++] = *lp++;
	b[i] = 0;
}

static void
getreg(Opnd *o)
{
	char b[32];
	int n, size, high;

	lp++;
	getname(b, sizeof b);
	if(strcmp(b, "st") == 0) {
		o->kind = Ost;
		o->reg = 0;
		blank();
		if(lp[0] == '(' && lp[1] >= '0' && lp[1] <= '7' && lp[2] == ')') {
			o->reg = lp[1] - '0';
			lp += 3;
		}
		return;
	}
	if(strncmp(b, "xmm", 3) == 0 && b[3] >= '0' && b[3] <= '9') {
		n = b[3] - '0';
		if(b[4] >= '0' && b[4] <= '9')
			n = n*10 + b[4] - '0';
		if(n < (thechar == '6'? 16: 8)) {
			o->kind = Oxmm;
			o->reg = n;
			return;
		}
	}
	n = x86reg(b, &size, &high);
	if(n < 0) {
		fail("register %%%s", b);
		return;
	}
	o->kind = Oreg;
	o->reg = n;
	o->size = size;
	o->high = high;
}

static void
getopnd(Opnd *o)
{
	Opnd r;
	int seg;

	memset(o, 0, sizeof *o);
	o->base = -1;
	o->index = -1;
	o->scale = 1;
	blank();
	if(*lp == '*') {
		o->star = 1;
		lp++;
		blank();
	}
	if(*lp == '$') {
		lp++;
		blank();
		o->kind = Oimm;
		o->val = expr(0);
		return;
	}
	seg = 0;
	if(*lp == '%') {
		if((lp[1] == 'f' || lp[1] == 'g') && lp[2] == 's') {
			seg = lp[1] == 'f'? 0x64: 0x65;
			lp += 3;
			blank();
			if(*lp++ != ':') {
				fail("a segment register");
				return;
			}
			blank();
		} else {
			getreg(o);
			return;
		}
	}
	o->kind = Omem;
	o->seg = seg;
	if(isname(*lp) && !(*lp >= '0' && *lp <= '9')) {
		getname(o->sym, sizeof o->sym);
		o->kind = Osym;
		blank();
		if(*lp == '(' || *lp == '+' || *lp == '-')
			fail("symbol %s as an operand", o->sym);
		return;
	}
	if(*lp >= '0' && *lp <= '9') {
		/* 1f and 1b, not 0b */
		char *q;

		for(q = lp; *q >= '0' && *q <= '9'; q++)
			;
		if((*q == 'f' || *q == 'b') && !isname(q[1])) {
			getname(o->sym, sizeof o->sym);
			o->kind = Osym;
			return;
		}
	}
	if(*lp != '(')
		o->val = expr(0);
	else if(lp[1] != '%' && lp[1] != ',' && lp[1] != ' ')
		o->val = expr(0);
	blank();
	if(*lp == 0 || *lp == ',')
		return;			/* absolute */
	if(*lp != '(') {
		fail("operand at \"%s\"", lp);
		return;
	}
	lp++;
	blank();
	if(*lp == '%') {
		memset(&r, 0, sizeof r);
		getreg(&r);
		if(bad != nil)
			return;
		if(r.kind != Oreg || r.size != types[TIND]->width) {
			fail("base register");
			return;
		}
		o->base = r.reg;
		blank();
	}
	if(*lp == ',') {
		lp++;
		blank();
		if(*lp == '%') {
			memset(&r, 0, sizeof r);
			getreg(&r);
			if(bad != nil)
				return;
			if(r.kind != Oreg || r.size != types[TIND]->width || r.reg == 4) {
				fail("index register");
				return;
			}
			o->index = r.reg;
			blank();
		}
		if(*lp == ',') {
			lp++;
			o->scale = expr(0);
			if(o->scale != 1 && o->scale != 2 && o->scale != 4 && o->scale != 8)
				fail("scale %d", o->scale);
			blank();
		}
	}
	if(*lp != ')') {
		fail("operand at \"%s\"", lp);
		return;
	}
	lp++;
}

/*
 * one instruction: prefix pfx, opcode op, the register field r and the
 * register or memory rm.  size 8 is REX.W, 2 the prefix 66.
 * bytes: which of r (1) and rm (2) are byte registers.
 */
static void
enc(int size, int pfx, ulong op, int r, Opnd *rm, int bytes, int high)
{
	int rex, mod, b, n;

	if(rm->kind == Omem && rm->seg)
		put(rm->seg);
	if(size == 2)
		put(0x66);
	if(pfx)
		put(pfx);
	rex = 0;
	if(size == 8)
		rex |= 0x48;
	if(r & 8)
		rex |= 0x44;
	if(rm->kind == Omem) {
		if(rm->index >= 8)
			rex |= 0x42;
		if(rm->base >= 8)
			rex |= 0x41;
	} else {
		if(rm->reg & 8)
			rex |= 0x41;
		if((bytes & 2) && !rm->high && rm->reg >= 4)
			rex |= 0x40;
		if(rm->kind == Oreg && rm->high)
			high |= 1;
	}
	if((bytes & 1) && !(high & 2) && r >= 4)
		rex |= 0x40;
	if(rex) {
		if(thechar == '8') {
			fail("a 64-bit instruction");
			return;
		}
		if(high)
			fail("%%ah, %%bh, %%ch or %%dh with a register of amd64");
		put(rex);
	}
	if(op >= 0x1000000)
		put(op>>24);
	if(op >= 0x10000)
		put(op>>16);
	if(op >= 0x100)
		put(op>>8);
	put(op);
	r = (r&7) << 3;
	if(rm->kind != Omem) {
		put(0xC0 | r | (rm->reg&7));
		return;
	}
	if(rm->val != (int)rm->val && (rm->val>>32) != 0) {
		fail("offset %lld", rm->val);
		return;
	}
	b = rm->base;
	if(b < 0) {
		if(rm->index < 0 && thechar == '8') {
			put(5 | r);
		} else {
			put(4 | r);
			n = rm->index < 0? 4: rm->index&7;
			put((rm->scale == 8? 0xC0: rm->scale == 4? 0x80: rm->scale == 2? 0x40: 0) | n<<3 | 5);
		}
		putn(rm->val, 4);
		return;
	}
	if(rm->val == 0 && (b&7) != 5)
		mod = 0;
	else if(rm->val >= -128 && rm->val <= 127)
		mod = 0x40;
	else
		mod = 0x80;
	if(rm->index >= 0 || (b&7) == 4) {
		put(mod | r | 4);
		n = rm->index < 0? 4: rm->index&7;
		put((rm->scale == 8? 0xC0: rm->scale == 4? 0x80: rm->scale == 2? 0x40: 0) | n<<3 | (b&7));
	} else
		put(mod | r | (b&7));
	if(mod == 0x40)
		put(rm->val);
	else if(mod == 0x80)
		putn(rm->val, 4);
}

/* an instruction of the b, w, l, q family: op is the byte form */
static void
encs(int size, int pfx, ulong op, Opnd *r, Opnd *rm)
{
	enc(size, pfx, op + (size != 1), r->reg, rm, size == 1? 3: 0, r->high? 2: 0);
}

static void
encn(int size, ulong op, int n, Opnd *rm)
{
	enc(size, 0, op + (size != 1), n, rm, size == 1? 2: 0, 0);
}

static void
imm(vlong v, int size)
{
	if(size == 1 && (v < -128 || v > 255)
	|| size == 2 && (v < -32768 || v > 65535)
	|| size == 4 && (v < -0x80000000LL || v > 0xffffffffLL)
	|| size == 8 && (v < -0x80000000LL || v > 0x7fffffffLL))
		fail("constant %lld", v);
	putn(v, size == 8? 4: size);
}

/* a constant that is sign-extended from a byte */
static int
imm8(vlong v, int size)
{
	if(size == 2)
		v = (short)v;
	if(size == 4)
		v = (int)v;
	return v >= -128 && v <= 127;
}

static int
isrm(Opnd *o)
{
	return o->kind == Oreg || o->kind == Omem;
}

static int
isxm(Opnd *o)
{
	return o->kind == Oxmm || o->kind == Omem;
}

/* the size, from the suffix or the registers */
static int
sizeofop(Opnd *o, int n, int size)
{
	int i;

	for(i = 0; i < n; i++)
		if(o[i].kind == Oreg) {
			if(size == 0)
				size = o[i].size;
			else if(size != o[i].size)
				fail("registers of different sizes");
		}
	if(size == 0)
		fail("no size");
	return size;
}

static Ins*
look(char *s)
{
	int i;

	for(i = 0; ins[i].name != nil; i++)
		if(strcmp(ins[i].name, s) == 0)
			return &ins[i];
	return nil;
}

static int
ccode(char *s)
{
	int i;

	for(i = 0; conds[i].name != nil; i++)
		if(strcmp(conds[i].name, s) == 0)
			return conds[i].cc;
	return -1;
}

static int
sizable(Ins *i)
{
	switch(i->kind) {
	case Kalu: case Kmov: case Ktest: case Kxchg: case Klea: case Kun:
	case Kimul: case Kshift: case Kshd: case Kbt: case Krm: case Kmr:
	case Kreg: case Kbswap: case Kpush: case Kpop: case Kstr: case Kin:
	case Kout: case Ktosse: case Kfromsse: case Kmovbe: case Kcrc:
	case Kextn: case Kmovabs:
		return 1;
	}
	return 0;
}

static int
sufsize(int c)
{
	switch(c) {
	case 'b':	return 1;
	case 'w':	return 2;
	case 'l':	return 4;
	case 'q':	return 8;
	}
	return 0;
}

static void
jump(int as, Opnd *o)
{
	add('j', as, o->sym);
}

static void
instr(char *name)
{
	Ins *i, cc;
	Opnd o[Mops], t;
	int n, size, k, c, w, wide;
	char b[32];

	w = types[TIND]->width;
	for(n = 0; name[n] != 0; n++)
		if(name[n] >= 'A' && name[n] <= 'Z')
			name[n] += 'a' - 'A';
	size = 0;
	i = look(name);
	if(i == nil && n > 1 && n < sizeof b) {
		memset(&cc, 0, sizeof cc);
		cc.name = name;
		if(name[0] == 'j' && (c = ccode(name+1)) >= 0) {
			cc.kind = Kjcc;
			cc.n = c;
			i = &cc;
		} else if(strncmp(name, "set", 3) == 0) {
			strcpy(b, name+3);
			c = ccode(b);
			if(c < 0 && n > 4 && b[n-4] == 'b') {
				b[n-4] = 0;
				c = ccode(b);
			}
			if(c >= 0) {
				cc.kind = Kset;
				cc.n = c;
				i = &cc;
			}
		} else if(strncmp(name, "cmov", 4) == 0) {
			strcpy(b, name+4);
			c = ccode(b);
			if(c < 0 && n > 5) {
				size = sufsize(b[n-5]);
				b[n-5] = 0;
				if(size > 1)
					c = ccode(b);
			}
			if(c >= 0) {
				cc.kind = Kcmov;
				cc.n = c;
				i = &cc;
			}
		}
		if(i == nil) {
			strcpy(b, name);
			size = sufsize(b[n-1]);
			b[n-1] = 0;
			if(size) {
				i = look(b);
				if(i != nil && !sizable(i))
					i = nil;
			}
		}
	}
	if(i == nil) {
		fail("instruction %s", name);
		return;
	}
	if(size == 8 && w != 8) {
		fail("%s is a 64-bit instruction", name);
		return;
	}
	if(i->kind == Kpfx) {
		put(i->op);
		blank();
		if(*lp != 0) {
			char *q;

			q = lp;
			getname(b, sizeof b);
			if(q == lp)
				fail("\"%s\" after %s", lp, name);
			else
				instr(b);
		}
		return;
	}
	n = 0;
	blank();
	if(*lp != 0)
		for(;;) {
			if(n >= Mops) {
				fail("operands");
				return;
			}
			getopnd(&o[n++]);
			if(bad != nil)
				return;
			blank();
			if(*lp == 0)
				break;
			if(*lp != ',') {
				fail("\"%s\" after an operand", lp);
				return;
			}
			lp++;
		}

	k = i->kind;
	if(k != Kjmp && k != Kcall && k != Kjcc && k != Kloop)
		for(c = 0; c < n; c++)
			if(o[c].kind == Osym) {
				fail("symbol %s as an operand", o[c].sym);
				return;
			}
	switch(k) {
	case Kzerow:
	case Kzero:
		if(n != 0)
			goto err;
		if(i->pfx == 1 && w != 8 || i->pfx == 2 && w == 8)
			goto err;
		if(i->pfx > 2)
			put(i->pfx);
		if(k == Kzerow) {
			if(w != 8)
				goto err;
			put(0x48);
		}
		if(i->op >= 0x10000)
			put(i->op>>16);
		if(i->op >= 0x100)
			put(i->op>>8);
		put(i->op);
		return;

	case Kalu:
		if(n != 2 || !isrm(&o[1]))
			goto err;
		size = sizeofop(o, n, size);
		if(o[0].kind == Oimm) {
			if(size != 1 && imm8(o[0].val, size)) {
				enc(size, 0, 0x83, i->n, &o[1], 0, 0);
				put(o[0].val);
			} else {
				encn(size, 0x80, i->n, &o[1]);
				imm(o[0].val, size);
			}
		} else if(o[0].kind == Oreg)
			encs(size, 0, i->n<<3, &o[0], &o[1]);
		else if(o[0].kind == Omem && o[1].kind == Oreg)
			encs(size, 0, i->n<<3 | 2, &o[1], &o[0]);
		else
			goto err;
		return;

	case Kmovabs:
		if(n != 2 || o[0].kind != Oimm || o[1].kind != Oreg || o[1].size != 8 || size != 0 && size != 8)
			goto err;
		put(o[1].reg >= 8? 0x49: 0x48);
		put(0xB8 | (o[1].reg&7));
		putn(o[0].val, 8);
		return;

	case Kmov:
	mov:
		if(n != 2 || !isrm(&o[1]))
			goto err;
		size = sizeofop(o, n, size);
		if(o[0].kind == Oimm) {
			if(size == 8 && o[1].kind == Oreg
			&& o[0].val != (int)o[0].val) {
				put(o[1].reg >= 8? 0x49: 0x48);
				put(0xB8 | (o[1].reg&7));
				putn(o[0].val, 8);
				return;
			}
			encn(size, 0xC6, 0, &o[1]);
			imm(o[0].val, size);
		} else if(o[0].kind == Oreg)
			encs(size, 0, 0x88, &o[0], &o[1]);
		else if(o[0].kind == Omem && o[1].kind == Oreg)
			encs(size, 0, 0x8A, &o[1], &o[0]);
		else
			goto err;
		return;

	case Ktest:
		if(n != 2)
			goto err;
		size = sizeofop(o, n, size);
		if(o[0].kind == Oimm && isrm(&o[1])) {
			encn(size, 0xF6, 0, &o[1]);
			imm(o[0].val, size);
		} else if(o[0].kind == Oreg && isrm(&o[1]))
			encs(size, 0, 0x84, &o[0], &o[1]);
		else if(o[0].kind == Omem && o[1].kind == Oreg)
			encs(size, 0, 0x84, &o[1], &o[0]);
		else
			goto err;
		return;

	case Kxchg:
		if(n != 2)
			goto err;
		size = sizeofop(o, n, size);
		if(o[0].kind == Oreg && isrm(&o[1]))
			encs(size, 0, 0x86, &o[0], &o[1]);
		else if(o[0].kind == Omem && o[1].kind == Oreg)
			encs(size, 0, 0x86, &o[1], &o[0]);
		else
			goto err;
		return;

	case Klea:
		if(n != 2 || o[0].kind != Omem || o[1].kind != Oreg)
			goto err;
		size = sizeofop(o, n, size);
		if(size == 1)
			goto err;
		enc(size, 0, 0x8D, o[1].reg, &o[0], 0, 0);
		return;

	case Kimul:
		if(n == 2 || n == 3) {
			if(o[n-1].kind != Oreg)
				goto err;
			size = sizeofop(o, n, size);
			if(size == 1)
				goto err;
			if(o[0].kind == Oimm) {
				if(!isrm(&o[1]))
					goto err;
				if(imm8(o[0].val, size)) {
					enc(size, 0, 0x6B, o[n-1].reg, &o[1], 0, 0);
					put(o[0].val);
				} else {
					enc(size, 0, 0x69, o[n-1].reg, &o[1], 0, 0);
					imm(o[0].val, size);
				}
				return;
			}
			if(n == 3 || !isrm(&o[0]))
				goto err;
			enc(size, 0, 0x0FAF, o[1].reg, &o[0], 0, 0);
			return;
		}
		/* fall through */
	case Kun:
		if(n == 2 && o[1].kind == Oreg && o[1].reg == 0 && i->n >= 4 && !o[1].high)
			n = 1;		/* div %ecx, %eax */
		if(n != 1 || !isrm(&o[0]))
			goto err;
		size = sizeofop(o, n, size);
		encn(size, i->op, i->n, &o[0]);
		return;

	case Kshift:
		if(n == 1) {
			o[1] = o[0];
			memset(&o[0], 0, sizeof o[0]);
			o[0].kind = Oimm;
			o[0].val = 1;
			n = 2;
		}
		if(n != 2 || !isrm(&o[1]))
			goto err;
		size = sizeofop(&o[1], 1, size);
		if(o[0].kind == Oimm) {
			if(o[0].val == 1)
				encn(size, 0xD0, i->n, &o[1]);
			else {
				encn(size, 0xC0, i->n, &o[1]);
				imm(o[0].val, 1);
			}
		} else if(o[0].kind == Oreg && o[0].reg == 1 && o[0].size == 1)
			encn(size, 0xD2, i->n, &o[1]);
		else
			goto err;
		return;

	case Kshd:
		if(n == 2) {
			o[2] = o[1];
			o[1] = o[0];
			memset(&o[0], 0, sizeof o[0]);
			o[0].kind = Oreg;
			o[0].reg = 1;
			o[0].size = 1;
			n = 3;
		}
		if(n != 3 || o[1].kind != Oreg || !isrm(&o[2]))
			goto err;
		size = sizeofop(&o[1], 2, size);
		if(size == 1)
			goto err;
		if(o[0].kind == Oimm) {
			enc(size, 0, i->op, o[1].reg, &o[2], 0, 0);
			imm(o[0].val, 1);
		} else if(o[0].kind == Oreg && o[0].reg == 1 && o[0].size == 1)
			enc(size, 0, i->op+1, o[1].reg, &o[2], 0, 0);
		else
			goto err;
		return;

	case Kbt:
		if(n != 2 || !isrm(&o[1]))
			goto err;
		size = sizeofop(o, n, size);
		if(size == 1)
			goto err;
		if(o[0].kind == Oimm) {
			enc(size, 0, 0x0FBA, i->n, &o[1], 0, 0);
			imm(o[0].val, 1);
		} else if(o[0].kind == Oreg)
			enc(size, 0, i->op, o[0].reg, &o[1], 0, 0);
		else
			goto err;
		return;

	case Kcmov:
	case Krm:
		if(n != 2 || !isrm(&o[0]) || o[1].kind != Oreg)
			goto err;
		size = sizeofop(o, n, size);
		if(size == 1)
			goto err;
		enc(size, i->pfx, k == Kcmov? 0x0F40+i->n: i->op, o[1].reg, &o[0], 0, 0);
		return;

	case Kmr:
		if(n != 2 || o[0].kind != Oreg || !isrm(&o[1]))
			goto err;
		size = sizeofop(o, n, size);
		encs(size, 0, i->op, &o[0], &o[1]);
		return;

	case Kmem:
		if(n != 1 || o[0].kind != Omem)
			goto err;
		if(i->pfx == 0x48)
			enc(8, 0, i->op, i->n, &o[0], 0, 0);
		else
			enc(0, i->pfx, i->op, i->n, &o[0], 0, 0);
		return;

	case Kreg:
		if(n != 1 || o[0].kind != Oreg)
			goto err;
		size = sizeofop(o, n, size);
		if(size == 1)
			goto err;
		enc(size, 0, i->op, i->n, &o[0], 0, 0);
		return;

	case Kbswap:
		if(n != 1 || o[0].kind != Oreg)
			goto err;
		size = sizeofop(o, n, size);
		if(size < 4)
			goto err;
		c = (size == 8? 0x48: 0) | (o[0].reg >= 8? 0x41: 0);
		if(c)
			put(c);
		put(0x0F);
		put(0xC8 | (o[0].reg&7));
		return;

	case Kmovbe:
		if(n != 2)
			goto err;
		size = sizeofop(o, n, size);
		if(size == 1)
			goto err;
		if(o[0].kind == Omem && o[1].kind == Oreg)
			enc(size, 0, 0x0F38F0, o[1].reg, &o[0], 0, 0);
		else if(o[0].kind == Oreg && o[1].kind == Omem)
			enc(size, 0, 0x0F38F1, o[0].reg, &o[1], 0, 0);
		else
			goto err;
		return;

	case Kcrc:
		if(n != 2 || !isrm(&o[0]) || o[1].kind != Oreg || o[1].size < 4)
			goto err;
		size = sizeofop(o, 1, size);
		if(size == 8 && o[1].size != 8)
			goto err;
		if(size == 1)
			enc(o[1].size == 8? 8: 0, 0xF2, 0x0F38F0, o[1].reg, &o[0], 2, 0);
		else
			enc(size, 0xF2, 0x0F38F1, o[1].reg, &o[0], 0, 0);
		return;

	case Kextn:
		if(n != 2 || !isrm(&o[0]) || o[1].kind != Oreg)
			goto err;
		c = o[0].kind == Oreg? o[0].size: 0;
		if(i->n) {
			if(c && c != i->n)
				goto err;
			c = i->n;
			if(size && size != o[1].size)
				goto err;
		} else if(size) {
			if(c && c != size)
				goto err;
			c = size;
		}
		size = o[1].size;
		if(c == 0 || c >= size)
			goto err;
		if(c == 4) {
			if(i->op != 0x0FBE)
				goto err;
			enc(size, 0, 0x63, o[1].reg, &o[0], 0, 0);
		} else
			enc(size, 0, i->op + (c == 2), o[1].reg, &o[0], c == 1? 2: 0, 0);
		return;

	case Kext:
		c = i->n >> 4;
		size = i->n & 15;
		if(n != 2 || !isrm(&o[0]) || o[1].kind != Oreg || o[1].size != size)
			goto err;
		if(o[0].kind == Oreg && o[0].size != c)
			goto err;
		enc(size, 0, i->op, o[1].reg, &o[0], c == 1? 2: 0, 0);
		return;

	case Kset:
		if(n != 1 || !isrm(&o[0]) || o[0].kind == Oreg && o[0].size != 1)
			goto err;
		enc(1, 0, 0x0F90 + i->n, 0, &o[0], 2, 0);
		return;

	case Kjcc:
		if(n != 1 || o[0].kind != Osym)
			goto err;
		jump(jops[i->n], &o[0]);
		return;

	case Kloop:
		if(n != 1 || o[0].kind != Osym || i->pfx == 1 && w != 8 || i->pfx == 2 && w == 8)
			goto err;
		jump(i->op, &o[0]);
		return;

	case Kjmp:
	case Kcall:
		if(n != 1)
			goto err;
		if(o[0].kind == Osym && !o[0].star) {
			jump(k == Kjmp? AJMP: ACALL, &o[0]);
			return;
		}
		if(!o[0].star || !isrm(&o[0]) || o[0].kind == Oreg && o[0].size != w)
			goto err;
		enc(0, 0, 0xFF, i->n, &o[0], 0, 0);
		return;

	case Kpush:
	case Kpop:
		if(n != 1)
			goto err;
		if(size == 0)
			size = w;
		if(size != w && size != 2)
			goto err;
		if(o[0].kind == Oimm && k == Kpush) {
			if(size == 2)
				put(0x66);
			if(imm8(o[0].val, size)) {
				put(0x6A);
				put(o[0].val);
			} else {
				put(0x68);
				imm(o[0].val, size);
			}
			return;
		}
		if(size == w)
			c = 0;
		else
			c = size;
		if(o[0].kind == Oreg) {
			if(o[0].size == 2 && c == 0)
				c = 2;
			else if(o[0].size != size)
				goto err;
			if(c == 2)
				put(0x66);
			if(o[0].reg >= 8)
				put(0x41);
			put((k == Kpush? 0x50: 0x58) | (o[0].reg&7));
			return;
		}
		if(o[0].kind != Omem)
			goto err;
		if(k == Kpush)
			enc(c, 0, 0xFF, 6, &o[0], 0, 0);
		else
			enc(c, 0, 0x8F, 0, &o[0], 0, 0);
		return;

	case Kstr:
		if(n != 0 || size == 0)
			goto err;
		if(size == 2)
			put(0x66);
		if(size == 8)
			put(0x48);
		put(i->op + (size != 1));
		return;

	case Kint:
		if(n != 1 || o[0].kind != Oimm)
			goto err;
		if(o[0].val == 3) {
			put(0xCC);
			return;
		}
		put(0xCD);
		imm(o[0].val, 1);
		return;

	case Kin:
	case Kout:
		if(n != 2)
			goto err;
		if(k == Kout) {
			t = o[0];
			o[0] = o[1];
			o[1] = t;
		}
		/* now the port and the accumulator */
		if(o[1].kind != Oreg || o[1].reg != 0 || o[1].high || o[1].size == 8
		|| size && size != o[1].size)
			goto err;
		size = o[1].size;
		if(size == 2)
			put(0x66);
		if(o[0].kind == Oimm) {
			put(i->op + (size != 1));
			imm(o[0].val, 1);
		} else if(o[0].kind == Oreg && o[0].reg == 2 && o[0].size == 2)
			put(i->op + 8 + (size != 1));
		else
			goto err;
		return;

	case Kssest:
		if(n == 2 && o[0].kind == Oxmm && o[1].kind == Omem) {
			enc(0, i->pfx, 0x0F00 | i->n, o[0].reg, &o[1], 0, 0);
			return;
		}
		if(n == 2 && o[0].kind == Oxmm
		&& (i->op == 0x0F12 || i->op == 0x0F16))
			goto err;
		/* fall through */
	case Ksse:
		if(n != 2 || !isxm(&o[0]) || o[1].kind != Oxmm)
			goto err;
		if(k == Ksse && (i->op == 0x0F12 || i->op == 0x0F16) && o[0].kind != Oxmm)
			goto err;
		if(i->op == 0x0FF0 && o[0].kind != Omem)
			goto err;
		enc(0, i->pfx, i->op, o[1].reg, &o[0], 0, 0);
		return;

	case Ksto:
		if(n != 2 || o[0].kind != Oxmm || o[1].kind != Omem)
			goto err;
		enc(0, i->pfx, i->op, o[0].reg, &o[1], 0, 0);
		return;

	case Kssei:
		if(n != 3 || o[0].kind != Oimm || !isxm(&o[1]) || o[2].kind != Oxmm)
			goto err;
		enc(0, i->pfx, i->op, o[2].reg, &o[1], 0, 0);
		imm(o[0].val, 1);
		return;

	case Kpins:
		if(n != 3 || o[0].kind != Oimm || !isrm(&o[1]) || o[2].kind != Oxmm
		|| o[1].kind == Oreg && o[1].size != (i->n? 8: 4))
			goto err;
		put(i->pfx);
		enc(i->n? 8: 0, 0, i->op, o[2].reg, &o[1], 0, 0);
		imm(o[0].val, 1);
		return;

	case Kpext:
		if(n != 3 || o[0].kind != Oimm || o[1].kind != Oxmm || !isrm(&o[2])
		|| o[2].kind == Oreg && o[2].size != (i->n? 8: 4))
			goto err;
		put(i->pfx);
		enc(i->n? 8: 0, 0, i->op, o[1].reg, &o[2], 0, 0);
		imm(o[0].val, 1);
		return;

	case Kpshift:
		if(n != 2 || o[1].kind != Oxmm)
			goto err;
		if(o[0].kind == Oimm) {
			enc(0, 0x66, 0x0F00 | i->pfx, i->n, &o[1], 0, 0);
			imm(o[0].val, 1);
		} else if(isxm(&o[0]) && i->op != 0)
			enc(0, 0x66, i->op, o[1].reg, &o[0], 0, 0);
		else
			goto err;
		return;

	case Ktosse:
		if(n != 2 || !isrm(&o[0]) || o[1].kind != Oxmm)
			goto err;
		size = sizeofop(o, 1, size? size: o[0].kind == Omem? 4: 0);
		if(size < 4)
			goto err;
		enc(size, i->pfx, i->op, o[1].reg, &o[0], 0, 0);
		return;

	case Kfromsse:
		if(n != 2 || !isxm(&o[0]) || o[1].kind != Oreg)
			goto err;
		size = sizeofop(&o[1], 1, size);
		if(size < 4)
			goto err;
		enc(size, i->pfx, i->op, o[1].reg, &o[0], 0, 0);
		return;

	case Kmask:
		if(n != 2 || o[0].kind != Oxmm || o[1].kind != Oreg || o[1].size < 4)
			goto err;
		enc(0, i->pfx, i->op, o[1].reg, &o[0], 0, 0);
		return;

	case Kmovd:
	case Kmovq:
		if(n != 2)
			goto err;
		if(o[0].kind != Oxmm && o[1].kind != Oxmm) {
			if(k == Kmovd || w != 8)
				goto err;
			size = 8;
			goto mov;
		}
		if(k == Kmovq) {
			if(o[1].kind == Oxmm && isxm(&o[0])) {
				enc(0, 0xF3, 0x0F7E, o[1].reg, &o[0], 0, 0);
				return;
			}
			if(o[0].kind == Oxmm && o[1].kind == Omem) {
				enc(0, 0x66, 0x0FD6, o[0].reg, &o[1], 0, 0);
				return;
			}
		}
		if(o[0].kind == Oxmm) {
			t = o[0];
			o[0] = o[1];
			o[1] = t;
			c = 0x0F7E;
		} else
			c = 0x0F6E;
		if(!isrm(&o[0]) || o[1].kind != Oxmm)
			goto err;
		wide = o[0].kind == Oreg && o[0].size == 8;
		if(o[0].kind == Oreg && o[0].size < 4 || k == Kmovq && !wide)
			goto err;
		put(0x66);
		enc(wide? 8: 0, 0, c, o[1].reg, &o[0], 0, 0);
		return;

	case Kfmem:
		if(n != 1 || o[0].kind != Omem)
			goto err;
		if(i->pfx)
			put(i->pfx);
		enc(0, 0, i->op, i->n, &o[0], 0, 0);
		return;

	case Kfstsw:
		if(i->pfx)
			put(i->pfx);
		if(n == 0 || n == 1 && o[0].kind == Oreg && o[0].reg == 0 && o[0].size == 2) {
			put(0xDF);
			put(0xE0);
			return;
		}
		if(n != 1 || o[0].kind != Omem)
			goto err;
		enc(0, 0, 0xDD, 7, &o[0], 0, 0);
		return;

	case Kfst0:
		if(n == 2) {
			/* %st(i), %st or, with pfx, %st, %st(i) */
			if(o[0].kind != Ost || o[1].kind != Ost || o[!i->pfx].reg != 0)
				goto err;
			if(i->pfx)
				o[0] = o[1];
			n = 1;
		}
		/* fall through */
	case Kfst:
		if(n == 0) {
			if(i->n == 0)
				goto err;
			c = 1;
		} else {
			if(n != 1 || o[0].kind != Ost)
				goto err;
			c = o[0].reg;
		}
		put(i->op>>8);
		put(i->op + c);
		return;

	case Kfarith:
		if(n == 1 && o[0].kind == Ost) {
			put(i->op>>8);
			put(i->op + o[0].reg);
			return;
		}
		if(n != 2 || o[0].kind != Ost || o[1].kind != Ost)
			goto err;
		if(o[1].reg == 0) {
			put(i->op>>8);
			put(i->op + o[0].reg);
		} else if(o[0].reg == 0) {
			put(0xDC);
			put(i->op + o[1].reg);
		} else
			goto err;
		return;
	}
err:
	fail("operands of %s", name);
}

static void
directive(char *s)
{
	int n;

	n = -1;
	if(strcmp(s, ".byte") == 0)
		n = 1;
	else if(strcmp(s, ".word") == 0 || strcmp(s, ".short") == 0 || strcmp(s, ".value") == 0 || strcmp(s, ".2byte") == 0)
		n = 2;
	else if(strcmp(s, ".long") == 0 || strcmp(s, ".int") == 0 || strcmp(s, ".4byte") == 0)
		n = 4;
	else if(strcmp(s, ".quad") == 0 || strcmp(s, ".8byte") == 0)
		n = 8;
	else if(strcmp(s, ".align") == 0 || strcmp(s, ".p2align") == 0 || strcmp(s, ".balign") == 0) {
		*lp = 0;
		return;
	}
	if(n < 0) {
		fail("directive %s", s);
		return;
	}
	for(;;) {
		putn(expr(0), n);
		blank();
		if(*lp != ',')
			break;
		lp++;
	}
	if(*lp != 0)
		fail("\"%s\" after %s", lp, s);
}

static void
line(char *s)
{
	char b[NSYMB];

	lp = s;
	for(;;) {
		blank();
		if(*lp == 0)
			return;
		s = lp;
		getname(b, sizeof b);
		if(s == lp) {
			fail("\"%s\"", lp);
			return;
		}
		blank();
		if(*lp != ':')
			break;
		lp++;
		add('l', 0, b);
	}
	if(b[0] == '.')
		directive(b);
	else
		instr(b);
}

/* assemble s; what is wrong with it, or nil */
char*
x86asm(char *s)
{
	char b[Mline];
	int n;

	nitem = 0;
	mitem = 0;
	bad = nil;
	n = 0;
	for(;; s++) {
		if(s[0] == '/' && s[1] == '*') {
			for(s += 2; s[0] != 0 && (s[0] != '*' || s[1] != '/'); s++)
				;
			if(s[0] != 0)
				s++;
			else
				s--;
			continue;
		}
		if(*s == '#') {
			while(s[1] != 0 && s[1] != '\n')
				s++;
			continue;
		}
		if(*s == 0 || *s == '\n' || *s == ';') {
			b[n] = 0;
			line(b);
			if(bad != nil)
				return bad;
			n = 0;
			if(*s == 0)
				break;
			continue;
		}
		if(n >= sizeof b - 1) {
			fail("line too long");
			return bad;
		}
		b[n++] = *s;
	}
	return nil;
}

/* is the label of jump j at i? */
static int
target(Item *j, int at, int i)
{
	char *s;
	int n;

	if(item[i].type != 'l')
		return 0;
	s = j->name;
	if(s[0] < '0' || s[0] > '9')
		return strcmp(s, item[i].name) == 0;
	n = strlen(s) - 1;
	if(strlen(item[i].name) != n || strncmp(s, item[i].name, n) != 0)
		return 0;
	return s[n] == 'f'? i > at: i < at;
}

/* the function sym, whose body is what x86asm() made */
void
x86gen(Sym *sym)
{
	int i, j;
	Prog *q;
	Item *it;

	gpseudo(ATEXT, sym, nodconst(0));
	for(i = 0; i < nitem; i++) {
		it = &item[i];
		if(it->type == 'l') {
			it->pc = pc;
			continue;
		}
		nextpc();
		if(it->type == 'b') {
			p->as = ABYTE;
			p->from.type = D_CONST;
			p->from.offset = it->val;
		} else {
			p->as = it->val;
			it->prog = p;
		}
	}
	q = p;
	for(i = 0; i < nitem; i++) {
		it = &item[i];
		if(it->type != 'j')
			continue;
		p = it->prog;
		if(it->name[strlen(it->name)-1] == 'b' && it->name[0] <= '9') {
			for(j = i-1; j >= 0; j--)
				if(target(it, i, j))
					break;
		} else {
			for(j = 0; j < nitem; j++)
				if(target(it, i, j))
					break;
			if(j == nitem)
				j = -1;
		}
		if(j >= 0) {
			patch(p, item[j].pc);
			continue;
		}
		if(it->name[0] >= '0' && it->name[0] <= '9' || p->as != ACALL && p->as != AJMP) {
			diag(Z, "asm: no label %s", it->name);
			continue;
		}
		p->to.type = D_EXTERN;
		p->to.sym = slookup(it->name);
		if(p->to.sym->class == CSTATIC)
			p->to.type = D_STATIC;
	}
	p = q;
	gbranch(ORETURN);
}
