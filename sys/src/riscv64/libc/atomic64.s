#define FENCE	WORD	$0x0330000f	/* rw,rw */

TEXT agetv(SB), 1, $-4
	FENCE
	MOV	(R8), R8
	FENCE
	RET

TEXT aswapv(SB), 1, $-4
	MOV	8(FP), R9
	MOV	R8, R10
	FENCE
_swapv1:
	LR_D	R0, R10, R8
	SC_D	R9, R10, R11
	BNE	R11, _swapv1
	FENCE
	RET

TEXT aincv(SB), 1, $-4
	MOV	8(FP), R9
	FENCE
_incv1:
	LR_D	R0, R8, R10
	ADD	R9, R10
	SC_D	R10, R8, R11
	BNE	R11, _incv1
	FENCE
	MOV	R10, R8
	RET

TEXT acasv(SB), 1, $-4
	MOV	8(FP), R9
	MOV	16(FP), R10
	FENCE
_casv1:
	LR_D	R0, R8, R11
	BNE	R9, R11, _casv0
	SC_D	R10, R8, R12
	BNE	R12, _casv1
	FENCE
	MOV	$1, R8
	RET
_casv0:
	FENCE
	MOV	R0, R8
	RET
