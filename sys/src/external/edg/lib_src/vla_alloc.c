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

#line 1 "lib_src/vla_alloc.c"
#line 56 "ape-sys/_iofile.h"
struct _IO_FILE;
#line 17 "lib_src/error.h"
enum an_error_code {
ec_none,
ec_abort_header,
ec_terminate_called,
ec_terminate_returned,
ec_already_marked_for_destruction,
ec_main_called_more_than_once,
ec_pure_virtual_called,
ec_bad_cast,
ec_bad_typeid,
ec_array_not_from_vec_new,
ec_terminate_called_more_than_once,
ec_negative_vla_size,
ec_vla_allocation_failed,
ec_deleted_virtual_called,
ec_thread_registration_failed,
ec_last};
#line 45 "lib_src/vla_alloc.c"
struct a_vla_allocation;
#line 64
struct a_vla_pool;
#line 66 "lib_src/basics.h"
typedef unsigned char a_byte;
#line 4 "ape-arch/stddef_arch.h"
#ifndef EDG32
typedef long long _ptrdiff_t;
#line 10
typedef unsigned long long size_t;
#else
typedef long _ptrdiff_t;
#endif
#line 20 "ape-sys/stddef.h"
typedef _ptrdiff_t ptrdiff_t;
#line 21 "ape-sys/stdio.h"
#ifdef EDG32
typedef unsigned long size_t;
#endif
typedef struct _IO_FILE FILE;
#line 44 "lib_src/vla_alloc.c"
typedef struct a_vla_allocation *a_vla_allocation_ptr;
struct a_vla_allocation {


a_byte *block;


a_byte *storage;


void *frame_marker;};
#line 63
typedef struct a_vla_pool *a_vla_pool_ptr;
struct a_vla_pool {


a_vla_allocation_ptr allocations;



ptrdiff_t last_allocation;


ptrdiff_t capacity;


a_byte *normal_block;

ptrdiff_t normal_offset;


a_byte *spare_block;};


typedef struct a_vla_pool a_vla_pool;
#line 66 "ape-sys/stdlib.h"
extern void free(void *);
extern void *malloc(size_t);
extern void *realloc(void *, size_t);
extern void abort(void);
#line 71 "ape-sys/stdio.h"
extern int fprintf(FILE *, const char *, ...);
#line 36 "lib_src/error.h"
extern void __abort_execution(enum an_error_code err_code);
#line 97 "lib_src/vla_alloc.c"
static void _ZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEv(void);
#line 118
static void _ZN33_INTERNAL_11_vla_alloc_c_be8bd49b31increase_curr_vla_pool_capacityEv(void);
#line 133
static void _ZN33_INTERNAL_11_vla_alloc_c_be8bd49b21free_dead_allocationsEPv(void *ptr);
#line 187
extern void __vla_alloc(void *ptr, ptrdiff_t n_bytes);
#line 278
extern void __vla_dealloc(void *ptr);
#line 325
extern void __vla_dealloc_eh(void *ptr);
#line 53 "ape-sys/stdio.h"
extern FILE *stderr;
#line 94 "lib_src/vla_alloc.c"
static a_vla_pool_ptr curr_vla_pool;
#line 103
static a_vla_pool _ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool;
#line 97
static void _ZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEv(void)




{

#ifndef EDG32
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.last_allocation) = (-1LL);
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.capacity) = 250LL;
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.allocations) = ((a_vla_allocation_ptr)(malloc((((unsigned long long)(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.capacity)) * 24ULL))));
#else
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.last_allocation) = (-1L);
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.capacity) = 250L;
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.allocations) = ((a_vla_allocation_ptr)(malloc((((unsigned long)(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.capacity)) * 12UL))));
#endif

if ((_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.allocations) == ((a_vla_allocation_ptr)0)) {
__abort_execution(ec_vla_allocation_failed);
}
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.normal_block) = ((a_byte *)0);
#ifndef EDG32
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.normal_offset) = 32700LL;
#else
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.normal_offset) = 32700L;
#endif
(_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool.spare_block) = ((a_byte *)0);
curr_vla_pool = (&_ZZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEvE4pool); 
}


static void _ZN33_INTERNAL_11_vla_alloc_c_be8bd49b31increase_curr_vla_pool_capacityEv(void)



#ifndef EDG32
{ auto void *__T505762456; auto unsigned long long __T505763104;
(curr_vla_pool->capacity) *= 2LL;
(curr_vla_pool->allocations) = ((a_vla_allocation_ptr)(((__T505762456 = ((void *)(curr_vla_pool->allocations))) , (__T505763104 = (((unsigned long long)(curr_vla_pool->capacity)) * 24ULL))) , (realloc(__T505762456, __T505763104))));
#else
{ auto void *__T9750285208; auto unsigned long __T9750285856;
(curr_vla_pool->capacity) *= 2L;
(curr_vla_pool->allocations) = ((a_vla_allocation_ptr)(((__T9750285208 = ((void *)(curr_vla_pool->allocations))) , (__T9750285856 = (((unsigned long)(curr_vla_pool->capacity)) * 12UL))) , (realloc(__T9750285208, __T9750285856))));
#endif


if ((curr_vla_pool->allocations) == ((a_vla_allocation_ptr)0)) {
__abort_execution(ec_vla_allocation_failed);
} 
}


static void _ZN33_INTERNAL_11_vla_alloc_c_be8bd49b21free_dead_allocationsEPv( void *__3156_42_ptr)
#line 141
{
auto ptrdiff_t __3165_14_alloc_idx; __3165_14_alloc_idx = (curr_vla_pool->last_allocation);


#ifndef EDG32
for (; __3165_14_alloc_idx >= 0LL; --__3165_14_alloc_idx) {
#else
for (; __3165_14_alloc_idx >= 0L; --__3165_14_alloc_idx) {
#endif
auto a_vla_allocation_ptr __3169_27_allocation; __3169_27_allocation = ((curr_vla_pool->allocations) + __3165_14_alloc_idx);
if (((char *)(&__3165_14_alloc_idx)) > ((char *)__3156_42_ptr)) {

if (((char *)(__3169_27_allocation->frame_marker)) < ((char *)__3156_42_ptr)) {
goto __T505770536;
}
} else  {

if (((char *)(__3169_27_allocation->frame_marker)) > ((char *)__3156_42_ptr)) {
goto __T505770536;
}
}
if ((__3169_27_allocation->block) == ((a_byte *)0)) {

free(((void *)(__3169_27_allocation->storage)));
} else  {


auto ptrdiff_t __3187_18_offset; __3187_18_offset = ((__3169_27_allocation->storage) - (__3169_27_allocation->block));
#ifndef EDG32
if (__3187_18_offset == 0LL) {
#else
if (__3187_18_offset == 0L) {
#endif




if ((curr_vla_pool->spare_block) == ((a_byte *)0)) {
(curr_vla_pool->spare_block) = (__3169_27_allocation->block);
} else  {
free(((void *)(__3169_27_allocation->block)));
}
(curr_vla_pool->normal_block) = ((a_byte *)0);
#ifndef EDG32
(curr_vla_pool->normal_offset) = 32700LL;
#else
(curr_vla_pool->normal_offset) = 32700L;
#endif
} else  {
(curr_vla_pool->normal_offset) = __3187_18_offset;
}
(curr_vla_pool->normal_offset) = __3187_18_offset;
}
} __T505770536:;
(curr_vla_pool->last_allocation) = __3165_14_alloc_idx; 
}


void __vla_alloc( void *__3210_39_ptr, 
ptrdiff_t __3211_38_n_bytes)




{
auto ptrdiff_t __3217_25_alloc_idx; auto ptrdiff_t __3217_36_padding;
auto a_vla_allocation_ptr __3218_25_allocation;

#ifndef EDG32
if (__3211_38_n_bytes == 0LL) {
#else
if (__3211_38_n_bytes == 0L) {
#endif


#ifndef EDG32
__3211_38_n_bytes = 1LL;
} else  { if (__3211_38_n_bytes < 0LL) {
#else
__3211_38_n_bytes = 1L;
} else  { if (__3211_38_n_bytes < 0L) {
#endif
__abort_execution(ec_negative_vla_size);
} }
#ifndef EDG32
__3217_36_padding = (8LL - (__3211_38_n_bytes % 8LL));
if (__3217_36_padding != 8LL) {
#else
__3217_36_padding = (8L - (__3211_38_n_bytes % 8L));
if (__3217_36_padding != 8L) {
#endif


__3211_38_n_bytes += __3217_36_padding;
}
if (curr_vla_pool == ((a_vla_pool_ptr)0)) {

_ZN33_INTERNAL_11_vla_alloc_c_be8bd49b18init_curr_vla_poolEv();
} else  {



auto ptrdiff_t __3240_16_last_idx; __3240_16_last_idx = (curr_vla_pool->last_allocation);
#ifndef EDG32
if (__3240_16_last_idx >= 0LL) {
#else
if (__3240_16_last_idx >= 0L) {
#endif
if (((char *)(&__3240_16_last_idx)) > ((char *)__3210_39_ptr)) {

if (((char *)(((curr_vla_pool->allocations)[__3240_16_last_idx]).frame_marker)) > ((char *)(&__3217_25_alloc_idx)))
{
_ZN33_INTERNAL_11_vla_alloc_c_be8bd49b21free_dead_allocationsEPv(((void *)(&__3217_25_alloc_idx)));
}
} else  {

if (((char *)(((curr_vla_pool->allocations)[__3240_16_last_idx]).frame_marker)) < ((char *)(&__3217_25_alloc_idx)))
{
_ZN33_INTERNAL_11_vla_alloc_c_be8bd49b21free_dead_allocationsEPv(((void *)(&__3217_25_alloc_idx)));
}
}
}
}
__3217_25_alloc_idx = (++(curr_vla_pool->last_allocation));
if (__3217_25_alloc_idx == (curr_vla_pool->capacity)) {

_ZN33_INTERNAL_11_vla_alloc_c_be8bd49b31increase_curr_vla_pool_capacityEv();
}
__3218_25_allocation = ((curr_vla_pool->allocations) + __3217_25_alloc_idx);
(__3218_25_allocation->frame_marker) = ((void *)(&__3217_25_alloc_idx));
#ifndef EDG32
if (__3211_38_n_bytes >= 4096LL) {
#else
if (__3211_38_n_bytes >= 4096L) {
#endif

auto a_byte *__3266_14_special_block; __3266_14_special_block = ((a_byte *)(malloc(((size_t)__3211_38_n_bytes))));
if (__3266_14_special_block == ((a_byte *)0)) {
__abort_execution(ec_vla_allocation_failed);
}
(__3218_25_allocation->storage) = ((*((a_byte **)__3210_39_ptr)) = __3266_14_special_block);


(__3218_25_allocation->block) = ((a_byte *)0);
} else  {

#ifndef EDG32
if (((curr_vla_pool->normal_block) == ((a_byte *)0)) || ((32700LL - (curr_vla_pool->normal_offset)) < (__3211_38_n_bytes - 1LL)))
#else
if (((curr_vla_pool->normal_block) == ((a_byte *)0)) || ((32700L - (curr_vla_pool->normal_offset)) < (__3211_38_n_bytes - 1L)))
#endif
{



if ((curr_vla_pool->spare_block) != ((a_byte *)0)) {
(curr_vla_pool->normal_block) = (curr_vla_pool->spare_block);
(curr_vla_pool->spare_block) = ((a_byte *)0);
} else  {
#ifndef EDG32
(curr_vla_pool->normal_block) = ((a_byte *)(malloc(32700ULL)));
#else
(curr_vla_pool->normal_block) = ((a_byte *)(malloc(32700UL)));
#endif
if ((curr_vla_pool->normal_block) == ((a_byte *)0)) {
__abort_execution(ec_vla_allocation_failed);
}
}
#ifndef EDG32
(curr_vla_pool->normal_offset) = 0LL;
#else
(curr_vla_pool->normal_offset) = 0L;
#endif
}
(__3218_25_allocation->storage) = ((*((a_byte **)__3210_39_ptr)) = ((a_byte *)((curr_vla_pool->normal_block) + (curr_vla_pool->normal_offset))));


(__3218_25_allocation->block) = (curr_vla_pool->normal_block);
(curr_vla_pool->normal_offset) += __3211_38_n_bytes;
} 
}


void __vla_dealloc( void *__3301_36_ptr)



{
auto ptrdiff_t __3306_14_alloc_idx; __3306_14_alloc_idx = (curr_vla_pool->last_allocation);



for (; ; --__3306_14_alloc_idx) {
auto a_vla_allocation_ptr __3311_27_allocation; __3311_27_allocation = ((curr_vla_pool->allocations) + __3306_14_alloc_idx);

#ifndef EDG32
if (!(__3306_14_alloc_idx >= 0LL)) { { fprintf(stderr, ((const char *)"Assertion failed in file \"%s\", line %d\n"), ((const char *)("lib_src/vla_alloc.c")), 290); abort(); } } ;
#else
if (!(__3306_14_alloc_idx >= 0L)) { { fprintf(stderr, ((const char *)"Assertion failed in file \"%s\", line %d\n"), ((const char *)("vla_alloc.c")), 290); abort(); } } ;
#endif
if ((__3311_27_allocation->block) == ((a_byte *)0)) {

free(((void *)(__3311_27_allocation->storage)));
if ((__3311_27_allocation->storage) == (*((a_byte **)__3301_36_ptr))) {
goto __T505839104;
}
} else  {


auto ptrdiff_t __3323_18_offset; __3323_18_offset = ((__3311_27_allocation->storage) - (__3311_27_allocation->block));
#ifndef EDG32
if (__3323_18_offset == 0LL) {
#else
if (__3323_18_offset == 0L) {
#endif




if ((curr_vla_pool->spare_block) == ((a_byte *)0)) {
(curr_vla_pool->spare_block) = (__3311_27_allocation->block);
} else  {
free(((void *)(__3311_27_allocation->block)));
}
(curr_vla_pool->normal_block) = ((a_byte *)0);
#ifndef EDG32
(curr_vla_pool->normal_offset) = 32700LL;
#else
(curr_vla_pool->normal_offset) = 32700L;
#endif
} else  {
(curr_vla_pool->normal_offset) = __3323_18_offset;
}
if ((__3311_27_allocation->storage) == (*((a_byte **)__3301_36_ptr))) {
goto __T505839104;
}
}
} __T505839104:;
#ifndef EDG32
(curr_vla_pool->last_allocation) = (__3306_14_alloc_idx - 1LL); 
#else
(curr_vla_pool->last_allocation) = (__3306_14_alloc_idx - 1L); 
#endif
}


void __vla_dealloc_eh( void *__3348_39_ptr)




{
__vla_dealloc(((void *)(&__3348_39_ptr))); 
}
