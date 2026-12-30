/*
 * getcontext, setcontext and swapcontext for arm64.  arch/amd64/ucontext.s
 * says why they are assembly and not C.
 *
 * As with setjmp, SP and the return address are all there is to save: 7c
 * keeps nothing in a register across a call, and R28 is the same in the
 * whole program.  But a new function needs its first argument, in R0, and
 * a place to return to, in LR; so those have a slot too.  In a context that
 * was saved they are 0, which getcontext then returns, and its own LR.
 */
#define	UC_MASK	64		/* offsetof(ucontext_t, uc_sigmask) */

TEXT	getcontext(SB), 1, $-4
	MOVW	_psigblocked(SB), R1
	MOVW	R1, UC_MASK(R0)
	MOV	SP, R1
	MOV	R1, 0(R0)
	MOV	LR, 8(R0)
	MOV	$0, R1
	MOV	R1, 16(R0)
	MOV	LR, 24(R0)
	MOV	$0, R0
	RETURN

TEXT	swapcontext(SB), 1, $-4
	MOV	ucp+8(FP), R2
	MOVW	_psigblocked(SB), R1
	MOVW	R1, UC_MASK(R0)
	MOV	SP, R1
	MOV	R1, 0(R0)
	MOV	LR, 8(R0)
	MOV	$0, R1
	MOV	R1, 16(R0)
	MOV	LR, 24(R0)
	MOV	R2, R0
	/* wet floor */

TEXT	setcontext(SB), 1, $-4
	MOVW	UC_MASK(R0), R1
	MOVW	R1, _psigblocked(SB)
	MOV	0(R0), R1
	MOV	8(R0), R2
	MOV	24(R0), LR
	MOV	16(R0), R0
	MOV	R1, SP
	B	(R2)

/* where the function of a makecontext() returns to; SP is the frame's */
TEXT	_ctxreturn(SB), 1, $-4
	MOV	SP, R0
	B	_ctxfinish(SB)
