/*
 * int cas32(u32int *p, u32int ov, u32int nv);
 * int cas(uint *p, int ov, int nv);
 * int casl(ulong *p, ulong ov, ulong nv);
 */
#define FENCE	WORD	$0x0330000f	/* rw,rw */

TEXT cas32(SB), 1, $-4
TEXT cas(SB), 1, $-4
TEXT casl(SB), 1, $-4
	MOVW	ov+8(FP), R9
	MOVW	nv+16(FP), R10
	FENCE
_cas1:
	LR_W	R0, R8, R11
	BNE	R9, R11, _cas0
	SC_W	R10, R8, R12
	BNE	R12, _cas1
	FENCE
	MOV	$1, R8
	RET
_cas0:
	FENCE
	MOV	R0, R8
	RET

TEXT casp(SB), 1, $-4
	MOV	ov+8(FP), R9
	MOV	nv+16(FP), R10
	FENCE
_casp1:
	LR_D	R0, R8, R11
	BNE	R9, R11, _cas0
	SC_D	R10, R8, R12
	BNE	R12, _casp1
	FENCE
	MOV	$1, R8
	RET

TEXT _xinc(SB), 1, $-4	/* void	_xinc(long *); */
TEXT ainc(SB), 1, $-4	/* long ainc(long *); */
	MOV	$1, R9
	JMP	_add

TEXT _xdec(SB), 1, $-4	/* long _xdec(long *); */
TEXT adec(SB), 1, $-4	/* long adec(long *); */
	MOV	$-1, R9
_add:
	FENCE
_add1:
	LR_W	R0, R8, R10
	ADDW	R9, R10
	SC_W	R10, R8, R11
	BNE	R11, _add1
	FENCE
	MOV	R10, R8
	RET
