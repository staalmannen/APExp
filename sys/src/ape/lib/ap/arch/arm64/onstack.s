/*
 * void _onstack(void *sp, void (*f)(void*), void *arg)
 * arch/amd64/onstack.s says what it does.
 *
 * 0(SP) is where f may put the link register and 8(SP) is for its
 * argument, so what is kept here is above those.  SP stays a multiple of
 * 16: the machine insists.
 */
TEXT	_onstack(SB), 1, $-4
	MOV	f+8(FP), R1
	MOV	arg+16(FP), R2
	SUB	$48, R0
	MOV	SP, R3
	MOV	R3, 32(R0)
	MOV	LR, 40(R0)
	MOV	R0, SP
	MOV	R2, R0
	BL	(R1)
	MOV	SP, R0
	MOV	32(R0), R3
	MOV	40(R0), LR
	MOV	R3, SP
	RETURN
