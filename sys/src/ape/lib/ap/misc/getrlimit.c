#include <sys/types.h>	/* __x86_64__ */
#include <sys/resource.h>
#include <stddef.h>
#include <errno.h>

/*
 * getrlimit / setrlimit stubs for Plan9/APExp.
 *
 * Plan9 has no resource limit concept. getrlimit returns RLIM_INFINITY
 * for all limits except RLIMIT_NOFILE, where we report the APE OPEN_MAX,
 * and RLIMIT_STACK: nobody can change that one, but it is there, USTKSIZE
 * in the kernel's mem.h.  A program that plans its recursion with this
 * call must not hear "infinite".
 * setrlimit silently succeeds (requests are ignored).
 */

#ifndef OPEN_MAX
#define OPEN_MAX 128
#endif

/*
 * USTKSIZE in 9front's /sys/src/9/{*}/mem.h: 16MB for pc, pc64 and every
 * arm64 kernel, 8MB for the older arm and mips ones, 4MB for power.
 */
#if defined(__x86_64__) || defined(__i386__) || defined(__arm64__) || defined(__riscv)
#define STACKMAX	(16*1024*1024)
#else
#define STACKMAX	(4*1024*1024)
#endif

int
getrlimit(int resource, struct rlimit *rlp)
{
	if(rlp == NULL){
		errno = EFAULT;
		return -1;
	}
	rlp->rlim_cur = RLIM_INFINITY;
	rlp->rlim_max = RLIM_INFINITY;
	if(resource == RLIMIT_NOFILE){
		rlp->rlim_cur = OPEN_MAX;
		rlp->rlim_max = OPEN_MAX;
	}
	if(resource == RLIMIT_STACK){
		rlp->rlim_cur = STACKMAX;
		rlp->rlim_max = STACKMAX;
	}
	return 0;
}

int
setrlimit(int resource, const struct rlimit *rlp)
{
	(void)resource;
	(void)rlp;
	return 0;
}
