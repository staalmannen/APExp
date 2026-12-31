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

#line 1 "lib_src/new.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 58 "include_c++/new.stdh"
typedef void (*_ZSt11new_handler)(void);
#line 67 "ape-sys/stdlib.h"
extern void *malloc(size_t);
#line 207 "lib_src/runtime.h"
extern void _Z21__default_new_handlerv(void);
#line 20 "lib_src/new.c"
#ifndef EDG32
extern void *_Znwy(size_t size);
#else
extern void *_Znwm(size_t size);
#endif
#line 211 "lib_src/runtime.h"
extern _ZSt11new_handler _new_handler;
#line 20 "lib_src/new.c"
#ifndef EDG32
void *_Znwy( size_t __3018_34_size)
#else
void *_Znwm( size_t __3018_34_size)
#endif
#line 34
{
auto void *__3033_9_ptr;

#ifndef EDG32
if (__3018_34_size == 0ULL) { __3018_34_size = 1ULL; }
#else
if (__3018_34_size == 0UL) { __3018_34_size = 1UL; }
#endif
while ((__3033_9_ptr = ((void *)(malloc(__3018_34_size)))) == ((void *)0)) {



auto _ZSt11new_handler __3040_32_new_handler;
__3040_32_new_handler = ((_new_handler != ((_ZSt11new_handler)0)) ? _new_handler : _Z21__default_new_handlerv);
(*__3040_32_new_handler)();
#line 56
}
return __3033_9_ptr;
}
