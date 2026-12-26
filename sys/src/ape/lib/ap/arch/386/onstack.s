/*
 * void _onstack(void *sp, void (*f)(void*), void *arg)
 * arch/amd64/onstack.s says what it does.
 */
TEXT	_onstack(SB), $0
	MOVL	sp+0(FP), BX
	MOVL	f+4(FP), AX
	MOVL	arg+8(FP), CX
	SUBL	$16, BX
	MOVL	SP, 8(BX)
	MOVL	CX, 0(BX)
	MOVL	BX, SP
	CALL	AX
	MOVL	8(SP), SP
	RET
