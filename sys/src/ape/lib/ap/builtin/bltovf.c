/*
 * __builtin_add_overflow() and its family: the operation as if the integers
 * had no end, the low bits of that in *res, and whether they are all of it.
 * a and b come extended to 64 bits, each as its own type is.
 *
 * how: 0 +, 1 -, 2 *; 1<<4 a is unsigned; 1<<5 b is; 1<<6 the result is;
 * and the width of the result <<8.  res may be 0.  cc/builtin.c calls it.
 */
typedef unsigned long long u64;

int
_overflow(u64 a, u64 b, void *res, int how)
{
	int na, nb, over, w;
	u64 m, x, y, top;

	/* sign and magnitude */
	na = !(how & 1<<4) && a>>63;
	nb = !(how & 1<<5) && b>>63;
	if(na)
		a = -a;
	if(nb)
		b = -b;
	over = 0;
	switch(how & 3){
	case 1:
		nb = !nb;
		/* fall through */
	case 0:
		if(na == nb){
			m = a + b;
			over = m < a;
		}else if(a >= b)
			m = a - b;
		else{
			m = b - a;
			na = nb;
		}
		break;
	default:
		na ^= nb;
		m = a * b;
		x = a>>32;
		y = b>>32;
		if(x && y)
			over = 1;
		else if(x || y){
			/* one cross product, and the carry into it */
			top = x? x*(b&0xffffffff): y*(a&0xffffffff);
			top += (a&0xffffffff)*(b&0xffffffff) >> 32;
			over = top>>32 != 0;
		}
		break;
	}
	if(m == 0)
		na = 0;
	w = how>>8;
	if(how & 1<<6){
		if(na || w < 8 && m>>(w*8))
			over = 1;
	}else{
		top = 1ULL<<(w*8-1);
		if(na? m > top: m >= top)
			over = 1;
	}
	if(na)
		m = -m;
	if(res)
	switch(w){
	case 1:
		*(unsigned char*)res = m;
		break;
	case 2:
		*(unsigned short*)res = m;
		break;
	case 4:
		*(unsigned int*)res = m;
		break;
	case 8:
		*(u64*)res = m;
		break;
	}
	return over;
}
