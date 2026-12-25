#include <ctype.h>
#include <wctype.h>

/* there is one locale: see locale/locale_stubs.c */
#define L(f)	int f##_l(int c, locale_t l) { (void)l; return f(c); }

L(isalnum)
L(isalpha)
L(isblank)
L(iscntrl)
L(isdigit)
L(isgraph)
L(islower)
L(isprint)
L(ispunct)
L(isspace)
L(isupper)
L(isxdigit)
L(tolower)
L(toupper)

wint_t
towlower_l(wint_t c, locale_t l)
{
	(void)l;
	return towlower(c);
}

wint_t
towupper_l(wint_t c, locale_t l)
{
	(void)l;
	return towupper(c);
}
