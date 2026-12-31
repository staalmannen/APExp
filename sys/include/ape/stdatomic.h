#ifndef _STDATOMIC_H
#define _STDATOMIC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	memory_order_relaxed = 0,
	memory_order_consume = 1,
	memory_order_acquire = 2,
	memory_order_release = 3,
	memory_order_acq_rel = 4,
	memory_order_seq_cst = 5
} memory_order;

/*
 * With kencc _Atomic is a qualifier: x++, x += n, x = n and reading x are each
 * one atomic operation, as strong as memory_order_seq_cst.  C++ has no such
 * qualifier (nor, here, <atomic>), and gets the types alone.
 */
#ifdef __cplusplus
#define _Atomic
#endif
typedef _Atomic _Bool                   atomic_bool;
typedef _Atomic char                    atomic_char;
typedef _Atomic signed char             atomic_schar;
typedef _Atomic unsigned char           atomic_uchar;
typedef _Atomic short                   atomic_short;
typedef _Atomic unsigned short          atomic_ushort;
typedef _Atomic int                     atomic_int;
typedef _Atomic unsigned int            atomic_uint;
typedef _Atomic long                    atomic_long;
typedef _Atomic unsigned long           atomic_ulong;
typedef _Atomic long long               atomic_llong;
typedef _Atomic unsigned long long      atomic_ullong;
typedef _Atomic wchar_t                 atomic_wchar_t;
typedef _Atomic int_least8_t            atomic_int_least8_t;
typedef _Atomic uint_least8_t           atomic_uint_least8_t;
typedef _Atomic int_least16_t           atomic_int_least16_t;
typedef _Atomic uint_least16_t          atomic_uint_least16_t;
typedef _Atomic int_least32_t           atomic_int_least32_t;
typedef _Atomic uint_least32_t          atomic_uint_least32_t;
typedef _Atomic int_least64_t           atomic_int_least64_t;
typedef _Atomic uint_least64_t          atomic_uint_least64_t;
typedef _Atomic int_fast8_t             atomic_int_fast8_t;
typedef _Atomic uint_fast8_t            atomic_uint_fast8_t;
typedef _Atomic int_fast16_t            atomic_int_fast16_t;
typedef _Atomic uint_fast16_t           atomic_uint_fast16_t;
typedef _Atomic int_fast32_t            atomic_int_fast32_t;
typedef _Atomic uint_fast32_t           atomic_uint_fast32_t;
typedef _Atomic int_fast64_t            atomic_int_fast64_t;
typedef _Atomic uint_fast64_t           atomic_uint_fast64_t;
typedef _Atomic intptr_t                atomic_intptr_t;
typedef _Atomic uintptr_t               atomic_uintptr_t;
typedef _Atomic size_t                  atomic_size_t;
typedef _Atomic ptrdiff_t               atomic_ptrdiff_t;
typedef _Atomic intmax_t                atomic_intmax_t;
typedef _Atomic uintmax_t               atomic_uintmax_t;

/* a lock of its own, so that it is one on every machine */
typedef struct { _Atomic int _val; } atomic_flag;
#define ATOMIC_FLAG_INIT { 0 }

#if defined(__x86_64__) || defined(__i386__) || defined(__arm64__) || defined(__riscv)
#define __ATOMIC_LF	2	/* compare and swap, libap/arch/$objtype/atomcas.s */
#else
#define __ATOMIC_LF	0	/* one lock, libap/builtin/atomcaslock.c */
#endif
#define ATOMIC_BOOL_LOCK_FREE     __ATOMIC_LF
#define ATOMIC_CHAR_LOCK_FREE     __ATOMIC_LF
#define ATOMIC_CHAR16_T_LOCK_FREE __ATOMIC_LF
#define ATOMIC_CHAR32_T_LOCK_FREE __ATOMIC_LF
#define ATOMIC_WCHAR_T_LOCK_FREE  __ATOMIC_LF
#define ATOMIC_SHORT_LOCK_FREE    __ATOMIC_LF
#define ATOMIC_INT_LOCK_FREE      __ATOMIC_LF
#define ATOMIC_LONG_LOCK_FREE     __ATOMIC_LF
#define ATOMIC_LLONG_LOCK_FREE    __ATOMIC_LF
#define ATOMIC_POINTER_LOCK_FREE  __ATOMIC_LF

#define ATOMIC_VAR_INIT(val) (val)
#define kill_dependency(y) (y)

#ifndef __cplusplus
/*
 * The orders are accepted and not looked at: everything is seq_cst.  The
 * builtins (cc/builtin.c) work for every integer and pointer type, by its own
 * width, and count objects where the object is a pointer.
 */
#define atomic_thread_fence(order) __c11_atomic_thread_fence(order)
#define atomic_signal_fence(order) __c11_atomic_signal_fence(order)
#define atomic_is_lock_free(obj) __c11_atomic_is_lock_free(sizeof(*(obj)))

#define atomic_init(obj, val) __c11_atomic_init(obj, val)
#define atomic_store(obj, val) __c11_atomic_store(obj, val, 5)
#define atomic_store_explicit(obj, val, order) __c11_atomic_store(obj, val, order)
#define atomic_load(obj) __c11_atomic_load(obj, 5)
#define atomic_load_explicit(obj, order) __c11_atomic_load(obj, order)
#define atomic_exchange(obj, val) __c11_atomic_exchange(obj, val, 5)
#define atomic_exchange_explicit(obj, val, order) __c11_atomic_exchange(obj, val, order)

#define atomic_compare_exchange_strong(obj, expected, val) \
	__c11_atomic_compare_exchange_strong(obj, expected, val, 5, 5)
#define atomic_compare_exchange_strong_explicit(obj, expected, val, succ, fail) \
	__c11_atomic_compare_exchange_strong(obj, expected, val, succ, fail)
#define atomic_compare_exchange_weak(obj, expected, val) \
	__c11_atomic_compare_exchange_weak(obj, expected, val, 5, 5)
#define atomic_compare_exchange_weak_explicit(obj, expected, val, succ, fail) \
	__c11_atomic_compare_exchange_weak(obj, expected, val, succ, fail)

#define atomic_fetch_add(obj, val) __c11_atomic_fetch_add(obj, val, 5)
#define atomic_fetch_add_explicit(obj, val, order) __c11_atomic_fetch_add(obj, val, order)
#define atomic_fetch_sub(obj, val) __c11_atomic_fetch_sub(obj, val, 5)
#define atomic_fetch_sub_explicit(obj, val, order) __c11_atomic_fetch_sub(obj, val, order)
#define atomic_fetch_and(obj, val) __c11_atomic_fetch_and(obj, val, 5)
#define atomic_fetch_and_explicit(obj, val, order) __c11_atomic_fetch_and(obj, val, order)
#define atomic_fetch_or(obj, val) __c11_atomic_fetch_or(obj, val, 5)
#define atomic_fetch_or_explicit(obj, val, order) __c11_atomic_fetch_or(obj, val, order)
#define atomic_fetch_xor(obj, val) __c11_atomic_fetch_xor(obj, val, 5)
#define atomic_fetch_xor_explicit(obj, val, order) __c11_atomic_fetch_xor(obj, val, order)

#define atomic_flag_test_and_set(obj) \
	((_Bool)__c11_atomic_exchange(&(obj)->_val, 1, 5))
#define atomic_flag_test_and_set_explicit(obj, order) \
	((_Bool)__c11_atomic_exchange(&(obj)->_val, 1, order))
#define atomic_flag_clear(obj) __c11_atomic_store(&(obj)->_val, 0, 5)
#define atomic_flag_clear_explicit(obj, order) __c11_atomic_store(&(obj)->_val, 0, order)
#endif

#ifdef __cplusplus
#undef _Atomic
}
#endif

#endif /* _STDATOMIC_H */
