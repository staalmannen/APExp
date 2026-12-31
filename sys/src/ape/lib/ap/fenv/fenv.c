#include <sys/types.h>	/* __x86_64__, __i386__ */
#include <fenv.h>

#if defined(__x86_64__) || defined(__i386__)
/*
 * amd64, over Plan 9's getfcr and friends (arch/amd64/getfcr.s), which
 * read and write MXCSR.  All floating point is SSE under kencc, so the
 * x87 unit, which fenv_t also has room for, is never touched.
 *
 * The status bits are the FE_* values as they stand; the rounding bits
 * are FE_* moved up by three.  The trap enables of the control word have
 * the opposite sense of MXCSR's masks; getfcr.s sees to that.
 *
 * 386 is the x87 unit, with the same bits and the rounding ones in the
 * place that FE_* has.  Its precision is that of a double, as main9.s has it.
 */
extern unsigned long	getfcr(void);
extern unsigned long	getfsr(void);
extern void	setfcr(unsigned long);
extern void	setfsr(unsigned long);

#ifdef __i386__
enum { Rshift = 0, Fcrdfl = 0x200 };
#else
enum { Rshift = 3, Fcrdfl = 0 };
#endif

int feclearexcept(int mask)
{
	setfsr(getfsr() & ~(mask & FE_ALL_EXCEPT));
	return 0;
}

int feraiseexcept(int mask)
{
	setfsr(getfsr() | (mask & FE_ALL_EXCEPT));
	return 0;
}

int fetestexcept(int mask)
{
	return (int)getfsr() & mask & FE_ALL_EXCEPT;
}

int fegetround(void)
{
	return (getfcr() >> Rshift) & FE_TOWARDZERO;
}

int __fesetround(int r)
{
	setfcr((getfcr() & ~((unsigned long)FE_TOWARDZERO << Rshift)) |
		((unsigned long)r << Rshift));
	return 0;
}

int fegetenv(fenv_t *envp)
{
	envp->__control_word = getfcr();
	envp->__status_word = getfsr();
	return 0;
}

int fesetenv(const fenv_t *envp)
{
	/* as main9.s starts every program: nearest, no traps, no flags */
	if(envp == FE_DFL_ENV){
		setfcr(Fcrdfl);
		setfsr(0);
		return 0;
	}
	setfcr(envp->__control_word);
	setfsr(envp->__status_word);
	return 0;
}
#elif defined(__arm64__)
/*
 * FPCR and FPSR (arch/arm64/getfcr.s).  The bits of both are the FE_* values
 * as they stand.
 */
extern unsigned long	getfcr(void);
extern unsigned long	getfsr(void);
extern void	setfcr(unsigned long);
extern void	setfsr(unsigned long);

int feclearexcept(int mask)
{
	setfsr(getfsr() & ~(mask & FE_ALL_EXCEPT));
	return 0;
}

int feraiseexcept(int mask)
{
	setfsr(getfsr() | (mask & FE_ALL_EXCEPT));
	return 0;
}

int fetestexcept(int mask)
{
	return (int)getfsr() & mask & FE_ALL_EXCEPT;
}

int fegetround(void)
{
	return getfcr() & FE_TOWARDZERO;
}

int __fesetround(int r)
{
	setfcr((getfcr() & ~(unsigned long)FE_TOWARDZERO) | r);
	return 0;
}

int fegetenv(fenv_t *envp)
{
	envp->__fpcr = getfcr();
	envp->__fpsr = getfsr();
	return 0;
}

int fesetenv(const fenv_t *envp)
{
	/* as main9.s starts every program */
	if(envp == FE_DFL_ENV){
		setfcr(0);
		setfsr(0);
		return 0;
	}
	setfcr(envp->__fpcr);
	setfsr(envp->__fpsr);
	return 0;
}
#elif defined(__riscv)
/*
 * fcsr (arch/riscv64/getfcr.s), whose flags are the FE_* values.  fenv_t is
 * fcsr as it stands.
 */
extern unsigned long	getfcr(void);
extern unsigned long	getfsr(void);
extern void	setfcr(unsigned long);
extern void	setfsr(unsigned long);

int feclearexcept(int mask)
{
	setfsr(getfsr() & ~(mask & FE_ALL_EXCEPT));
	return 0;
}

int feraiseexcept(int mask)
{
	setfsr(getfsr() | (mask & FE_ALL_EXCEPT));
	return 0;
}

int fetestexcept(int mask)
{
	return (int)getfsr() & mask & FE_ALL_EXCEPT;
}

int fegetround(void)
{
	return getfcr() >> 5;
}

int __fesetround(int r)
{
	setfcr(r << 5);
	return 0;
}

int fegetenv(fenv_t *envp)
{
	*envp = getfcr() | getfsr();
	return 0;
}

int fesetenv(const fenv_t *envp)
{
	/* as main9.s starts every program */
	if(envp == FE_DFL_ENV){
		setfcr(0);
		setfsr(0);
		return 0;
	}
	setfcr(*envp & 0xe0);
	setfsr(*envp & FE_ALL_EXCEPT);
	return 0;
}
#else

/* Dummy functions for archs lacking fenv implementation */

int feclearexcept(int mask)
{
	return 0;
}

int feraiseexcept(int mask)
{
	return 0;
}

int fetestexcept(int mask)
{
	return 0;
}

int fegetround(void)
{
	return FE_TONEAREST;
}

int __fesetround(int r)
{
	return 0;
}

int fegetenv(fenv_t *envp)
{
	return 0;
}

int fesetenv(const fenv_t *envp)
{
	return 0;
}
#endif
