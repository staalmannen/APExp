GLOBL	_tos(SB), $8

TEXT	_main(SB), 1, $-4
	ADD	$-16, R2
	MOV	$setSB(SB), R3
	MOV	R8, _tos(SB)

	/* round to nearest, no flags: what POSIX programs expect */
	MOV	R0, CSR(3)

	MOV	$_apemain(SB), R8

	MOV	R0, R1
	JMP	_callmain(SB)
