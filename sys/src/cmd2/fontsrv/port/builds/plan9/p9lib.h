/****************************************************************************
 *
 * ftstdlib.h
 *
 *   Plan 9-specific library and header configuration file
 *
 * Copyright (C) 2002-2026 by
 * David Turner, Robert Wilhelm, Werner Lemberg and Yaroslav Kolomiiets.
 *
 * This file is part of the FreeType project, and may only be used,
 * modified, and distributed under the terms of the FreeType project
 * license, LICENSE.TXT.  By continuing to use, modify, or distribute
 * this file you indicate that you have read the license and
 * understand and accept it fully.
 *
 */
#ifndef FTSTDLIB_H_
#define FTSTDLIB_H_

#include <u.h>
#include <libc.h>
/*
 * NOT <ape/limits.h>: this is NATIVE code (6c, <u.h>), and APExp's
 * <ape/limits.h> is a wrapper that includes <limits_generic.h>, which
 * exists only on APE's include path -- so a from-scratch native build
 * stopped here with `Could not find include file <limits_generic.h>'.
 * Plan 9's native data model is the same on every architecture
 * (char 8, short 16, int and long 32, vlong 64), so the limits are
 * written out rather than borrowed from the other world.
 */
#include <stdio.h>

#define size_t   	ulong
#define ptrdiff_t	int

#define ft_ptrdiff_t  ptrdiff_t

/*
 * AND the plain <limits.h> names too, not only the FT_ ones: upstream
 * uses them directly -- ftimage.h's FT_OUTLINE_POINTS_MAX is USHRT_MAX,
 * ftgrays.c's CELL_MAX_X_VALUE is INT_MAX, bdflib.c tests SHRT_MAX --
 * because its own ftstdlib.h includes <limits.h>.  Native Plan 9 has no
 * <limits.h>, so writing out only the FT_ names gave
 * `ftgloadr.c:229 name not declared: USHRT_MAX'.  Guarded, in case a
 * file has already defined one.
 */
#ifndef CHAR_BIT
#define CHAR_BIT	8
#endif
#ifndef SCHAR_MAX
#define SCHAR_MAX	127
#endif
#ifndef SCHAR_MIN
#define SCHAR_MIN	(-SCHAR_MAX-1)
#endif
#ifndef UCHAR_MAX
#define UCHAR_MAX	255
#endif
#ifndef CHAR_MAX
#define CHAR_MAX	SCHAR_MAX	/* kencc's char is signed */
#endif
#ifndef CHAR_MIN
#define CHAR_MIN	SCHAR_MIN
#endif
#ifndef SHRT_MAX
#define SHRT_MAX	0x7FFF
#endif
#ifndef SHRT_MIN
#define SHRT_MIN	(-SHRT_MAX-1)
#endif
#ifndef USHRT_MAX
#define USHRT_MAX	0xFFFF
#endif
#ifndef INT_MAX
#define INT_MAX		0x7FFFFFFF
#endif
#ifndef INT_MIN
#define INT_MIN		(-INT_MAX-1)
#endif
#ifndef UINT_MAX
#define UINT_MAX	0xFFFFFFFFU
#endif
#ifndef LONG_MAX
#define LONG_MAX	0x7FFFFFFFL
#endif
#ifndef LONG_MIN
#define LONG_MIN	(-LONG_MAX-1)
#endif
#ifndef ULONG_MAX
#define ULONG_MAX	0xFFFFFFFFUL
#endif
#ifndef LLONG_MAX
#define LLONG_MAX	0x7FFFFFFFFFFFFFFFLL
#endif
#ifndef LLONG_MIN
#define LLONG_MIN	(-LLONG_MAX-1)
#endif
#ifndef ULLONG_MAX
#define ULLONG_MAX	0xFFFFFFFFFFFFFFFFULL
#endif

#define FT_CHAR_BIT    CHAR_BIT
#define FT_USHORT_MAX  USHRT_MAX
#define FT_INT_MAX     INT_MAX
#define FT_INT_MIN     INT_MIN
#define FT_UINT_MAX    UINT_MAX
#define FT_LONG_MIN    LONG_MIN
#define FT_LONG_MAX    LONG_MAX
#define FT_ULONG_MAX   ULONG_MAX
#define FT_LLONG_MAX   LLONG_MAX
#define FT_LLONG_MIN   LLONG_MIN
#define FT_ULLONG_MAX  ULLONG_MAX

#define ft_memchr   memchr
#define ft_memcmp   memcmp
#define ft_memcpy   memcpy
#define ft_memmove  memmove
#define ft_memset   memset
#define ft_strcat   strcat
#define ft_strcmp   strcmp
#define ft_strcpy   strcpy
#define ft_strlen   strlen
#define ft_strncmp  strncmp
#define ft_strncpy  strncpy
#define ft_strrchr  strrchr
#define ft_strstr   strstr

#define FT_FILE      FILE
#define ft_fclose    fclose
#define ft_fopen     fopen
#define ft_fread     fread
#define ft_fseek     fseek
#define ft_ftell     ftell
#define ft_snprintf  snprintf
#define ft_sprintf sprintf 

#define ft_qsort  qsort

#define ft_scalloc   calloc
#define ft_sfree     free
#define ft_smalloc   malloc
#define ft_srealloc  realloc

#define ft_strtol  strtol
#define ft_getenv  getenv

#define ft_jmp_buf     jmp_buf

#define ft_longjmp     longjmp
#define ft_setjmp( b ) setjmp( *(ft_jmp_buf*) &(b) )

#endif /* FTSTDLIB_H_ */
