#ifndef __UCONTEXT_ARCH_H
#define __UCONTEXT_ARCH_H

/*
 * riscv64 machine context for <ucontext.h>, as arch/riscv64/ucontext.s and
 * makecontext.c in libap have it.  Four of the eight are used.
 */
typedef struct mcontext_t {
	unsigned long long mc_regs[8];
} mcontext_t;

#define _MC_SP	0
#define _MC_PC	1
#define _MC_ARG	2	/* R0: the first argument, or the value returned */
#define _MC_LR	3	/* where a new function returns to */

#endif /* __UCONTEXT_ARCH_H */
