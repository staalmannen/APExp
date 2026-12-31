struct Ureg {
	union {
		uvlong	pc;	/* interrupted addr */
		uvlong	r0;
	};
	union {
		uvlong	r1;
		uvlong	link;
	};
	union {
		uvlong	r2;
		uvlong	sp;
	};
	uvlong	r3;	/* sb */
	uvlong	r4;
	uvlong	r5;
	uvlong	r6;
	uvlong	r7;
	union {
		uvlong	r8;
		uvlong	arg;	/* first argument, value returned */
	};
	uvlong	r9;
	uvlong	r10;
	uvlong	r11;
	uvlong	r12;
	uvlong	r13;
	uvlong	r14;
	uvlong	r15;
	uvlong	r16;
	uvlong	r17;
	uvlong	r18;
	uvlong	r19;
	uvlong	r20;
	uvlong	r21;
	uvlong	r22;
	uvlong	r23;
	uvlong	r24;
	uvlong	r25;
	uvlong	r26;
	uvlong	r27;
	uvlong	r28;
	uvlong	r29;
	uvlong	r30;
	uvlong	r31;
	uvlong	status;
	uvlong	cause;	/* of exception */
	uvlong	tval;	/* address of a fault */
};
