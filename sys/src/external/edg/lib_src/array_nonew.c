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

#line 1 "lib_src/array_nonew.c"
#line 61 "include_c++/new.stdh"
struct _ZSt9nothrow_t;
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 97 "include_c++/new.stdh"
#ifndef EDG32
extern void *_ZnwyRKSt9nothrow_t(size_t, const struct _ZSt9nothrow_t *);
#else
extern void *_ZnwmRKSt9nothrow_t(size_t, const struct _ZSt9nothrow_t *);
#endif
#line 20 "lib_src/array_nonew.c"
#ifndef EDG32
extern void *_ZnayRKSt9nothrow_t(size_t size, const struct _ZSt9nothrow_t *nothrow_arg); void *_ZnayRKSt9nothrow_t( size_t __3018_36_size, 
#else
extern void *_ZnamRKSt9nothrow_t(size_t size, const struct _ZSt9nothrow_t *nothrow_arg); void *_ZnamRKSt9nothrow_t( size_t __93108_36_size, 
#endif
const struct _ZSt9nothrow_t *__3019_54_nothrow_arg)
#line 27
{ auto size_t __T542833232; auto const struct _ZSt9nothrow_t *__T542833880; auto void *__T542834792;  {
#ifndef EDG32
__T542834792 = (((__T542833232 = __3018_36_size) , (__T542833880 = __3019_54_nothrow_arg)) , (_ZnwyRKSt9nothrow_t(__T542833232, __T542833880))); return __T542834792; }
#else
__T542834792 = (((__T542833232 = __93108_36_size) , (__T542833880 = __3019_54_nothrow_arg)) , (_ZnwmRKSt9nothrow_t(__T542833232, __T542833880))); return __T542834792; }
#endif
}
