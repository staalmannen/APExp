#ifndef __UCONTEXT_ARCH_H
#define __UCONTEXT_ARCH_H

/*
 * 386 machine context for <ucontext.h>. 8c keeps no register across a call
 * and has no external registers. The order is known to ucontext.s.
 */
typedef struct mcontext_t {
	unsigned long mc_regs[2];
} mcontext_t;

#define _MC_SP	0
#define _MC_PC	1

#endif /* __UCONTEXT_ARCH_H */
