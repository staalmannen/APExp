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

#line 1 "lib_src/exit.c"
#line 14 "lib_src/edg_exit.h"
extern void _Z10__edg_exiti(int val);
#line 25 "lib_src/exit.c"
extern void _Z4exiti(int val); void _Z4exiti( int __159_37_val)
#line 32
{
_Z10__edg_exiti(__159_37_val); 
}
