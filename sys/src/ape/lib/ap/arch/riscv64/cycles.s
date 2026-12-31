/* time, which programs may always read; cycle they may not */
TEXT _cycles(SB), 1, $-4
	MOV	CSR(0xC01), R9
	MOV	R9, 0(R8)
	RET
