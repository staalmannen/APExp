/*
 * void *memmove(void *d, void *s, size_t n), and memcpy.  Eight bytes at a
 * time when both can be aligned: a machine need not have more than that.
 */
TEXT memcpy(SB), 1, $-4
TEXT memmove(SB), 1, $-4
	MOV	s+8(FP), R9
	MOV	n+16(FP), R10
	MOV	R8, R11
	BEQ	R10, _ret
	XOR	R9, R11, R14
	AND	$7, R14			/* 0: they can be aligned together */
	BGTU	R9, R11, _back		/* R11 > R9 */

	BNE	R14, _fb
_fa:
	AND	$7, R11, R12
	BEQ	R12, _f32
	MOVBU	(R9), R13
	MOVB	R13, (R11)
	ADD	$1, R9
	ADD	$1, R11
	ADD	$-1, R10
	BNE	R10, _fa
	RET
_f32:
	SRL	$5, R10, R12
	BEQ	R12, _f8
_f321:
	MOV	0(R9), R13
	MOV	8(R9), R14
	MOV	16(R9), R15
	MOV	24(R9), R16
	MOV	R13, 0(R11)
	MOV	R14, 8(R11)
	MOV	R15, 16(R11)
	MOV	R16, 24(R11)
	ADD	$32, R9
	ADD	$32, R11
	ADD	$-1, R12
	BNE	R12, _f321
	AND	$31, R10
_f8:
	SRL	$3, R10, R12
	BEQ	R12, _f7
_f81:
	MOV	0(R9), R13
	MOV	R13, 0(R11)
	ADD	$8, R9
	ADD	$8, R11
	ADD	$-1, R12
	BNE	R12, _f81
_f7:
	AND	$7, R10
	BEQ	R10, _ret
_fb:
	MOVBU	(R9), R13
	MOVB	R13, (R11)
	ADD	$1, R9
	ADD	$1, R11
	ADD	$-1, R10
	BNE	R10, _fb
	RET

_back:
	ADD	R10, R9
	ADD	R10, R11
	BNE	R14, _bb
_ba:
	AND	$7, R11, R12
	BEQ	R12, _b8
	ADD	$-1, R9
	ADD	$-1, R11
	MOVBU	(R9), R13
	MOVB	R13, (R11)
	ADD	$-1, R10
	BNE	R10, _ba
	RET
_b8:
	SRL	$3, R10, R12
	BEQ	R12, _b7
_b81:
	ADD	$-8, R9
	ADD	$-8, R11
	MOV	0(R9), R13
	MOV	R13, 0(R11)
	ADD	$-1, R12
	BNE	R12, _b81
_b7:
	AND	$7, R10
	BEQ	R10, _ret
_bb:
	ADD	$-1, R9
	ADD	$-1, R11
	MOVBU	(R9), R13
	MOVB	R13, (R11)
	ADD	$-1, R10
	BNE	R10, _bb
_ret:
	RET
