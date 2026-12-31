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

#line 1 "lib_src/sized_del.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 94 "include_c++/new.stdh"
extern void _ZdlPv(void *);
#line 19 "lib_src/sized_del.c"
#ifndef EDG32
extern void _ZdlPvy(void *ptr, size_t size); void _ZdlPvy( void *__3017_28_ptr,  size_t __3017_40_size)
#else
extern void _ZdlPvm(void *ptr, size_t size); void _ZdlPvm( void *__3017_28_ptr,  size_t __3017_40_size)
#endif



{
_ZdlPv(__3017_28_ptr); 
}
