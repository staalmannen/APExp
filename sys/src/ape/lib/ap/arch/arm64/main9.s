#define	FPCR	SPR(((3<<19)|(3<<16)|(4<<12)|(4<<8)|(0<<5)))

GLOBL	_tos(SB), $8

TEXT	_main(SB), 1, $0
	SUB	$16, SP
	MOV	$setSB(SB), R28
	MOV	R0, _tos(SB)

	/* round to nearest, no traps, denormals: what POSIX programs expect */
	MOV	$0, R1
	MSR	R1, FPCR

	MOV	$_apemain(SB), R0

	MOV	$0, R30
	B	_callmain(SB)
