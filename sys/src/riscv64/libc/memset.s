/* void *memset(void *d, int c, size_t n) */
TEXT memset(SB), 1, $-4
	MOVBU	c+8(FP), R9
	MOV	n+16(FP), R10
	MOV	R8, R11
	ADD	R8, R10			/* the end */
	SLL	$8, R9, R12
	OR	R12, R9
	SLL	$16, R9, R12
	OR	R12, R9
	SLL	$32, R9, R12
	OR	R12, R9
_a:
	BEQ	R10, R11, _ret
	AND	$7, R11, R12
	BEQ	R12, _w
	MOVB	R9, (R11)
	ADD	$1, R11
	JMP	_a
_w:
	ADD	$-32, R10, R13
	SUB	R11, R10, R12
	SRL	$5, R12
	BEQ	R12, _d
_w1:
	MOV	R9, 0(R11)
	MOV	R9, 8(R11)
	MOV	R9, 16(R11)
	MOV	R9, 24(R11)
	ADD	$32, R11
	BLEU	R13, R11, _w1		/* R11 <= R13 */
_d:
	ADD	$-8, R10, R13
	SUB	R11, R10, R12
	SRL	$3, R12
	BEQ	R12, _b
_d1:
	MOV	R9, 0(R11)
	ADD	$8, R11
	BLEU	R13, R11, _d1
_b:
	BEQ	R10, R11, _ret
	MOVB	R9, (R11)
	ADD	$1, R11
	JMP	_b
_ret:
	RET
