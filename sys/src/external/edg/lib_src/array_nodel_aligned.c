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

#line 1 "lib_src/array_nodel_aligned.c"
#line 61 "include_c++/new.stdh"
struct _ZSt9nothrow_t;
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 113 "include_c++/new.stdh"
#ifndef EDG32
extern void _ZdlPvSt11align_val_tRKSt9nothrow_t(void *, unsigned long long, const struct _ZSt9nothrow_t *);
#else
extern void _ZdlPvSt11align_val_tRKSt9nothrow_t(void *, unsigned long, const struct _ZSt9nothrow_t *);
#endif
#line 21 "lib_src/array_nodel_aligned.c"
#ifndef EDG32
extern void _ZdaPvSt11align_val_tRKSt9nothrow_t(void *ptr, unsigned long long align, const struct _ZSt9nothrow_t *nothrow_arg); void _ZdaPvSt11align_val_tRKSt9nothrow_t( void *__3019_33_ptr, 
unsigned long long __3020_57_align, 
#else
extern void _ZdaPvSt11align_val_tRKSt9nothrow_t(void *ptr, unsigned long align, const struct _ZSt9nothrow_t *nothrow_arg); void _ZdaPvSt11align_val_tRKSt9nothrow_t( void *__3019_33_ptr, 
unsigned long __3020_57_align, 
#endif
const struct _ZSt9nothrow_t *__3021_56_nothrow_arg)
#line 29
#ifndef EDG32
{ auto void *__T526421096; auto unsigned long long __T526421744; auto const struct _ZSt9nothrow_t *__T526422480;
#else
{ auto void *__T526421096; auto unsigned long __T526421744; auto const struct _ZSt9nothrow_t *__T526422480;
#endif
(((__T526421096 = __3019_33_ptr) , (__T526421744 = __3020_57_align)) , (__T526422480 = __3021_56_nothrow_arg)) , (_ZdlPvSt11align_val_tRKSt9nothrow_t(__T526421096, __T526421744, __T526422480)); 
}
