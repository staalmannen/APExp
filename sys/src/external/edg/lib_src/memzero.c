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

#line 1 "lib_src/memzero.c"
#line 10 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef unsigned long long size_t;
#else
typedef unsigned long size_t;
#endif
#line 34 "ape-sys/string.h"
extern void *memset(void *, int, size_t);
#line 29 "lib_src/memzero.c"
extern void __memzero(void *buffer, size_t size); void __memzero( void *__3129_34_buffer, 
size_t __3130_32_size)



{ auto void *__T686611256; auto size_t __T686611904;



((__T686611256 = __3129_34_buffer) , (__T686611904 = __3130_32_size)) , (memset(__T686611256, 0, __T686611904)); 

}
