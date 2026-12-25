GLOBL	_tos(SB), $4

TEXT	_main(SB), 1, $0
	MOVL	AX, _tos(SB)
	/*
	 * No traps, round to nearest, and 53 bits of mantissa as in a
	 * double: 9front's 0x232 stops at 0.0/0.0, and 64 bits, which is
	 * what others begin with, give results that no double has.
	 */
	PUSHL	$0x27f
	FLDCW	0(SP)
	POPL	AX
	MOVL	$_apemain(SB), AX
	PUSHL	AX
	PUSHL	$0
	JMPF	_callmain(SB)
