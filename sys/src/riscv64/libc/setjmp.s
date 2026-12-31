TEXT setjmp(SB), 1, $-4
	MOV	R1, 8(R8)
	MOV	R2, 0(R8)
	MOV	R0, R8
	RET

TEXT longjmp(SB), 1, $-4
	MOVW	arg+8(FP), R9
	MOV	8(R8), R1
	MOV	0(R8), R2
	MOV	R9, R8
	BNE	R8, _ret
	MOV	$1, R8
_ret:
	RET
