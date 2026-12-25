/*
 * 386 context switch for <ucontext.h>. ../amd64/ucontext.s says why these
 * are assembly and why the restore must not write to the stack.
 *
 * Arguments are on the stack, 8c keeps nothing in a register across a call,
 * so SP, the PC and the signal mask are all there is to a context.
 */

#define	UC_MASK	8		/* offsetof(ucontext_t, uc_sigmask) */

TEXT	getcontext(SB), $0
	MOVL	ucp+0(FP), BX
	MOVL	_psigblocked(SB), AX	/* the value, not the address */
	MOVL	AX, UC_MASK(BX)
	MOVL	SP, 0(BX)
	MOVL	0(SP), AX		/* the caller's PC */
	MOVL	AX, 4(BX)
	MOVL	$0, AX
	RET

TEXT	swapcontext(SB), $0
	MOVL	oucp+0(FP), BX
	MOVL	ucp+4(FP), CX
	MOVL	_psigblocked(SB), AX
	MOVL	AX, UC_MASK(BX)
	MOVL	SP, 0(BX)
	MOVL	0(SP), AX
	MOVL	AX, 4(BX)
	MOVL	UC_MASK(CX), AX
	MOVL	AX, _psigblocked(SB)
	MOVL	0(CX), SP
	ADDL	$4, SP			/* what a RET takes away */
	MOVL	4(CX), CX
	MOVL	$0, AX			/* getcontext or swapcontext returns 0 */
	JMP	CX

TEXT	setcontext(SB), $0
	MOVL	ucp+0(FP), CX
	MOVL	UC_MASK(CX), AX
	MOVL	AX, _psigblocked(SB)
	MOVL	0(CX), SP
	ADDL	$4, SP			/* what a RET takes away */
	MOVL	4(CX), CX
	MOVL	$0, AX			/* getcontext or swapcontext returns 0 */
	JMP	CX

/*
 * Where a makecontext'd function returns to, by a RET. The stack pointer it
 * leaves is the argument of _ctxfinish(), which knows the frame.
 */
TEXT	_ctxreturn(SB), $4
	LEAL	4(SP), AX
	MOVL	AX, 0(SP)
	CALL	_ctxfinish(SB)
	RET
