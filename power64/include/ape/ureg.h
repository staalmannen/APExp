#ifndef __UREG_H
#define __UREG_H
#if !defined(_PLAN9_SOURCE)
    This header file is an extension to ANSI/POSIX
#endif

/* as the kernel has it: /power64/include/ureg.h */
struct Ureg
{	unsigned long long	cause;
	union { unsigned long long	srr1; unsigned long long status;};
	unsigned long long	pc;	/* SRR0 */
	unsigned long long	unused;
	unsigned long long	lr;
	unsigned int	pad;
	unsigned int	cr;
	unsigned long long	xer;
	unsigned long long	ctr;
	unsigned long long	r0;
	union{ unsigned long long r1;	unsigned long long	sp;	unsigned long long	usp; };
	unsigned long long	r2;
	unsigned long long	r3;
	unsigned long long	r4;
	unsigned long long	r5;
	unsigned long long	r6;
	unsigned long long	r7;
	unsigned long long	r8;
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
};

#endif
