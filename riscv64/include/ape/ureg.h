#ifndef __UREG_H
#define __UREG_H
#if !defined(_PLAN9_SOURCE)
    This header file is an extension to ANSI/POSIX
#endif

/*
 * As /riscv64/include/ureg.h: the registers in order, with pc in the place
 * of the one that is always 0.
 */
struct Ureg {
	union {
		unsigned long long	pc;	/* interrupted addr */
		unsigned long long	r0;
	};
	union {
		unsigned long long	r1;
		unsigned long long	link;
	};
	union {
		unsigned long long	r2;
		unsigned long long	sp;
	};
	unsigned long long	r3;	/* sb */
	unsigned long long	r4;
	unsigned long long	r5;
	unsigned long long	r6;
	unsigned long long	r7;
	union {
		unsigned long long	r8;
		unsigned long long	arg;	/* first argument, value returned */
	};
	unsigned long long	r9;
	unsigned long long	r10;
	unsigned long long	r11;
	unsigned long long	r12;
	unsigned long long	r13;
	unsigned long long	r14;
	unsigned long long	r15;
	unsigned long long	r16;
	unsigned long long	r17;
	unsigned long long	r18;
	unsigned long long	r19;
	unsigned long long	r20;
	unsigned long long	r21;
	unsigned long long	r22;
	unsigned long long	r23;
	unsigned long long	r24;
	unsigned long long	r25;
	unsigned long long	r26;
	unsigned long long	r27;
	unsigned long long	r28;
	unsigned long long	r29;
	unsigned long long	r30;
	unsigned long long	r31;
	unsigned long long	status;
	unsigned long long	cause;	/* of exception */
	unsigned long long	tval;	/* address of a fault */
};

#endif
