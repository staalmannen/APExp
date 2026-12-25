/*
 * makecontext() for 386, and the function a context returns through.
 * ucontext.s has the rest; ../amd64/makecontext.c explains the design.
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

/* the offset that ucontext.s knows */
typedef char _uc_layout_assert[
	(offsetof(ucontext_t, uc_mcontext) == 0
	 && offsetof(ucontext_t, uc_sigmask) == 8) ? 1 : -1];

/*
 * The frame, upwards from where SP is when the function starts:
 *
 *	base[0]			the return address, _ctxreturn
 *	base[1..UC_ARGMAX]	the arguments
 *	base[UC_ARGMAX+1]	the ucontext
 *
 * The RET takes base[0], so _ctxreturn sees &base[1].
 */
#define UC_ARGMAX	8
#define UC_SLOTS	(UC_ARGMAX + 2)

/* a marker for ucontext-test.c */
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
	uintptr_t *base, top;
	va_list ap;
	int i;

	if(ucp == 0)
		ucdie("null context");
	if(func == 0)
		ucdie("null function");
	if(argc < 0 || argc > UC_ARGMAX)
		ucdie("more arguments than this port passes");
	if(ucp->uc_stack.ss_sp == 0 || ucp->uc_stack.ss_size < UC_SLOTS*4 + 64)
		ucdie("stack missing or too small");

	top = (uintptr_t)ucp->uc_stack.ss_sp + ucp->uc_stack.ss_size;
	top &= ~(uintptr_t)15;
	base = (uintptr_t *)top - UC_SLOTS;

	base[0] = (uintptr_t)_ctxreturn;
	va_start(ap, argc);
	for(i = 1; i <= UC_ARGMAX; i++)
		base[i] = i <= argc ? va_arg(ap, uintptr_t) : 0;
	va_end(ap);
	base[UC_ARGMAX+1] = (uintptr_t)ucp;

	/* setcontext() adds 4, as a RET does */
	ucp->uc_mcontext.mc_regs[_MC_SP] = (uintptr_t)base - 4;
	ucp->uc_mcontext.mc_regs[_MC_PC] = (uintptr_t)func;
}

void
_ctxfinish(void *sp)
{
	ucontext_t *ucp;

	ucp = ((ucontext_t **)sp)[UC_ARGMAX];
	if(ucp != 0 && ucp->uc_link != 0)
		setcontext(ucp->uc_link);
	exit(0);
}
