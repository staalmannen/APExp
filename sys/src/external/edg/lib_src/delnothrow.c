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

#line 1 "lib_src/delnothrow.c"
#line 61 "include_c++/new.stdh"
struct _ZSt9nothrow_t;
#line 94
extern void _ZdlPv(void *);
#line 18 "lib_src/delnothrow.c"
extern void _ZdlPvRKSt9nothrow_t(void *ptr, const struct _ZSt9nothrow_t *); void _ZdlPvRKSt9nothrow_t( void *__3016_31_ptr,  const struct _ZSt9nothrow_t *__T1080292792)
#line 24
{
_ZdlPv(__3016_31_ptr); 
}
