/*
 * int _casN(uN *p, uN *old, uN new)
 * *p == *old? *p = new, 1: *old = *p, 0.  See builtin/atomimpl.h.
 */
#define ISH	$0xB

TEXT	_cas1(SB), 1, $-4
	MOV	old+8(FP), R1
	MOVWU	new+16(FP), R2
	MOVBU	(R1), R3
	DMB	ISH
_loop1:
	LDXRB	(R0), R4
	CMP	R3, R4
	BNE	_no1
	STXRB	R2, (R0), R5
	CBNZ	R5, _loop1
	B	_yes
_no1:
	MOVB	R4, (R1)
	B	_no

TEXT	_cas2(SB), 1, $-4
	MOV	old+8(FP), R1
	MOVWU	new+16(FP), R2
	MOVHU	(R1), R3
	DMB	ISH
_loop2:
	LDXRH	(R0), R4
	CMP	R3, R4
	BNE	_no2
	STXRH	R2, (R0), R5
	CBNZ	R5, _loop2
	B	_yes
_no2:
	MOVH	R4, (R1)
	B	_no

TEXT	_cas4(SB), 1, $-4
	MOV	old+8(FP), R1
	MOVWU	new+16(FP), R2
	MOVWU	(R1), R3
	DMB	ISH
_loop4:
	LDXRW	(R0), R4
	CMP	R3, R4
	BNE	_no4
	STXRW	R2, (R0), R5
	CBNZ	R5, _loop4
	B	_yes
_no4:
	MOVW	R4, (R1)
	B	_no

TEXT	_cas8(SB), 1, $-4
	MOV	old+8(FP), R1
	MOV	new+16(FP), R2
	MOV	(R1), R3
	DMB	ISH
_loop8:
	LDXR	(R0), R4
	CMP	R3, R4
	BNE	_no8
	STXR	R2, (R0), R5
	CBNZ	R5, _loop8
_yes:
	DMB	ISH
	MOV	$1, R0
	RETURN
_no8:
	MOV	R4, (R1)
_no:
	CLREX
	DMB	ISH
	MOV	$0, R0
	RETURN

TEXT	__sync_synchronize(SB), 1, $-4
	DMB	ISH
	RETURN
