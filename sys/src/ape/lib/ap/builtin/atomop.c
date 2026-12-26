/*
 * What cc/builtin.c calls for __atomic_x(), __sync_x(), __c11_atomic_x() and
 * an _Atomic object: all of it out of compare and swap.  The numbers are those
 * of the enum in cc/builtin.c.
 */
#include "atomimpl.h"

enum
{
	AXCHG	= 0,
	AADD,
	ASUB,
	AAND,
	AOR,
	AXOR,
	ANAND,
	AMUL,
	ASHL,
	ASHR,
	ADIV,
	AMOD,

	ANEW	= 1<<8,
	ASIGNED	= 1<<9,
	AUNS	= 1<<10,
	AWIDE	= 1<<11,
	ASIZE	= 16,
};

static int
cas(void *p, u64 *old, u64 new, int size)
{
	u8 b;
	u16 h;
	u32 w;
	int r;

	switch(size){
	case 1:
		b = *old;
		r = _cas1(p, &b, (u8)new);
		*old = b;
		return r;
	case 2:
		h = *old;
		r = _cas2(p, &h, (u16)new);
		*old = h;
		return r;
	case 4:
		w = *old;
		r = _cas4(p, &w, (u32)new);
		*old = w;
		return r;
	}
	return _cas8(p, old, new);
}

u64
_atomld(void *p, int size)
{
	u64 v;

	switch(size){
	case 1:
		return *(u8*)p;
	case 2:
		return *(u16*)p;
	case 4:
		return *(u32*)p;
	}
	if(sizeof(void*) == 8)
		return *(u64*)p;
	/* 32 bits at a time would not do; this writes 0 over 0 at worst */
	v = 0;
	_cas8(p, &v, 0);
	return v;
}

/* old, extended to 64 bits, op v */
static u64
apply(u64 a, u64 v, int op)
{
	switch(op & 0xff){
	case AADD:
		return a + v;
	case ASUB:
		return a - v;
	case AAND:
		return a & v;
	case AOR:
		return a | v;
	case AXOR:
		return a ^ v;
	case ANAND:
		return ~(a & v);
	case AMUL:
		return a * v;
	case ASHL:
		return a << (v&63);
	case ASHR:
		if(op & ASIGNED)
			return (long long)a >> (v&63);
		return a >> (v&63);
	case ADIV:
	case AMOD:
		if(!(op & AWIDE)){
			/* in 32 bits, which the high half must not disturb */
			if(op & AUNS){
				a = (u32)a;
				v = (u32)v;
			}else{
				a = (long long)(int)a;
				v = (long long)(int)v;
			}
		}
		if(op & AUNS)
			return (op&0xff) == ADIV? a/v: a%v;
		return (op&0xff) == ADIV? (long long)a/(long long)v: (long long)a%(long long)v;
	}
	return v;
}

u64
_atomop(void *p, u64 v, int op)
{
	u64 old, x, new, mask;
	int size;

	size = op>>ASIZE;
	mask = size == 8? ~0ULL: (1ULL<<(size*8)) - 1;
	old = _atomld(p, size);
	do{
		x = old;
		if(op & ASIGNED)
		switch(size){
		case 1:
			x = (long long)(signed char)x;
			break;
		case 2:
			x = (long long)(short)x;
			break;
		case 4:
			x = (long long)(int)x;
			break;
		}
		new = apply(x, v, op) & mask;
	}while(!cas(p, &old, new, size));
	return op&ANEW? new: old;
}

/* compare_exchange: *old is what was there, if that was something else */
int
_atomcas(void *p, void *old, u64 new, int size)
{
	switch(size){
	case 1:
		return _cas1(p, old, (u8)new);
	case 2:
		return _cas2(p, old, (u16)new);
	case 4:
		return _cas4(p, old, (u32)new);
	}
	return _cas8(p, old, new);
}

/* __sync_val_compare_and_swap; with 1<<8 in size, __sync_bool_ */
u64
_atomcasv(void *p, u64 old, u64 new, int size)
{
	int r;

	r = cas(p, &old, new, size & 0xff);
	if(size & 1<<8)
		return r;
	return old;
}
