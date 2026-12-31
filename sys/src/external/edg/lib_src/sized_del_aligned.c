/* Translated by the Edison Design Group C++/C front end (version 7.0) */
#ifndef EDG32
/* Thu Oct  8 07:53:17 2026 */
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

#line 1 "lib_src/sized_del_aligned.c"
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
#line 20 "lib_src/sized_del_aligned.c"
#ifndef EDG32
extern void _ZdlPvySt11align_val_t(void *ptr, size_t size, unsigned long long align); void _ZdlPvySt11align_val_t( void *__3018_28_ptr,  size_t __3018_40_size, 
unsigned long long __3019_49_align)
#else
extern void _ZdlPvmSt11align_val_t(void *ptr, size_t size, unsigned long align); void _ZdlPvmSt11align_val_t( void *__3018_28_ptr,  size_t __3018_40_size, 
unsigned long __3019_49_align)
#endif




#ifndef EDG32
{ auto void *__T382028640; auto unsigned long long __T382029288;
#else
{ auto void *__T382028640; auto unsigned long __T382029288;
#endif
((__T382028640 = __3018_28_ptr) , (__T382029288 = __3019_49_align)) , (_ZdlPvSt11align_val_t(__T382028640, __T382029288)); 
}
