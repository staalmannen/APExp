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

#line 1 "lib_src/delete_aligned.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 66 "ape-sys/stdlib.h"
extern void free(void *);
#line 19 "lib_src/delete_aligned.c"
#ifndef EDG32
extern void _ZdlPvSt11align_val_t(void *ptr, unsigned long long); void _ZdlPvSt11align_val_t( void *__3017_28_ptr,  unsigned long long __T284063160)
#else
extern void _ZdlPvSt11align_val_t(void *ptr, unsigned long); void _ZdlPvSt11align_val_t( void *__3017_28_ptr,  unsigned long __T9750376120)
#endif



{
if (__3017_28_ptr != ((void *)0)) {
free(__3017_28_ptr);
} 
}
