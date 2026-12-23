#include <stdlib.h>
#include <limits.h>
#include <errno.h>

long
strtol(const char *nptr, char **endptr, int base)
{
	const char *p, *zero;
	unsigned long n, cutoff;
	int c, ovfl, v, neg, ndig;

	p = nptr;
	zero = 0;
	neg = 0;
	n = 0;
	ndig = 0;
	ovfl = 0;

	/*
	 * White space
	 */
	for(;;p++){
		switch(*p){
		case ' ':
		case '\t':
		case '\n':
		case '\f':
		case '\r':
		case '\v':
			continue;
		}
		break;
	}

	/*
	 * Sign
	 */
	if(*p=='-' || *p=='+')
		if(*p++ == '-')
			neg = 1;

	/*
	 * Base
	 */
	if(base==0){
		if(*p != '0')
			base = 10;
		else{
			base = 8;
			if(p[1]=='x' || p[1]=='X'){
				zero = p;	/* see Return: */
				p += 2;
				base = 16;
			}
		}
	}else if(base==16 && *p=='0'){
		if(p[1]=='x' || p[1]=='X'){
			zero = p;
			p += 2;
		}
	}else if(base<0 || 36<base)
		goto Return;

	/*
	 * Non-empty sequence of digits.  Unsigned, against a limit that
	 * depends on the sign, as in strtoll.c: LONG_MIN used to be ERANGE.
	 */
	cutoff = neg ? (unsigned long)LONG_MAX + 1 : (unsigned long)LONG_MAX;
	for(;; p++,ndig++){
		c = *p;
		v = base;
		if('0'<=c && c<='9')
			v = c - '0';
		else if('a'<=c && c<='z')
			v = c - 'a' + 10;
		else if('A'<=c && c<='Z')
			v = c - 'A' + 10;
		if(v >= base)
			break;
		if(n > cutoff/base || (n == cutoff/base && v > cutoff%base))
			ovfl = 1;
		else
			n = n*base + v;
	}

    Return:
	/*
	 * "0x" with no hex digit after it: C says the subject
	 * sequence is the longest INITIAL subsequence of the
	 * expected form, so this converts the `0' and leaves
	 * endptr on the `x'. It used to consume the `0x' and then
	 * report no conversion at all, so a caller testing
	 * `endptr == nptr' rejected a valid zero. Same fix in all
	 * four strto* files; swept against glibc for the two that
	 * can be (see strtoint-xcheck.c -- `long' is 32-bit here
	 * and 64 on the host, so these two cannot be).
	 */
	if(ndig == 0)
		p = zero ? zero + 1 : nptr;
	if(endptr)
		*endptr = (char *)p;
	if(ovfl){
		errno = ERANGE;
		if(neg)
			return LONG_MIN;
		return LONG_MAX;
	}
	if(neg)
		return (long)(0UL - n);
	return (long)n;
}
