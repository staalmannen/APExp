/*
 * Compare and swap for a machine whose instructions for it are not used yet:
 * one lock.  Right between threads; not between processes that share memory in
 * another way.
 */
#include <stddef.h>	/* for the name of the machine */
#if !defined(__x86_64__) && !defined(__i386__) && !defined(__arm64__) && !defined(__riscv)
#include <lock.h>
#include "atomimpl.h"

static Lock l;

#define CAS(name, type, arg)\
int name(type *p, type *old, arg new)\
{\
	int r;\
	lock(&l);\
	r = *p == *old;\
	if(r)\
		*p = new;\
	else\
		*old = *p;\
	unlock(&l);\
	return r;\
}

CAS(_cas1, u8, u32)
CAS(_cas2, u16, u32)
CAS(_cas4, u32, u32)
CAS(_cas8, u64, u64)

void
__sync_synchronize(void)
{
	lock(&l);
	unlock(&l);
}
#else
extern int _cas4(unsigned int*, unsigned int*, unsigned int);
#endif
