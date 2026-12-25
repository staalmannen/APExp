GLOBL	_tos(SB), $4

TEXT	_mainp(SB), 1, $0
	MOVL	AX, _tos(SB)
	/*
	 * No traps, round to nearest, and 53 bits of mantissa as in a
	 * double: 9front's 0x232 stops at 0.0/0.0, and 64 bits, which is
	 * what others begin with, give results that no double has.
	 */
	PUSHL	$0x27f
	FLDCW	0(SP)
	POPL	AX
	MOVL	$_profmain(SB), AX
	PUSHL	AX
	PUSHL	$0
	JMPF	_callmain(SB)

TEXT	_saveret(SB), 1, $0
TEXT	_savearg(SB), 1, $0
	RET

TEXT	_callpc(SB), 1, $0
	MOVL	argp+0(FP), AX
	MOVL	4(AX), AX
	RET
