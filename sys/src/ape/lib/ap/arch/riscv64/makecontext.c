/*
 * makecontext for riscv64, and the function that a context returns through.
 * arch/amd64/makecontext.c has the reasons; what differs is the frame, for
 * the return address is in a register here:
 *
 *	base[0]              where func may put the link
 *	base[1]              the slot of the first argument, which is in R8
 *	base[2..UC_ARGMAX]   the others, at 8(FP) upwards
 *	base[UC_ARGMAX+1]    the ucontext this frame belongs to
 *
 * func begins with SP = base and leaves with it, to _ctxreturn. UC_SLOTS is
 * even, because SP has to be a multiple of 16.
 */
#include "lib.h"
#include <ucontext.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

extern void _ctxreturn(void);

/* what ucontext.s knows */
typedef char _uc_layout_assert[
	(offsetof(ucontext_t, uc_mcontext) == 0
	 && offsetof(ucontext_t, uc_sigmask) == 64) ? 1 : -1];

#define UC_ARGMAX	8
#define UC_SLOTS	(UC_ARGMAX + 2)

int
_ucmark(void)
{
	return 1;
}

static void
ucdie(const char *msg)
{
	write(2, "makecontext: ", 13);
	write(2, msg, strlen(msg));
	write(2, "\n", 1);
	abort();
}

void
makecontext(ucontext_t *ucp, void (*func)(void), int argc, ...)
{
	unsigned long long *base, v;
	uintptr_t top;
	va_list ap;
	int i;

	if(ucp == 0)
		ucdie("null context");
	if(func == 0)
		ucdie("null function");
	if(argc < 0 || argc > UC_ARGMAX)
		ucdie("more arguments than this port passes");
	if(ucp->uc_stack.ss_sp == 0 || ucp->uc_stack.ss_size < UC_SLOTS*8 + 64)
		ucdie("stack missing or too small");

	top = (uintptr_t)ucp->uc_stack.ss_sp + (uintptr_t)ucp->uc_stack.ss_size;
	top &= ~(uintptr_t)15;
	base = (unsigned long long *)(top - UC_SLOTS*8);
	for(i = 0; i <= UC_ARGMAX; i++)
		base[i] = 0;
	base[UC_ARGMAX+1] = (uintptr_t)ucp;

	/* the whole slot of each argument, so that a pointer comes through */
	ucp->uc_mcontext.mc_regs[_MC_ARG] = 0;
	va_start(ap, argc);
	for(i = 0; i < argc; i++){
		v = (unsigned long long)va_arg(ap, long long);
		if(i == 0)
			ucp->uc_mcontext.mc_regs[_MC_ARG] = v;
		else
			base[i+1] = v;
	}
	va_end(ap);

	ucp->uc_mcontext.mc_regs[_MC_SP] = (uintptr_t)base;
	ucp->uc_mcontext.mc_regs[_MC_PC] = (uintptr_t)func;
	ucp->uc_mcontext.mc_regs[_MC_LR] = (uintptr_t)_ctxreturn;
}

void
_ctxfinish(void *sp)
{
	ucontext_t *ucp;

	ucp = ((ucontext_t **)sp)[UC_ARGMAX+1];
	if(ucp != 0 && ucp->uc_link != 0)
		setcontext(ucp->uc_link);
	exit(0);
}
