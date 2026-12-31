GLOBL	_tos(SB), $8

TEXT	_mainp(SB), 1, $-4
	ADD	$-16, R2
	MOV	$setSB(SB), R3
	MOV	R8, _tos(SB)

	MOV	$_profmain(SB), R8

	MOV	R0, R1
	JMP	_callmain(SB)

TEXT	_callpc(SB), 1, $-4
	MOV	0(R2), R8
TEXT	_saveret(SB), 1, $-4
TEXT	_savearg(SB), 1, $-4
	RET
