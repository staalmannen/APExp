typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

/*
 * If *p is *old, make it new and return 1; else *old = *p and return 0.
 * For 386, amd64, arm64 and riscv64 in arch/$objtype/atomcas.s, for the others in atomcaslock.c.
 */
extern int _cas1(u8*, u8*, u32);
extern int _cas2(u16*, u16*, u32);
extern int _cas4(u32*, u32*, u32);
extern int _cas8(u64*, u64*, u64);
