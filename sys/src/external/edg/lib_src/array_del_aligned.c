/* Translated by the Edison Design Group C++/C front end (version 7.0) */
#ifndef EDG32
/* Thu Oct  8 07:53:16 2026 */
#else
/* Wed Dec 30 18:34:38 2026 */
#endif
extern int __EDGCPFE__7_0;
#ifndef EDG32
void *memcpy(void *,const void *,unsigned long long);
void *memset(void *,int,unsigned long long);
#else
void *memcpy(void *,const void *,unsigned long);
void *memset(void *,int,unsigned long);
#endif

#line 1 "lib_src/array_del_aligned.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 112 "include_c++/new.stdh"
#ifndef EDG32
extern void _ZdlPvSt11align_val_t(void *, unsigned long long);
#else
extern void _ZdlPvSt11align_val_t(void *, unsigned long);
#endif
#line 21 "lib_src/array_del_aligned.c"
#ifndef EDG32
extern void _ZdaPvSt11align_val_t(void *ptr, unsigned long long align); void _ZdaPvSt11align_val_t( void *__3019_30_ptr, 
unsigned long long __3020_51_align)
#else
extern void _ZdaPvSt11align_val_t(void *ptr, unsigned long align); void _ZdaPvSt11align_val_t( void *__3019_30_ptr, 
unsigned long __3020_51_align)
#endif




#ifndef EDG32
{ auto void *__T285370872; auto unsigned long long __T285371520;
#else
{ auto void *__T285370872; auto unsigned long __T285371520;
#endif
((__T285370872 = __3019_30_ptr) , (__T285371520 = __3020_51_align)) , (_ZdlPvSt11align_val_t(__T285370872, __T285371520)); 
}
