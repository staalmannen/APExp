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

#line 1 "lib_src/array_nonew_aligned.c"
#line 61 "include_c++/new.stdh"
struct _ZSt9nothrow_t;
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 110 "include_c++/new.stdh"
#ifndef EDG32
extern void *_ZnwySt11align_val_tRKSt9nothrow_t(size_t, unsigned long long, const struct _ZSt9nothrow_t *);
#else
extern void *_ZnwmSt11align_val_tRKSt9nothrow_t(size_t, unsigned long, const struct _ZSt9nothrow_t *);
#endif
#line 21 "lib_src/array_nonew_aligned.c"
#ifndef EDG32
extern void *_ZnaySt11align_val_tRKSt9nothrow_t(size_t size, unsigned long long align, const struct _ZSt9nothrow_t *nothrow_arg); void *_ZnaySt11align_val_tRKSt9nothrow_t( size_t __3019_36_size, 
unsigned long long __3020_54_align, 
#else
extern void *_ZnamSt11align_val_tRKSt9nothrow_t(size_t size, unsigned long align, const struct _ZSt9nothrow_t *nothrow_arg); void *_ZnamSt11align_val_tRKSt9nothrow_t( size_t __93109_36_size, 
unsigned long __93110_54_align, 
#endif
const struct _ZSt9nothrow_t *__3021_54_nothrow_arg)
#line 29
#ifndef EDG32
{ auto size_t __T44252176; auto unsigned long long __T44252824; auto const struct _ZSt9nothrow_t *__T44253560; auto void *__T44254472;  {
__T44254472 = ((((__T44252176 = __3019_36_size) , (__T44252824 = __3020_54_align)) , (__T44253560 = __3021_54_nothrow_arg)) , (_ZnwySt11align_val_tRKSt9nothrow_t(__T44252176, __T44252824, __T44253560))); return __T44254472; }
#else
{ auto size_t __T9204548880; auto unsigned long __T9204549528; auto const struct _ZSt9nothrow_t *__T9204550264; auto void *__T9204551176;  {
__T9204551176 = ((((__T9204548880 = __93109_36_size) , (__T9204549528 = __93110_54_align)) , (__T9204550264 = __3021_54_nothrow_arg)) , (_ZnwmSt11align_val_tRKSt9nothrow_t(__T9204548880, __T9204549528, __T9204550264))); return __T9204551176; }
#endif
}
