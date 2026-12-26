#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include "lib.h"

/*
 * STACKS THAT ALL THREADS CAN SEE
 *
 * rfork(RFMEM) shares data, bss and heap, and gives the child a copy of the
 * stack segment, whatever one asks for.  So `&local' was another object in
 * another thread, and to hand a worker the address of a local is the usual
 * way to get an answer from it.
 *
 * In a program that has threads, main() therefore runs on a stack above the
 * bss, and each thread on one from malloc.  The kernel's stack segment stays,
 * with _callmain()'s frame at the top of it, and has a use: it is the one
 * piece of memory that is a thread's own, at the same address in each.  errno
 * is there, and privalloc()'s words.  Below that frame it is free, and that
 * is where a thread is made and where it ends, because
 *
 *  - after an rfork() both processes would be on the same shared stack, and
 *    on the stack segment they are not;
 *  - a thread cannot give back the stack it is running on.
 *
 * main() has to be on its stack before there is any thread: what it has
 * taken the address of cannot be moved.  So whether a program has threads is
 * known when it is linked.  _mainstack is a pointer without a value in
 * callmain.c, and with one here, and this file is only linked with
 * pthread_create() or pthread_exit().
 *
 * It needs _onstack(), in arch/.  The architectures without it are as they
 * were.  There is no guard page: Plan 9 has no way to make one.
 */
#ifdef _SHAREDSTACKS

enum {
	Mainstk	= 16*1024*1024,		/* USTKSIZE */
	Minstk	= 256*1024,
	Gap	= 32*1024,		/* more than what _callmain() has */
};

extern void	*sbrk(unsigned long);

char	*_privsp;

/* go(a) on a new stack, with a copy of the arguments on it */
static void
mainstack(void (*go)(Mainargs*), Mainargs *a)
{
	char *p, *top;
	uintptr_t n;
	size_t len;
	Mainargs *b;
	int i;

	n = 0;
	for(i = 0; i < a->argc; i++)
		n += strlen(a->argv[i]) + 1;
	p = sbrk(0);
	if(p == (void*)-1)
		return;
	/* the end of it, and so where malloc begins, at a multiple of 16 */
	n += Mainstk + (a->argc + 1)*sizeof(char*) + sizeof(Mainargs) + 64;
	n += -((uintptr_t)p + n) & 15;
	if(sbrk(n) == (void*)-1)
		return;
	top = p + n;

	for(i = 0; i < a->argc; i++){
		len = strlen(a->argv[i]) + 1;
		top -= len;
		memcpy(top, a->argv[i], len);
		a->argv[i] = top;
	}
	top = (char*)((uintptr_t)top & ~(uintptr_t)15);
	top -= (a->argc + 1)*sizeof(char*);
	memcpy(top, a->argv, (a->argc + 1)*sizeof(char*));
	p = top;
	top -= sizeof(Mainargs);
	top = (char*)((uintptr_t)top & ~(uintptr_t)15);
	b = (Mainargs*)top;
	*b = *a;
	b->argv = (char**)p;

	_privsp = (char*)(((uintptr_t)&b & ~(uintptr_t)15) - Gap);
	_onstack(top, (void(*)(void*))go, b);
}

void	(*_mainstack)(void (*)(Mainargs*), Mainargs*) = mainstack;

/* a stack for priv; 0 or an errno */
int
_threadstack(Thread *priv, const pthread_attr_t *attr)
{
	size_t n;
	char *p;

	if(_privsp == NULL)
		return 0;
	n = _THREADSTK;
	p = NULL;
	if(attr != NULL){
		if(attr->stacksize != 0)
			n = attr->stacksize;
		if(attr->ownstack)
			p = attr->stackaddr;
	}
	if(p == NULL){
		if(n < Minstk)
			n = Minstk;
		p = priv->stk = malloc(n);
		if(p == NULL)
			return EAGAIN;
	}
	priv->stktop = (char*)((uintptr_t)(p + n) & ~(uintptr_t)15);
	return 0;
}

/* f(priv), off the shared stacks */
void
_offstack(void (*f)(void*), Thread *priv)
{
	if(_privsp != NULL)
		_onstack(_privsp, f, priv);
	else
		(*f)(priv);
}

#else

int
_threadstack(Thread *priv, const pthread_attr_t *attr)
{
	return 0;
}

void
_offstack(void (*f)(void*), Thread *priv)
{
	(*f)(priv);
}

#endif
