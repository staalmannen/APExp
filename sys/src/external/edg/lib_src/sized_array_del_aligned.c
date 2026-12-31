/* Translated by the Edison Design Group C++/C front end (version 7.0) */
#ifndef EDG32
/* Thu Oct  8 07:53:17 2026 */
#else
/* Wed Dec 30 18:34:39 2026 */
#endif
extern int __EDGCPFE__7_0;
#ifndef EDG32
void *memcpy(void *,const void *,unsigned long long);
void *memset(void *,int,unsigned long long);
#else
void *memcpy(void *,const void *,unsigned long);
void *memset(void *,int,unsigned long);
#endif

#line 1 "lib_src/sized_array_del_aligned.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 176 "include_c++/new.stdh"
#ifndef EDG32
extern void _ZdaPvSt11align_val_t(void *, unsigned long long);
#else
extern void _ZdaPvSt11align_val_t(void *, unsigned long);
#endif
#line 22 "lib_src/sized_array_del_aligned.c"
#ifndef EDG32
extern void _ZdaPvySt11align_val_t(void *ptr, size_t size, unsigned long long align); void _ZdaPvySt11align_val_t( void *__3020_30_ptr,  size_t __3020_42_size, 
unsigned long long __3021_51_align)
#else
extern void _ZdaPvmSt11align_val_t(void *ptr, size_t size, unsigned long align); void _ZdaPvmSt11align_val_t( void *__3020_30_ptr,  size_t __3020_42_size, 
unsigned long __3021_51_align)
#endif




#ifndef EDG32
{ auto void *__T624806784; auto unsigned long long __T624807432;
#else
{ auto void *__T624806784; auto unsigned long __T624807432;
#endif
((__T624806784 = __3020_30_ptr) , (__T624807432 = __3021_51_align)) , (_ZdaPvSt11align_val_t(__T624806784, __T624807432)); 
}
