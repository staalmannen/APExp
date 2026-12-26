#ifndef __STDBIT_H
#define __STDBIT_H
/* C23 7.18: bits and bytes.  Macros over cc/builtin.c. */
#define __STDC_VERSION_STDBIT_H__ 202311L

#include <stddef.h>
#include <stdint.h>
#include <endian.h>
#include <stdbool.h>

#define __STDC_ENDIAN_LITTLE__ __LITTLE_ENDIAN
#define __STDC_ENDIAN_BIG__ __BIG_ENDIAN
#define __STDC_ENDIAN_NATIVE__ __BYTE_ORDER

#ifndef __cplusplus

/* v as unsigned long long, its complement, and the width, of v's own type */
#define __sb_w(v) ((int)sizeof(v)*8)
#define __sb_n(v) ((__typeof__(v))~(v))

#define stdc_leading_zeros(v) ((unsigned)__builtin_clzg((v), __sb_w(v)))
#define stdc_leading_ones(v) ((unsigned)__builtin_clzg(__sb_n(v), __sb_w(v)))
#define stdc_trailing_zeros(v) ((unsigned)__builtin_ctzg((v), __sb_w(v)))
#define stdc_trailing_ones(v) ((unsigned)__builtin_ctzg(__sb_n(v), __sb_w(v)))
#define stdc_count_ones(v) ((unsigned)__builtin_popcountg(v))
#define stdc_count_zeros(v) ((unsigned)__builtin_popcountg(__sb_n(v)))
#define stdc_has_single_bit(v) ((bool)(__builtin_popcountg(v) == 1))
/* a position counts from 1; 0 is `there is none' */
#define stdc_first_leading_zero(v) ((unsigned)(__builtin_clzg(__sb_n(v), -1) + 1))
#define stdc_first_leading_one(v) ((unsigned)(__builtin_clzg((v), -1) + 1))
#define stdc_first_trailing_zero(v) ((unsigned)(__builtin_ctzg(__sb_n(v), -1) + 1))
#define stdc_first_trailing_one(v) ((unsigned)(__builtin_ctzg((v), -1) + 1))
#define stdc_bit_width(v) ((unsigned)(__sb_w(v) - __builtin_clzg((v), __sb_w(v))))

extern unsigned long long __stdc_bit_floor(unsigned long long);
extern unsigned long long __stdc_bit_ceil(unsigned long long);
#define stdc_bit_floor(v) ((__typeof__(v))__stdc_bit_floor(v))
#define stdc_bit_ceil(v) ((__typeof__(v))__stdc_bit_ceil(v))

#define stdc_leading_zeros_uc(v) stdc_leading_zeros((unsigned char)(v))
#define stdc_leading_zeros_us(v) stdc_leading_zeros((unsigned short)(v))
#define stdc_leading_zeros_ui(v) stdc_leading_zeros((unsigned int)(v))
#define stdc_leading_zeros_ul(v) stdc_leading_zeros((unsigned long)(v))
#define stdc_leading_zeros_ull(v) stdc_leading_zeros((unsigned long long)(v))
#define stdc_leading_ones_uc(v) stdc_leading_ones((unsigned char)(v))
#define stdc_leading_ones_us(v) stdc_leading_ones((unsigned short)(v))
#define stdc_leading_ones_ui(v) stdc_leading_ones((unsigned int)(v))
#define stdc_leading_ones_ul(v) stdc_leading_ones((unsigned long)(v))
#define stdc_leading_ones_ull(v) stdc_leading_ones((unsigned long long)(v))
#define stdc_trailing_zeros_uc(v) stdc_trailing_zeros((unsigned char)(v))
#define stdc_trailing_zeros_us(v) stdc_trailing_zeros((unsigned short)(v))
#define stdc_trailing_zeros_ui(v) stdc_trailing_zeros((unsigned int)(v))
#define stdc_trailing_zeros_ul(v) stdc_trailing_zeros((unsigned long)(v))
#define stdc_trailing_zeros_ull(v) stdc_trailing_zeros((unsigned long long)(v))
#define stdc_trailing_ones_uc(v) stdc_trailing_ones((unsigned char)(v))
#define stdc_trailing_ones_us(v) stdc_trailing_ones((unsigned short)(v))
#define stdc_trailing_ones_ui(v) stdc_trailing_ones((unsigned int)(v))
#define stdc_trailing_ones_ul(v) stdc_trailing_ones((unsigned long)(v))
#define stdc_trailing_ones_ull(v) stdc_trailing_ones((unsigned long long)(v))
#define stdc_first_leading_zero_uc(v) stdc_first_leading_zero((unsigned char)(v))
#define stdc_first_leading_zero_us(v) stdc_first_leading_zero((unsigned short)(v))
#define stdc_first_leading_zero_ui(v) stdc_first_leading_zero((unsigned int)(v))
#define stdc_first_leading_zero_ul(v) stdc_first_leading_zero((unsigned long)(v))
#define stdc_first_leading_zero_ull(v) stdc_first_leading_zero((unsigned long long)(v))
#define stdc_first_leading_one_uc(v) stdc_first_leading_one((unsigned char)(v))
#define stdc_first_leading_one_us(v) stdc_first_leading_one((unsigned short)(v))
#define stdc_first_leading_one_ui(v) stdc_first_leading_one((unsigned int)(v))
#define stdc_first_leading_one_ul(v) stdc_first_leading_one((unsigned long)(v))
#define stdc_first_leading_one_ull(v) stdc_first_leading_one((unsigned long long)(v))
#define stdc_first_trailing_zero_uc(v) stdc_first_trailing_zero((unsigned char)(v))
#define stdc_first_trailing_zero_us(v) stdc_first_trailing_zero((unsigned short)(v))
#define stdc_first_trailing_zero_ui(v) stdc_first_trailing_zero((unsigned int)(v))
#define stdc_first_trailing_zero_ul(v) stdc_first_trailing_zero((unsigned long)(v))
#define stdc_first_trailing_zero_ull(v) stdc_first_trailing_zero((unsigned long long)(v))
#define stdc_first_trailing_one_uc(v) stdc_first_trailing_one((unsigned char)(v))
#define stdc_first_trailing_one_us(v) stdc_first_trailing_one((unsigned short)(v))
#define stdc_first_trailing_one_ui(v) stdc_first_trailing_one((unsigned int)(v))
#define stdc_first_trailing_one_ul(v) stdc_first_trailing_one((unsigned long)(v))
#define stdc_first_trailing_one_ull(v) stdc_first_trailing_one((unsigned long long)(v))
#define stdc_count_zeros_uc(v) stdc_count_zeros((unsigned char)(v))
#define stdc_count_zeros_us(v) stdc_count_zeros((unsigned short)(v))
#define stdc_count_zeros_ui(v) stdc_count_zeros((unsigned int)(v))
#define stdc_count_zeros_ul(v) stdc_count_zeros((unsigned long)(v))
#define stdc_count_zeros_ull(v) stdc_count_zeros((unsigned long long)(v))
#define stdc_count_ones_uc(v) stdc_count_ones((unsigned char)(v))
#define stdc_count_ones_us(v) stdc_count_ones((unsigned short)(v))
#define stdc_count_ones_ui(v) stdc_count_ones((unsigned int)(v))
#define stdc_count_ones_ul(v) stdc_count_ones((unsigned long)(v))
#define stdc_count_ones_ull(v) stdc_count_ones((unsigned long long)(v))
#define stdc_has_single_bit_uc(v) stdc_has_single_bit((unsigned char)(v))
#define stdc_has_single_bit_us(v) stdc_has_single_bit((unsigned short)(v))
#define stdc_has_single_bit_ui(v) stdc_has_single_bit((unsigned int)(v))
#define stdc_has_single_bit_ul(v) stdc_has_single_bit((unsigned long)(v))
#define stdc_has_single_bit_ull(v) stdc_has_single_bit((unsigned long long)(v))
#define stdc_bit_width_uc(v) stdc_bit_width((unsigned char)(v))
#define stdc_bit_width_us(v) stdc_bit_width((unsigned short)(v))
#define stdc_bit_width_ui(v) stdc_bit_width((unsigned int)(v))
#define stdc_bit_width_ul(v) stdc_bit_width((unsigned long)(v))
#define stdc_bit_width_ull(v) stdc_bit_width((unsigned long long)(v))
#define stdc_bit_floor_uc(v) stdc_bit_floor((unsigned char)(v))
#define stdc_bit_floor_us(v) stdc_bit_floor((unsigned short)(v))
#define stdc_bit_floor_ui(v) stdc_bit_floor((unsigned int)(v))
#define stdc_bit_floor_ul(v) stdc_bit_floor((unsigned long)(v))
#define stdc_bit_floor_ull(v) stdc_bit_floor((unsigned long long)(v))
#define stdc_bit_ceil_uc(v) stdc_bit_ceil((unsigned char)(v))
#define stdc_bit_ceil_us(v) stdc_bit_ceil((unsigned short)(v))
#define stdc_bit_ceil_ui(v) stdc_bit_ceil((unsigned int)(v))
#define stdc_bit_ceil_ul(v) stdc_bit_ceil((unsigned long)(v))
#define stdc_bit_ceil_ull(v) stdc_bit_ceil((unsigned long long)(v))

#endif
#endif
