TEXT	_main(SB), 1, $-4
	ADD	$-16, R2
	MOV	$setSB(SB), R3
	MOV	R8, _tos(SB)

	MOV	$main(SB), R8

	MOV	R0, R1
	JMP	_callmain(SB)
