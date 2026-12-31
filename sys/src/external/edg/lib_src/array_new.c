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

#line 1 "lib_src/array_new.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 91 "include_c++/new.stdh"
#ifndef EDG32
extern void *_Znwy(size_t);
#else
extern void *_Znwm(size_t);
#endif
#line 20 "lib_src/array_new.c"
#ifndef EDG32
extern void *_Znay(size_t size); void *_Znay( size_t __3018_29_size)
#else
extern void *_Znam(size_t size); void *_Znam( size_t __93108_29_size)
#endif



{
#ifndef EDG32
return _Znwy(__3018_29_size);
#else
return _Znwm(__93108_29_size);
#endif
}
