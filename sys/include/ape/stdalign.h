#ifndef __STDALIGN_H
#define __STDALIGN_H

/* kencc aligns by 1, 2, 4 or 8 and refuses more. */
#ifndef __cplusplus
#define alignas _Alignas
#define alignof _Alignof
#endif
#define __alignas_is_defined 1
#define __alignof_is_defined 1

#endif
