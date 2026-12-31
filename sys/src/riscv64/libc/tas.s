TEXT	_tas(SB), 1, $-4
	MOV	$1, R9
	SWAP_W	R9, R8, R8
	RET

TEXT	_barrier(SB), 1, $-4
	WORD	$0x0330000f	/* fence rw,rw */
	RET
