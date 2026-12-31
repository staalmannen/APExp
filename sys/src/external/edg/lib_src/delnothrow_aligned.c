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

#line 1 "lib_src/delnothrow_aligned.c"
#line 61 "include_c++/new.stdh"
struct _ZSt9nothrow_t;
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
#line 19 "lib_src/delnothrow_aligned.c"
#ifndef EDG32
extern void _ZdlPvSt11align_val_tRKSt9nothrow_t(void *ptr, unsigned long long align, const struct _ZSt9nothrow_t *); void _ZdlPvSt11align_val_tRKSt9nothrow_t( void *__3017_31_ptr, 
unsigned long long __3018_57_align,  const struct _ZSt9nothrow_t *__T830072608)
#else
extern void _ZdlPvSt11align_val_tRKSt9nothrow_t(void *ptr, unsigned long align, const struct _ZSt9nothrow_t *); void _ZdlPvSt11align_val_tRKSt9nothrow_t( void *__3017_31_ptr, 
unsigned long __3018_57_align,  const struct _ZSt9nothrow_t *__T9218744352)
#endif
#line 26
#ifndef EDG32
{ auto void *__T830073696; auto unsigned long long __T830074344;
#else
{ auto void *__T830073696; auto unsigned long __T830074344;
#endif
((__T830073696 = __3017_31_ptr) , (__T830074344 = __3018_57_align)) , (_ZdlPvSt11align_val_t(__T830073696, __T830074344)); 
}
