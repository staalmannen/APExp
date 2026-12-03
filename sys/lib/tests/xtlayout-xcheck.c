/*
 * xtlayout-xcheck.c -- does Xt's XrmResource overlay XtResource exactly?
 *
 * _XtCompileResourceList rewrites a widget class's XtResource array IN PLACE
 * through XrmResource, so the two must agree in size and in every offset.
 * Upstream declared the quark fields `long`, which is pointer-sized only on
 * LP64; under kencc (LLP64) XrmResource was 32 bytes against 48, and the
 * first Xt program on 9front died with pc=0x3c00000001 -- resource_size 1
 * and resource_offset 60 read together as an XtRCallProc default and called.
 * A host gcc build cannot see it (its long is 8), so this is compiled by the
 * host-built kencc; a failing check is a compile error, "array size must be
 * a positive constant", one per field.  Run xtlayout-xcheck.sh.
 */
#include <X11/IntrinsicP.h>
#include <stddef.h>
#define SAME(a,b) ((a)==(b) ? 1 : -1)
char c0[SAME(sizeof(XtResource), sizeof(XrmResource))];
char c1[SAME(offsetof(XtResource, resource_class), offsetof(XrmResource, xrm_class))];
char c2[SAME(offsetof(XtResource, resource_type), offsetof(XrmResource, xrm_type))];
char c3[SAME(offsetof(XtResource, resource_size), offsetof(XrmResource, xrm_size))];
char c4[SAME(offsetof(XtResource, resource_offset), offsetof(XrmResource, xrm_offset))];
char c5[SAME(offsetof(XtResource, default_type), offsetof(XrmResource, xrm_default_type))];
char c6[SAME(offsetof(XtResource, default_addr), offsetof(XrmResource, xrm_default_addr))];
