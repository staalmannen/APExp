/*
 * void _onstack(void *sp, void (*f)(void*), void *arg)
 *
 * Call f(arg) with the stack at sp, which is a multiple of 16, and come
 * back to the old stack if f returns.  See thread/_stack.c.
 *
 * The old SP is kept above f's argument on the new stack: no register
 * survives a call.
 */
TEXT	_onstack(SB), $0
	MOVQ	f+8(FP), AX
	MOVQ	arg+16(FP), CX
	SUBQ	$32, RARG
	MOVQ	SP, 16(RARG)
	MOVQ	RARG, SP
	MOVQ	CX, RARG
	CALL	AX
	MOVQ	16(SP), SP
	RET
