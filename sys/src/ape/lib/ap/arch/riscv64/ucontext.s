/*
 * getcontext, setcontext and swapcontext for riscv64.  arch/amd64/ucontext.s
 * says why they are assembly and not C.
 *
 * As with setjmp, SP and the return address are all there is to save: jc
 * keeps nothing in a register across a call, and R3 is the same in the
 * whole program.  But a new function needs its first argument, in R8, and
 * a place to return to, in R1; so those have a slot too.  In a context that
 * was saved they are 0, which getcontext then returns, and its own R1.
 */
#define	UC_MASK	64		/* offsetof(ucontext_t, uc_sigmask) */

TEXT	getcontext(SB), 1, $-4
	MOVW	_psigblocked(SB), R9
	MOVW	R9, UC_MASK(R8)
	MOV	R2, 0(R8)
	MOV	R1, 8(R8)
	MOV	R0, 16(R8)
	MOV	R1, 24(R8)
	MOV	R0, R8
	RET

TEXT	swapcontext(SB), 1, $-4
	MOV	ucp+8(FP), R10
	MOVW	_psigblocked(SB), R9
	MOVW	R9, UC_MASK(R8)
	MOV	R2, 0(R8)
	MOV	R1, 8(R8)
	MOV	R0, 16(R8)
	MOV	R1, 24(R8)
	MOV	R10, R8
	/* wet floor */

TEXT	setcontext(SB), 1, $-4
	MOVW	UC_MASK(R8), R9
	MOVW	R9, _psigblocked(SB)
	MOV	0(R8), R2
	MOV	8(R8), R10
	MOV	24(R8), R1
	MOV	16(R8), R8
	JMP	(R10)

/* where the function of a makecontext() returns to; SP is the frame's */
TEXT	_ctxreturn(SB), 1, $-4
	MOV	R2, R8
	JMP	_ctxfinish(SB)
