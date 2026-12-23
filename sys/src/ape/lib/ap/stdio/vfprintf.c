/*
 * pANS stdio -- vfprintf
 * APExp: Fixed to use __overflow() directly instead of putc() macro to avoid circular dependency
 *
 * ------------------------------------------------------------------
 * THE C99 LENGTH MODIFIERS `t' (ptrdiff_t), `j' (intmax_t) AND `hh'
 * (char) WERE MISSING, AND THE WAY THEY FAILED IS WHAT MATTERS.
 *
 * An unrecognised conversion falls through to the `else if(*s)' arm at
 * the bottom of the cracking loop, which prints the character and moves
 * on **without consuming an argument**. So `printf("%td", n)' did not
 * print a wrong number -- it printed the literal text `td' and left `n'
 * sitting in the va_list, so **every conversion after it in the same
 * format string took the wrong argument.**
 *
 * That is why it was found by accident rather than by anyone noticing a
 * bad number. GNU diffutils prints every line number through
 *
 *	src/system.h:115	#define pI "t"
 *	src/util.c:1223		fprintf(outfile, "%"pI"d%c%"pI"d", a, sep, b)
 *
 * so EVERY position line in EVERY diff this system produced came out as
 * garbage. `1,2d0' printed as
 *
 *	t d \x01 t d d t d
 *
 * -- `td' for each number, and the `%c' separator receiving `trans_a'
 * (1) instead of the comma, so it printed chr(1). Three independent
 * lines in bash's suite log decode exactly: `td(tdctd,td' is `(' = 40
 * and `,' = 44, and those two numbers are the first lines of that
 * hunk in each file. *The corruption was arithmetically checkable, which
 * is the only reason it could be read at all.*
 *
 * ~370 conversion sites across coreutils, gnulib, diffutils, patch,
 * bison, tar, flex, pcre2, grep and sed use these three modifiers
 * literally. **`z' was the one that worked**, because someone had
 * already added it -- the line below with the `sizeof(void*)' test.
 *
 * **The PRI* macros dodge it entirely**: <inttypes.h> here spells
 * PRIdMAX as "lld", not "jd", so only literal `%j'/`%t'/`%hh' in source
 * was affected. That is also why this survived so long.
 *
 * **And `vfscanf.c' HAS HANDLED ALL THREE SINCE IT WAS WRITTEN** --
 * its switch carries `case 'j'', `case 'z'', `case 't''. The library
 * knew these modifiers existed on the input side and not on the output
 * side. Third time in this tree the library contained a working version
 * of the thing it could not do (`mktemp' ignoring `__randname',
 * `getcwd' beside `get_current_dir_name').
 *
 * vfwprintf.c needs no change: it narrows the format and calls this.
 */
#include "stdio_impl.h"
#include <stdarg.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <limits.h>

/* Output a single character - helper function */
static inline int _putc_impl(int c, FILE *f)
{
	unsigned char ch = (unsigned char)c;
	if (ch != f->lbf && f->wpos != f->wend) {
		*f->wpos++ = ch;
		return ch;
	}
	return __overflow(f, c);
}

/*
 * Leading flags
 */
#define	SPACE	1		/* ' ' prepend space if no sign printed */
#define	ALT	2		/* '#' use alternate conversion */
#define	SIGN	4		/* '+' prepend sign, even if positive */
#define	LEFT	8		/* '-' left-justify */
#define	ZPAD	16		/* '0' zero-pad */
/*
 * Trailing flags
 */
#define	SHORT	32		/* 'h' convert a short integer */
#define	LONG	64		/* 'l' convert a long integer */
#define	LDBL	128		/* 'L' convert a long double */
#define	PTR	256		/*     convert a void * (%p) */
#define	VLONG	512		/* 'll' convert a long long integer */
#define	CHAR	1024		/* 'hh' convert a signed/unsigned char */

static int lflag[] = {	/* leading flags */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^@ ^A ^B ^C ^D ^E ^F ^G */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^H ^I ^J ^K ^L ^M ^N ^O */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^P ^Q ^R ^S ^T ^U ^V ^W */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^X ^Y ^Z ^[ ^\ ^] ^^ ^_ */
SPACE,	0,	0,	ALT,	0,	0,	0,	0,	/* sp  !  "  #  $  %  &  ' */
0,	0,	0,	SIGN,	0,	LEFT,	0,	0,	/*  (  )  *  +  ,  -  .  / */
ZPAD,	0,	0,	0,	0,	0,	0,	0,	/*  0  1  2  3  4  5  6  7 */
0,	0,	0,	0,	0,	0,	0,	0,	/*  8  9  :  ;  <  =  >  ? */
0,	0,	0,	0,	0,	0,	0,	0,	/*  @  A  B  C  D  E  F  G */
0,	0,	0,	0,	0,	0,	0,	0,	/*  H  I  J  K  L  M  N  O */
0,	0,	0,	0,	0,	0,	0,	0,	/*  P  Q  R  S  T  U  V  W */
0,	0,	0,	0,	0,	0,	0,	0,	/*  X  Y  Z  [  \  ]  ^  _ */
0,	0,	0,	0,	0,	0,	0,	0,	/*  `  a  b  c  d  e  f  g */
0,	0,	0,	0,	0,	0,	0,	0,	/*  h  i  j  k  l  m  n  o */
0,	0,	0,	0,	0,	0,	0,	0,	/*  p  q  r  s  t  u  v  w */
0,	0,	0,	0,	0,	0,	0,	0,	/*  x  y  z  {  |  }  ~ ^? */

0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
};

static int tflag[] = {	/* trailing flags */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^@ ^A ^B ^C ^D ^E ^F ^G */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^H ^I ^J ^K ^L ^M ^N ^O */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^P ^Q ^R ^S ^T ^U ^V ^W */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^X ^Y ^Z ^[ ^\ ^] ^^ ^_ */
0,	0,	0,	0,	0,	0,	0,	0,	/* sp  !  "  #  $  %  &  ' */
0,	0,	0,	0,	0,	0,	0,	0,	/*  (  )  *  +  ,  -  .  / */
0,	0,	0,	0,	0,	0,	0,	0,	/*  0  1  2  3  4  5  6  7 */
0,	0,	0,	0,	0,	0,	0,	0,	/*  8  9  :  ;  <  =  >  ? */
0,	0,	0,	0,	0,	0,	0,	0,	/*  @  A  B  C  D  E  F  G */
0,	0,	0,	0,	LDBL,	0,	0,	0,	/*  H  I  J  K  L  M  N  O */
0,	0,	0,	0,	0,	0,	0,	0,	/*  P  Q  R  S  T  U  V  W */
0,	0,	0,	0,	0,	0,	0,	0,	/*  X  Y  Z  [  \  ]  ^  _ */
0,	0,	0,	0,	0,	0,	0,	0,	/*  `  a  b  c  d  e  f  g */
SHORT,	0,	VLONG,	0,	LONG,	0,	0,	0,	/*  h  i  j  k  l  m  n  o */
0,	0,	0,	0,	LONG,	0,	0,	0,	/*  p  q  r  s  t  u  v  w */
0,	0,	LONG,	0,	0,	0,	0,	0,	/*  x  y  z  {  |  }  ~ ^? */

0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
};

static int ocvt_E(FILE *, va_list *, int, int, int);
static int ocvt_F(FILE *, va_list *, int, int, int);
static int ocvt_G(FILE *, va_list *, int, int, int);
static int ocvt_a(FILE *, va_list *, int, int, int);
static int ocvt_A(FILE *, va_list *, int, int, int);
static int ocvt_X(FILE *, va_list *, int, int, int);
static int ocvt_c(FILE *, va_list *, int, int, int);
static int ocvt_d(FILE *, va_list *, int, int, int);
static int ocvt_e(FILE *, va_list *, int, int, int);
static int ocvt_f(FILE *, va_list *, int, int, int);
static int ocvt_g(FILE *, va_list *, int, int, int);
static int ocvt_n(FILE *, va_list *, int, int, int);
static int ocvt_o(FILE *, va_list *, int, int, int);
static int ocvt_p(FILE *, va_list *, int, int, int);
static int ocvt_s(FILE *, va_list *, int, int, int);
static int ocvt_u(FILE *, va_list *, int, int, int);
static int ocvt_x(FILE *, va_list *, int, int, int);

static int(*ocvt[])(FILE *, va_list *, int, int, int) = {
0,	0,	0,	0,	0,	0,	0,	0,	/* ^@ ^A ^B ^C ^D ^E ^F ^G */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^H ^I ^J ^K ^L ^M ^N ^O */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^P ^Q ^R ^S ^T ^U ^V ^W */
0,	0,	0,	0,	0,	0,	0,	0,	/* ^X ^Y ^Z ^[ ^\ ^] ^^ ^_ */
0,	0,	0,	0,	0,	0,	0,	0,	/* sp  !  "  #  $  %  &  ' */
0,	0,	0,	0,	0,	0,	0,	0,	/*  (  )  *  +  ,  -  .  / */
0,	0,	0,	0,	0,	0,	0,	0,	/*  0  1  2  3  4  5  6  7 */
0,	0,	0,	0,	0,	0,	0,	0,	/*  8  9  :  ;  <  =  >  ? */
0,	ocvt_A,	0,	0,	0,	ocvt_E,	ocvt_F,	ocvt_G,	/*  @  A  B  C  D  E  F  G */
0,	0,	0,	0,	0,	0,	0,	0,	/*  H  I  J  K  L  M  N  O */
0,	0,	0,	0,	0,	0,	0,	0,	/*  P  Q  R  S  T  U  V  W */
ocvt_X,	0,	0,	0,	0,	0,	0,	0,	/*  X  Y  Z  [  \  ]  ^  _ */
0,	ocvt_a,	0,	ocvt_c,	ocvt_d,	ocvt_e,	ocvt_f,	ocvt_g,	/*  `  a  b  c  d  e  f  g */
0,	ocvt_d,	0,	0,	0,	0,	ocvt_n,	ocvt_o,	/*  h  i  j  k  l  m  n  o */
ocvt_p,	0,	0,	ocvt_s,	0,	ocvt_u,	0,	0,	/*  p  q  r  s  t  u  v  w */
ocvt_x,	0,	0,	0,	0,	0,	0,	0,	/*  x  y  z  {  |  }  ~ ^? */

0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
0,	0,	0,	0,	0,	0,	0,	0,
};

static int nprint;

int
vfprintf(FILE *f, const char *s, va_list args)
{
	int tfl, flags, width, precision;

	if(f->buf_size == 0){
		/* unbuffered (stderr): one write, not one for each byte */
		unsigned char b[512], *buf;
		int n;

		buf = f->buf;
		f->buf = b;
		f->buf_size = sizeof b;
		f->wpos = f->wbase = f->wend = 0;
		n = vfprintf(f, s, args);
		if(f->wpos > f->wbase)
			f->write(f, 0, 0);
		if(ferror(f))
			n = -1;
		f->buf = buf;
		f->buf_size = 0;
		f->wpos = f->wbase = f->wend = 0;
		return n;
	}
	nprint = 0;
	while(*s){
		if(*s != '%'){
			_putc_impl(*s++, f);
			nprint++;
			continue;
		}
		s++;
		flags = 0;
		while(lflag[*s&_IO_CHMASK]) flags |= lflag[*s++&_IO_CHMASK];
		if(*s == '*'){
			width = va_arg(args, int);
			s++;
			if(width<0){
				flags |= LEFT;
				width = -width;
			}
		}
		else{
			width = 0;
			while('0'<=*s && *s<='9') width = width*10 + *s++ - '0';
		}
		if(*s == '.'){
			s++;
			if(*s == '*'){
				precision = va_arg(args, int);
				s++;
			}
			else{
				precision = 0;
				while('0'<=*s && *s<='9') precision = precision*10 + *s++ - '0';
			}
		}
		else
			precision = -1;

		/*
		 * `z' (size_t) and `t' (ptrdiff_t) are as wide as a
		 * pointer; the table holds LONG for both because kencc's
		 * long is 32-bit on amd64, so on a 64-bit target they have
		 * to be promoted. `j' (intmax_t) is long long everywhere
		 * and is VLONG in the table already.
		 *
		 * Written on every call, as the `z' line always was: the
		 * value stored never varies, so a second thread doing the
		 * same store is harmless.
		 */
		if(sizeof(void*) == sizeof(long long)){
			tflag['z'] = VLONG;
			tflag['t'] = VLONG;
		}

		while(tfl = tflag[*s&_IO_CHMASK]){
			if(tfl == LONG && (flags & LONG)){
				flags &= ~LONG;
				tfl = VLONG;
			}
			/* `hh': a second h narrows to char, as ll widens */
			else if(tfl == SHORT && (flags & SHORT)){
				flags &= ~SHORT;
				tfl = CHAR;
			}
			flags |= tfl;
			s++;
		}
		if(ocvt[*s]) nprint += (*ocvt[*s++])(f, &args, flags, width, precision);
		else if(*s){
			_putc_impl(*s++, f);
			nprint++;
		}
	}
	if(ferror(f)){
		return -1;
	}
	return ferror(f) ? -1 : nprint;
}

static int
ocvt_c(FILE *f, va_list *args, int flags, int width, int)
{
	int i, len;
	char b[MB_LEN_MAX];

	/*
	 * C99 7.19.6.1: with the l modifier the argument is a wint_t,
	 * converted as if by wcrtomb. Width counts the resulting bytes.
	 */
	if(flags&LONG){
		mbstate_t st;
		size_t k;

		memset(&st, 0, sizeof st);
		k = wcrtomb(b, (wchar_t)va_arg(*args, wint_t), &st);
		len = k == (size_t)-1 ? 0 : (int)k;
	} else{
		b[0] = (char)(unsigned char)va_arg(*args, int);
		len = 1;
	}

	if(!(flags&LEFT)) for(i=len; i<width; i++) _putc_impl(' ', f);
	for(i=0; i<len; i++) _putc_impl(b[i], f);
	if(flags&LEFT) for(i=len; i<width; i++) _putc_impl(' ', f);
	return width<len ? len : width;
}

/*
 * %ls: the argument is a wchar_t *, converted as if by repeated
 * wcrtomb. C99 makes the precision a limit in BYTES, and forbids
 * writing a partial multibyte character, so a character is emitted only
 * if all of its bytes fit.
 */
static int
ocvt_ls(FILE *f, va_list *args, int flags, int width, int precision)
{
	static const wchar_t empty[1] = { 0 };
	const wchar_t *ws, *p;
	mbstate_t st;
	char b[MB_LEN_MAX];
	size_t k;
	int i, len, done, n = 0;

	ws = va_arg(*args, const wchar_t *);
	if(!ws)
		ws = empty;

	/* how many bytes will actually be written, for the padding */
	memset(&st, 0, sizeof st);
	len = 0;
	for(p=ws; *p; p++){
		k = wcrtomb(b, *p, &st);
		if(k == (size_t)-1)
			break;
		if(precision >= 0 && len + (int)k > precision)
			break;
		len += (int)k;
	}

	if(!(flags&LEFT))
		for(i=len; i<width; i++){ _putc_impl(' ', f); n++; }

	memset(&st, 0, sizeof st);
	done = 0;
	for(p=ws; *p; p++){
		k = wcrtomb(b, *p, &st);
		if(k == (size_t)-1)
			break;
		if(precision >= 0 && done + (int)k > precision)
			break;
		for(i=0; i<(int)k; i++){ _putc_impl(b[i], f); n++; }
		done += (int)k;
	}

	if(flags&LEFT)
		for(i=len; i<width; i++){ _putc_impl(' ', f); n++; }

	return n;
}

static int
ocvt_s(FILE *f, va_list *args, int flags, int width, int precision)
{
	int i, n = 0;
	char *s;

	if(flags&LONG)			/* %ls takes a wchar_t * */
		return ocvt_ls(f, args, flags, width, precision);

	s = va_arg(*args, char *);
	if(!s)
		s = "";
	if(!(flags&LEFT)){
		if(precision >= 0)
			for(i=0; i!=precision && s[i]; i++);
		else
			for(i=0; s[i]; i++);
		for(; i<width; i++){
			_putc_impl(' ', f);
			n++;
		}
	}
	if(precision >= 0){
		for(i=0; i!=precision && *s; i++){
			_putc_impl(*s++, f);
			n++;
		}
	} else{
		for(i=0;*s;i++){
			_putc_impl(*s++, f);
			n++;
		}
	}
	if(flags&LEFT){
		for(; i<width; i++){
			_putc_impl(' ', f);
			n++;
		}
	}
	return n;
}

static int
ocvt_n(FILE *, va_list *args, int flags, int, int)
{
	if(flags&CHAR)
		*va_arg(*args, signed char *) = nprint;
	else if(flags&SHORT)
		*va_arg(*args, short *) = nprint;
	else if(flags&LONG)
		*va_arg(*args, long *) = nprint;
	else if(flags&VLONG)
		*va_arg(*args, long long*) = nprint;
	else
		*va_arg(*args, int *) = nprint;
	return 0;
}

/*
 * Generic fixed-point conversion
 *	f is the output FILE *;
 *	args is the va_list * from which to get the number;
 *	flags, width and precision are the results of printf-cracking;
 *	radix is the number base to print in;
 *	alphabet is the set of digits to use;
 *	prefix is the prefix to print before non-zero numbers when
 *	using ``alternate form.''
 */
static int
ocvt_fixed(FILE *f, va_list *args, int flags, int width, int precision,
	int radix, int sgned, char alphabet[], char *prefix)
{
	char digits[128];	/* no reasonable machine will ever overflow this */
	char *sign;
	char *dp;
	long long snum;
	unsigned long long num;
	int nout, npad, nlzero;

	if(sgned){
		if(flags&PTR) snum = (uintptr_t)va_arg(*args, void *);
		else if(flags&CHAR) snum = (signed char)va_arg(*args, int);
		else if(flags&SHORT) snum = va_arg(*args, short);
		else if(flags&LONG) snum = va_arg(*args, long);
		else if(flags&VLONG) snum = va_arg(*args, long long);
		else snum = va_arg(*args, int);
		if(snum < 0){
			sign = "-";
			num = -snum;
		} else{
			if(flags&SIGN) sign = "+";
			else if(flags&SPACE) sign = " ";
			else sign = "";
			num = snum;
		}
	} else {
		sign = "";
		if(flags&PTR) num = (uintptr_t)va_arg(*args, void *);
		else if(flags&CHAR) num = (unsigned char)va_arg(*args, int);
		else if(flags&SHORT) num = va_arg(*args, unsigned short);
		else if(flags&LONG) num = va_arg(*args, unsigned long);
		else if(flags&VLONG) num = va_arg(*args, unsigned long long);
		else num = va_arg(*args, unsigned int);
	}
	if(num == 0) prefix = "";
	dp = digits;
	do{
		*dp++ = alphabet[num%radix];
		num /= radix;
	}while(num);
	if(precision==0 && dp-digits==1 && dp[-1]=='0')
		dp--;
	nlzero = precision-(dp-digits);
	if(nlzero < 0) nlzero = 0;
	if(flags&ALT){
		if(radix == 8) if(dp[-1]=='0' || nlzero) prefix = "";
	}
	else prefix = "";
	nout = dp-digits+nlzero+strlen(prefix)+strlen(sign);
	npad = width-nout;
	if(npad < 0) npad = 0;
	nout += npad;
	if(!(flags&LEFT)){
		/*
		 * C99 7.19.6.1: "For d, i, o, u, x, and X conversions,
		 * if a precision is specified, the 0 flag is ignored."
		 * A precision of ZERO is specified -- the test was
		 * `precision <= 0', which conflates `%.0d' with no
		 * precision at all (-1). `%+010.0d' of 123 printed
		 * `+000000123' where `      +123' is wanted, and
		 * `%+010.0x' gave `000000007b' for `        7b':
		 * four more lines of bash's `printf4.sub'.
		 */
		if(flags&ZPAD && precision < 0){
			fputs(sign, f);
			fputs(prefix, f);
			while(npad){
				_putc_impl('0', f);
				--npad;
			}
		} else{
			while(npad){
				_putc_impl(' ', f);
				--npad;
			}
			fputs(sign, f);
			fputs(prefix, f);
		}
		while(nlzero){
			_putc_impl('0', f);
			--nlzero;
		}
		while(dp!=digits) _putc_impl(*--dp, f);
	}
	else{
		fputs(sign, f);
		fputs(prefix, f);
		while(nlzero){
			_putc_impl('0', f);
			--nlzero;
		}
		while(dp != digits) _putc_impl(*--dp, f);
		while(npad){
			_putc_impl(' ', f);
			--npad;
		}
	}
	return nout;
}

static int
ocvt_X(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_fixed(f, args, flags, width, precision, 16, 0, "0123456789ABCDEF", "0X");
}

static int
ocvt_d(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_fixed(f, args, flags, width, precision, 10, 1, "0123456789", "");
}

static int
ocvt_o(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_fixed(f, args, flags, width, precision, 8, 0, "01234567", "0");
}

static int
ocvt_p(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_fixed(f, args, flags|PTR|ALT, width, precision, 16, 0,
		"0123456789ABCDEF", "0x");
}

static int
ocvt_u(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_fixed(f, args, flags, width, precision, 10, 0, "0123456789", "");
}

static int
ocvt_x(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_fixed(f, args, flags, width, precision, 16, 0, "0123456789abcdef", "0x");
}

static int ocvt_flt(FILE *, va_list *, int, int, int, char);

static int
ocvt_E(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_flt(f, args, flags, width, precision, 'E');
}

/*
 * `%F' was MISSING from the dispatch table, so it fell through to the
 * arm that prints the conversion character and CONSUMES NO ARGUMENT --
 * the same shape as the `%td'/`%jd'/`%hhd' gap, and with the same two
 * costs: the value is lost, and every conversion after it in the same
 * format string takes the wrong argument.
 *
 * `bash''s own `printf.tests' lines 320 and 325 are literally
 * `printf "%F\n" 0' and `printf "%F\n" 4'; this tree printed `F'.
 *
 * C99 7.19.6.1: F is f, except that INFINITY and NAN are spelled in
 * capitals. `ocvt_flt' prints the string `_dtoa' hands back for those,
 * so the uppercasing happens there.
 */
static int
ocvt_F(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_flt(f, args, flags, width, precision, 'F');
}

static int
ocvt_G(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_flt(f, args, flags, width, precision, 'G');
}

static int
ocvt_e(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_flt(f, args, flags, width, precision, 'e');
}

static int
ocvt_f(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_flt(f, args, flags, width, precision, 'f');
}

static int
ocvt_g(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_flt(f, args, flags, width, precision, 'g');
}

/*
 * %a and %A, which were missing and printed themselves: the bits of a
 * double are the answer, 1.xxxxxxxxxxxxx times a power of 2.
 */
static int
ocvt_hex(FILE *f, va_list *args, int flags, int width, int precision, int up)
{
	union { double d; unsigned long long u; } b;
	unsigned long long m, half, rest;
	char buf[80], ebuf[8], *p, *e;
	const char *dig;
	int neg, exp, lead, i, n, nout;

	b.d = va_arg(*args, double);
	dig = up ? "0123456789ABCDEFX" : "0123456789abcdefx";
	neg = b.u >> 63;
	exp = b.u >> 52 & 0x7ff;
	m = b.u & 0xfffffffffffffULL;
	p = buf;
	n = 0;			/* zeros after the digits there are */
	if(exp == 0x7ff) {
		strcpy(p, m ? up ? "NAN" : "nan" : up ? "INF" : "inf");
		p += 3;
		flags &= ~ZPAD;
	} else {
		lead = exp != 0;
		if(exp == 0)
			exp = m ? 1 : 1023;
		exp -= 1023;
		if(precision >= 0 && precision < 13) {
			i = 4 * (13 - precision);
			m |= (unsigned long long)lead << 52;
			rest = m & ((1ULL<<i) - 1);
			half = 1ULL << (i-1);
			m >>= i;
			if(rest > half || rest == half && (m & 1))
				m++;
			m <<= i;
			lead = m >> 52;
			m &= 0xfffffffffffffULL;
		} else if(precision > 13)
			n = precision - 13;
		*p++ = '0' + lead;
		if(precision < 0)
			for(precision = 13; precision > 0 && (m >> 4*(13-precision) & 15) == 0; )
				precision--;
		if(precision > 0 || flags&ALT)
			*p++ = '.';
		for(i = 0; i < precision && i < 13; i++)
			*p++ = dig[m >> 4*(12-i) & 15];
	}
	e = ebuf + sizeof ebuf;
	if(buf[0] <= '9') {
		i = exp < 0 ? -exp : exp;
		do
			*--e = '0' + i%10;
		while((i /= 10) != 0);
		*--e = exp < 0 ? '-' : '+';
		*--e = up ? 'P' : 'p';
	}
	nout = (p - buf) + n + (ebuf + sizeof ebuf - e);
	if(buf[0] <= '9')
		nout += 2;		/* 0x */
	if(neg || flags&(SPACE|SIGN))
		nout++;
	if(!(flags&(ZPAD|LEFT)))
		for(; nout < width; nout++)
			_putc_impl(' ', f);
	if(neg)
		_putc_impl('-', f);
	else if(flags&SIGN)
		_putc_impl('+', f);
	else if(flags&SPACE)
		_putc_impl(' ', f);
	if(buf[0] <= '9') {
		_putc_impl('0', f);
		_putc_impl(dig[16], f);
	}
	if((flags&ZPAD) && !(flags&LEFT))
		for(; nout < width; nout++)
			_putc_impl('0', f);
	for(dig = buf; dig < p; dig++)
		_putc_impl(*dig, f);
	while(n-- > 0)
		_putc_impl('0', f);
	while(e < ebuf + sizeof ebuf)
		_putc_impl(*e++, f);
	for(; nout < width; nout++)
		_putc_impl(' ', f);
	return nout;
}

static int
ocvt_a(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_hex(f, args, flags, width, precision, 0);
}

static int
ocvt_A(FILE *f, va_list *args, int flags, int width, int precision)
{
	return ocvt_hex(f, args, flags, width, precision, 1);
}

static int
ocvt_flt(FILE *f, va_list *args, int flags, int width, int precision, char afmt)
{
	extern char *_dtoa(double, int, int, int*, int*, char **);
	int echr;
	char *digits, *edigits;
	int exponent;
	char fmt;
	int sign;
	int ndig;
	int nout, i;
	char ebuf[20];	/* no sensible machine will overflow this */
	char *eptr;
	double d;

	echr = 'e';
	fmt = afmt;
	d = va_arg(*args, double);
	if(precision < 0) precision = 6;
	/*
	 * `F' is `f' with INFINITY and NAN in capitals (C99 7.19.6.1).
	 */
	if(fmt == 'F') fmt = 'f';
	switch(fmt){
	case 'f':
		digits = _dtoa(d, 3, precision, &exponent, &sign, &edigits);
		break;
	case 'E':
		echr = 'E';
		fmt = 'e';
		/* fall through */
	case 'e':
		digits = _dtoa(d, 2, 1+precision, &exponent, &sign, &edigits);
		break;
	case 'G':
		echr = 'E';
		/* fall through */
	case 'g':
		/*
		 * C99 7.19.6.1: "if the precision is zero, it is taken
		 * as 1". Without this, `%+010.0g' of 123 took the
		 * shortest-digits arm, came out as `f' with precision 0
		 * and printed `+000000123' where `+00001e+02' is
		 * wanted -- four lines of bash's `printf4.sub'.
		 */
		if (precision == 0)
			precision = 1;
		if (precision > 0)
			digits = _dtoa(d, 2, precision, &exponent, &sign, &edigits);
		else {
			digits = _dtoa(d, 0, precision, &exponent, &sign, &edigits);
			precision = edigits - digits;
			if (exponent > precision && exponent <= precision + 4)
				precision = exponent;
			}
		if(exponent >= -3 && exponent <= precision){
			fmt = 'f';
			precision -= exponent;
		}else{
			fmt = 'e';
			--precision;
		}
		break;
	}
	if (exponent == 9999) {
		/* infinity or NaN; _dtoa says "Infinity" and "NaN" */
		if (afmt >= 'A' && afmt <= 'Z')
			digits = digits[0] == 'I' ? "INF" : "NAN";
		else
			digits = digits[0] == 'I' ? "inf" : "nan";
		edigits = digits + 3;
		precision = 0;
		flags &= ~(ZPAD|ALT);
		exponent = edigits - digits;
		fmt = 'f';
	}
	ndig = edigits-digits;
	if(ndig == 0) {
		ndig = 1;
		digits = "0";
	}
	if((afmt=='g' || afmt=='G') && !(flags&ALT)){	/* knock off trailing zeros */
		if(fmt == 'f'){
			if(precision+exponent > ndig) {
				precision = ndig - exponent;
				if(precision < 0)
					precision = 0;
			}
		}
		else{
			if(precision > ndig-1) precision = ndig-1;
		}
	}
	nout = precision;				/* digits after decimal point */
	if(precision!=0 || flags&ALT) nout++;		/* decimal point */
	if(fmt=='f' && exponent>0) nout += exponent;	/* digits before decimal point */
	else nout++;					/* there's always at least one */
	if(sign || flags&(SPACE|SIGN)) nout++;		/* sign */
	if(fmt != 'f'){					/* exponent */
		eptr = ebuf;
		for(i=exponent<=0?1-exponent:exponent-1; i; i/=10)
			*eptr++ = '0' + i%10;
		while(eptr<ebuf+2) *eptr++ = '0';
		nout += eptr-ebuf+2;			/* e+99 */
	}
	if(!(flags&ZPAD) && !(flags&LEFT))
		while(nout < width){
			_putc_impl(' ', f);
			nout++;
		}
	if(sign) _putc_impl('-', f);
	else if(flags&SIGN) _putc_impl('+', f);
	else if(flags&SPACE) _putc_impl(' ', f);
	if((flags&ZPAD) && !(flags&LEFT))
		while(nout < width){
			_putc_impl('0', f);
			nout++;
		}
	if(fmt == 'f'){
		for(i=0; i<exponent; i++) _putc_impl(i<ndig?digits[i]:'0', f);
		if(i == 0) _putc_impl('0', f);
		if(precision>0 || flags&ALT) _putc_impl('.', f);
		for(i=0; i!=precision; i++)
			_putc_impl(0<=i+exponent && i+exponent<ndig?digits[i+exponent]:'0', f);
	}
	else{
		_putc_impl(digits[0], f);
		if(precision>0 || flags&ALT) _putc_impl('.', f);
		for(i=0; i!=precision; i++) _putc_impl(i<ndig-1?digits[i+1]:'0', f);
	}
	if(fmt != 'f'){
		_putc_impl(echr, f);
		_putc_impl(exponent<=0?'-':'+', f);
		while(eptr>ebuf) _putc_impl(*--eptr, f);
	}
	while(nout < width){
		_putc_impl(' ', f);
		nout++;
	}
	return nout;
}



/*
 * Version marker, as `_getcwdmark' and `_ttymark' are for their files.
 * `pcc -o x x.c' relinks against the INSTALLED libap, so a test built
 * from a fresh pull can run days-old library code and report a pass on
 * it. A test that calls this will not LINK against a libap predating
 * the t/j/hh fix, which is the only way to be sure what was measured.
 *
 * 1: the t/j/hh length modifiers.
 * 2: `%F'; `%g' with precision 0; the 0 flag ignored for `%.0d'.
 * 3: `%a'; inf and nan as C spells them.
 */
int
_printfmark(void)
{
	return 3;
}
