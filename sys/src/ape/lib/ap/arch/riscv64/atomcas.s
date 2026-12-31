/*
 * int _casN(uN *p, uN *old, uN new)
 * *p == *old? *p = new, 1: *old = *p, 0.  See builtin/atomimpl.h.
 *
 * There are LR and SC for 4 and 8 bytes only, so 1 and 2 are done inside the
 * 4 they lie in.
 */
#define FENCE	WORD	$0x0330000f	/* rw,rw */

TEXT	_cas1(SB), 1, $-4
	MOV	old+8(FP), R9
	MOVBU	new+16(FP), R10
	MOVBU	(R9), R11
	MOV	$0xff, R16
	MOV	$1, R17
	JMP	_part

TEXT	_cas2(SB), 1, $-4
	MOV	old+8(FP), R9
	MOVHU	new+16(FP), R10
	MOVHU	(R9), R11
	MOV	$0xffff, R16
	MOV	$2, R17
_part:
	AND	$3, R8, R14
	SLL	$3, R14
	AND	$-4, R8, R15
	SLLW	R14, R10
	SLLW	R14, R11
	SLLW	R14, R16
	FENCE
_loop1:
	LR_W	R0, R15, R12
	AND	R16, R12, R13
	BNE	R11, R13, _no1
	XOR	R11, R12
	OR	R10, R12
	SC_W	R12, R15, R13
	BNE	R13, _loop1
	JMP	_yes
_no1:
	SRLW	R14, R13
	AND	$1, R17
	BEQ	R17, _no2
	MOVB	R13, (R9)
	JMP	_no
_no2:
	MOVH	R13, (R9)
	JMP	_no

TEXT	_cas4(SB), 1, $-4
	MOV	old+8(FP), R9
	MOVW	new+16(FP), R10
	MOVW	(R9), R11
	FENCE
_loop4:
	LR_W	R0, R8, R12
	BNE	R11, R12, _no4
	SC_W	R10, R8, R13
	BNE	R13, _loop4
	JMP	_yes
_no4:
	MOVW	R12, (R9)
	JMP	_no

TEXT	_cas8(SB), 1, $-4
	MOV	old+8(FP), R9
	MOV	new+16(FP), R10
	MOV	(R9), R11
	FENCE
_loop8:
	LR_D	R0, R8, R12
	BNE	R11, R12, _no8
	SC_D	R10, R8, R13
	BNE	R13, _loop8
_yes:
	FENCE
	MOV	$1, R8
	RET
_no8:
	MOV	R12, (R9)
_no:
	FENCE
	MOV	R0, R8
	RET

TEXT	__sync_synchronize(SB), 1, $-4
	FENCE
	RET
