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

#line 1 "lib_src/array_new_aligned.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 109 "include_c++/new.stdh"
#ifndef EDG32
extern void *_ZnwySt11align_val_t(size_t, unsigned long long);
#else
extern void *_ZnwmSt11align_val_t(size_t, unsigned long);
#endif
#line 21 "lib_src/array_new_aligned.c"
#ifndef EDG32
extern void *_ZnaySt11align_val_t(size_t size, unsigned long long align); void *_ZnaySt11align_val_t( size_t __3019_29_size,  unsigned long long __3019_62_align)
#else
extern void *_ZnamSt11align_val_t(size_t size, unsigned long align); void *_ZnamSt11align_val_t( size_t __93109_29_size,  unsigned long __93109_62_align)
#endif



#ifndef EDG32
{ auto size_t __T747067808; auto unsigned long long __T747068456;
return ((__T747067808 = __3019_29_size) , (__T747068456 = __3019_62_align)) , (_ZnwySt11align_val_t(__T747067808, __T747068456));
#else
{ auto size_t __T9701188256; auto unsigned long __T9701188904;
return ((__T9701188256 = __93109_29_size) , (__T9701188904 = __93109_62_align)) , (_ZnwmSt11align_val_t(__T9701188256, __T9701188904));
#endif
}
