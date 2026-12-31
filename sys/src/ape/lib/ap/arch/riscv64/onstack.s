/*
 * void _onstack(void *sp, void (*f)(void*), void *arg)
 * arch/amd64/onstack.s says what it does.
 *
 * 0(SP) is where f may put the link register and 8(SP) is for its
 * argument, so what is kept here is above those.
 */
TEXT	_onstack(SB), 1, $-4
	MOV	f+8(FP), R9
	MOV	arg+16(FP), R10
	ADD	$-48, R8
	MOV	R2, 32(R8)
	MOV	R1, 40(R8)
	MOV	R8, R2
	MOV	R10, R8
	JAL	R1, (R9)
	MOV	40(R2), R1
	MOV	32(R2), R2
	RET
