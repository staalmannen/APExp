/*
 * fcsr: the flags in bits 0-4 (fflags, 1), the rounding in 5-7 (frm, 2)
 */
TEXT	setfcr(SB), 1, $-4
	SRL	$5, R8
	AND	$7, R8
	MOV	R8, CSR(2)
	RET

TEXT	getfcr(SB), 1, $-4
	MOV	CSR(2), R8
	SLL	$5, R8
	RET

TEXT	getfsr(SB), 1, $-4
	MOV	CSR(1), R8
	RET

TEXT	setfsr(SB), 1, $-4
	AND	$31, R8
	MOV	R8, CSR(1)
	RET
