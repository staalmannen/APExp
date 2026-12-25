#ifndef _BSD_EXTENSION
#define _BSD_EXTENSION
#endif
#include <bsd.h>

#ifndef __STRINGS_H
#define __STRINGS_H
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _LOCALE_T
#define _LOCALE_T
typedef struct __locale_struct *locale_t;
#endif
extern int strcasecmp_l(const char *, const char *, locale_t);
extern int strncasecmp_l(const char *, const char *, size_t, locale_t);
#ifdef __cplusplus
}
#endif
#endif

