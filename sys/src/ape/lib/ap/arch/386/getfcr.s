
TEXT	setfcr(SB), $0
	MOVL	p+0(FP),AX
	XORB	$0x3f,AX
	PUSHW	AX
	WAIT
	FLDCW	0(SP)
	POPW	AX
	RET

TEXT	getfcr(SB), $0
	PUSHW	AX
	WAIT
	FSTCW	0(SP)
	POPW	AX
	XORB	$0x3f,AX
	RET

TEXT	getfsr(SB), $0
	WAIT
	FSTSW	AX
	RET

/*
 * There is no instruction that writes the status word alone.  FSTENV masks
 * all exceptions, FLDENV puts back what they were.
 */
TEXT	setfsr(SB), $28
	WAIT
	FSTENV	0(SP)
	WAIT
	MOVL	p+0(FP), AX
	ANDL	$0x3f, AX
	MOVL	4(SP), CX
	ANDL	$~0x80ff, CX
	ORL	AX, CX
	MOVL	CX, 4(SP)
	FLDENV	0(SP)
	RET
