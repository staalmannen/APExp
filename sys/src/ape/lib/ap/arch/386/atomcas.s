/*
 * int _casN(uN *p, uN *old, uN new)
 * *p == *old? *p = new, 1: *old = *p, 0.  See builtin/atomimpl.h.
 */
TEXT	_cas1(SB), $0
	MOVL	p+0(FP), BX
	MOVL	old+4(FP), DX
	MOVL	new+8(FP), CX
	MOVB	(DX), AX
	LOCK
	CMPXCHGB CX, (BX)
	JNE	_no1
	MOVL	$1, AX
	RET
_no1:
	MOVB	AX, (DX)
	XORL	AX, AX
	RET

TEXT	_cas2(SB), $0
	MOVL	p+0(FP), BX
	MOVL	old+4(FP), DX
	MOVL	new+8(FP), CX
	MOVW	(DX), AX
	LOCK
	CMPXCHGW CX, (BX)
	JNE	_no2
	MOVL	$1, AX
	RET
_no2:
	MOVW	AX, (DX)
	XORL	AX, AX
	RET

TEXT	_cas4(SB), $0
	MOVL	p+0(FP), BX
	MOVL	old+4(FP), DX
	MOVL	new+8(FP), CX
	MOVL	(DX), AX
	LOCK
	CMPXCHGL CX, (BX)
	JNE	_no4
	MOVL	$1, AX
	RET
_no4:
	MOVL	AX, (DX)
	XORL	AX, AX
	RET

/* CMPXCHG8B compares DX:AX and stores CX:BX */
TEXT	_cas8(SB), $0
	MOVL	p+0(FP), DI
	MOVL	old+4(FP), SI
	MOVL	0(SI), AX
	MOVL	4(SI), DX
	MOVL	new+8(FP), BX
	MOVL	new+12(FP), CX
	LOCK
	CMPXCHG8B (DI)
	JNE	_no8
	MOVL	$1, AX
	RET
_no8:
	MOVL	AX, 0(SI)
	MOVL	DX, 4(SI)
	XORL	AX, AX
	RET

/* any locked instruction is a fence, on a machine without MFENCE too */
TEXT	__sync_synchronize(SB), $0
	LOCK
	ADDL	$0, 0(SP)
	RET
