#define FENCE	WORD	$0x0330000f	/* rw,rw */

TEXT agetl(SB), 1, $-4
	FENCE
	MOVW	(R8), R8
	FENCE
	RET

TEXT agetp(SB), 1, $-4
	FENCE
	MOV	(R8), R8
	FENCE
	RET

TEXT aswapl(SB), 1, $-4
	MOVW	8(FP), R9
	MOV	R8, R10
	FENCE
_swapl1:
	LR_W	R0, R10, R8
	SC_W	R9, R10, R11
	BNE	R11, _swapl1
	FENCE
	RET

TEXT aswapp(SB), 1, $-4
	MOV	8(FP), R9
	MOV	R8, R10
	FENCE
_swapp1:
	LR_D	R0, R10, R8
	SC_D	R9, R10, R11
	BNE	R11, _swapp1
	FENCE
	RET

TEXT aincl(SB), 1, $-4
	MOVW	8(FP), R9
	FENCE
_incl1:
	LR_W	R0, R8, R10
	ADDW	R9, R10
	SC_W	R10, R8, R11
	BNE	R11, _incl1
	FENCE
	MOV	R10, R8
	RET

TEXT acasl(SB), 1, $-4
	MOVW	8(FP), R9
	MOVW	16(FP), R10
	FENCE
_casl1:
	LR_W	R0, R8, R11
	BNE	R9, R11, _casl0
	SC_W	R10, R8, R12
	BNE	R12, _casl1
	FENCE
	MOV	$1, R8
	RET
_casl0:
	FENCE
	MOV	R0, R8
	RET

TEXT acasp(SB), 1, $-4
	MOV	8(FP), R9
	MOV	16(FP), R10
	FENCE
_casp1:
	LR_D	R0, R8, R11
	BNE	R9, R11, _casp0
	SC_D	R10, R8, R12
	BNE	R12, _casp1
	FENCE
	MOV	$1, R8
	RET
_casp0:
	FENCE
	MOV	R0, R8
	RET

TEXT coherence(SB), 1, $-4
	FENCE
	RET
