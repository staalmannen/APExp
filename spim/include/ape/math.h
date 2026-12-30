/*
 * 9legacy has a <math.h> here, in the directory of the architecture, which
 * is searched before /sys/include/ape (docs/notes/invariants.md): this file
 * hides it.
 */
#include <math_generic.h>
