/*
 * int _casN(uN *p, uN *old, uN new)
 * *p == *old? *p = new, 1: *old = *p, 0.  See builtin/atomimpl.h.
 */
TEXT	_cas1(SB), $0
	MOVQ	old+8(FP), DX
	MOVL	new+16(FP), CX
	MOVB	(DX), AX
	LOCK
	CMPXCHGB CX, (RARG)
	JNE	_no1
	MOVL	$1, AX
	RET
_no1:
	MOVB	AX, (DX)
	XORL	AX, AX
	RET

TEXT	_cas2(SB), $0
	MOVQ	old+8(FP), DX
	MOVL	new+16(FP), CX
	MOVW	(DX), AX
	LOCK
	CMPXCHGW CX, (RARG)
	JNE	_no2
	MOVL	$1, AX
	RET
_no2:
	MOVW	AX, (DX)
	XORL	AX, AX
	RET

TEXT	_cas4(SB), $0
	MOVQ	old+8(FP), DX
	MOVL	new+16(FP), CX
	MOVL	(DX), AX
	LOCK
	CMPXCHGL CX, (RARG)
	JNE	_no4
	MOVL	$1, AX
	RET
_no4:
	MOVL	AX, (DX)
	XORL	AX, AX
	RET

TEXT	_cas8(SB), $0
	MOVQ	old+8(FP), DX
	MOVQ	new+16(FP), CX
	MOVQ	(DX), AX
	LOCK
	CMPXCHGQ CX, (RARG)
	JNE	_no8
	MOVL	$1, AX
	RET
_no8:
	MOVQ	AX, (DX)
	XORL	AX, AX
	RET

TEXT	__sync_synchronize(SB), $0
	MFENCE
	RET
