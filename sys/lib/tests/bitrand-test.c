/*
 * bitrand-test.c -- random reads, writes and initialisers of bit-fields.
 *
 * GENERATED: bitrand-gen.py, seeds 1 to 3, with clang's answers for 64 and
 * for 32 bits. When a line fails, make its function print what it mixes in.
 *
 *	pcc -o bitrand-test bitrand-test.c && ./bitrand-test
 *
 * gcc fails some of them: see bitrand-gen.py. Signed overflow is meant to
 * wrap (clang -fwrapv).
 */
#include <stdio.h>
#include <string.h>

typedef unsigned long long U;
static U h; static int calls;
static void mix(U v){ h = (h ^ v) * 1099511628211ULL; h ^= h >> 29; }
static void mem(void *p, int n){ unsigned char *c = p; while(n-- > 0) mix(*c++); }
static int two(int v){ calls++; return v; }
struct S100 { unsigned char b0 : 2; unsigned long long b1 : 49; long long b2 : 1; };
static struct S100 s100 = { -2, -1708421344, -4199915739713061156LL }, d100 = { .b0 = -1217196320, .b1 = -4075978081669383712LL }, a100[2] = { { -2, -1708421344, -4199915739713061156LL }, { 1132587152, -17986283, -662711679 } };
static struct S100 *gp100(void){ calls++; return &a100[1]; }
static void t100(void){
	struct S100 l = { -2, -1708421344, -4199915739713061156LL }, *p = &a100[0], z; int i; long long v = -2; int w = 95; unsigned u = 92297589U;
	mix(sizeof(struct S100)); mem(&s100, sizeof s100); mem(&d100, sizeof d100); mem(a100, sizeof a100);
	mix(s100.b0); mix(s100.b1); mix(s100.b2);mix(d100.b0); mix(d100.b1); mix(d100.b2);mix(a100[1].b0); mix(a100[1].b1); mix(a100[1].b2);mix(l.b0); mix(l.b1); mix(l.b2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2);
	i = 1; v ^= (l.b2 /= 1); mix(calls);
	i = 1; p->b2++; mix(calls);
	i = 1; if(z.b1 &= two(5) + p->b0) mix(3); else mix(4); mix(calls);
	i = 1; if(z.b0 &= w) mix(3); else mix(4); mix(calls);
	i = 0; mix(l.b1 /= -5); mix(calls);
	i = 0; v ^= (l.b2 ? l.b0 : w); mix(calls);
	i = 1; mix(gp100()->b2 *= 2); mix(calls);
	i = 1; mix(p->b2++); mix(calls);
	i = 1; v ^= (a100[i].b2 = (U)p->b1 << 2); mix(calls);
	i = 0; mix(p->b2 ? z.b0 : w); mix(calls);
	i = 0; v ^= (l.b2 = w); mix(calls);
	i = 1; if(p->b0 &= w) mix(3); else mix(4); mix(calls);
	i = 1; if(p->b0 &= !p->b0) mix(3); else mix(4); mix(calls);
	i = 0; if(s100.b1 = (z.b2 = w)) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2);mix(z.b0); mix(z.b1); mix(z.b2);mix(p->b0); mix(p->b1); mix(p->b2);mem(a100, sizeof a100); mem(&s100, sizeof s100); mix(v);
}
struct S101 { unsigned short b0 : 16; unsigned short b1 : 1; short m2; short m3; long long b4 : 1; };
static struct S101 s101 = { -2015626971, 325755917, -3527292085291846451LL, 1040149630851287555LL, -7 }, d101 = { .b0 = -8, .m3 = -1212940276, .b4 = 3889542005117544540LL }, a101[2] = { { -2015626971, 325755917, -3527292085291846451LL, 1040149630851287555LL, -7 }, { 7, -3, -1263743623, 1703236912, -1313750401 } };
static struct S101 *gp101(void){ calls++; return &a101[1]; }
static void t101(void){
	struct S101 l = { -2015626971, 325755917, -3527292085291846451LL, 1040149630851287555LL, -7 }, *p = &a101[0], z; int i; long long v = 1880997674; int w = 71; unsigned u = 1675297276U;
	mix(sizeof(struct S101)); mem(&s101, sizeof s101); mem(&d101, sizeof d101); mem(a101, sizeof a101);
	mix(s101.b0); mix(s101.b1); mix(s101.m2); mix(s101.m3); mix(s101.b4);mix(d101.b0); mix(d101.b1); mix(d101.m2); mix(d101.m3); mix(d101.b4);mix(a101[1].b0); mix(a101[1].b1); mix(a101[1].m2); mix(a101[1].m3); mix(a101[1].b4);mix(l.b0); mix(l.b1); mix(l.m2); mix(l.m3); mix(l.b4);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.m2); mix(z.m3); mix(z.b4);
	i = 0; mix(l.b4 >>= 0); mix(calls);
	i = 0; if(++gp101()->b1) mix(3); else mix(4); mix(calls);
	i = 1; mix(gp101()->b0 ? p->m3 : w); mix(calls);
	i = 0; if(l.b0 &= u) mix(3); else mix(4); mix(calls);
	i = 0; if(gp101()->m2 %= 13LL) mix(3); else mix(4); mix(calls);
	i = 0; if(z.b1 ? p->b4 : w) mix(3); else mix(4); mix(calls);
	i = 1; l.b0 -= w; mix(calls);
	i = 0; mix(a101[i].b4 ? l.b4 : w); mix(calls);
	i = 1; if(s101.m2 = !z.m2) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (s101.b0 = ~l.b0); mix(calls);
	i = 0; ++p->b0; mix(calls);
	i = 1; v ^= (z.m3 = u); mix(calls);
	i = 1; gp101()->b4++; mix(calls);
	i = 1; v ^= (l.b1 /= 3); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.m2); mix(l.m3); mix(l.b4);mix(z.b0); mix(z.b1); mix(z.m2); mix(z.m3); mix(z.b4);mix(p->b0); mix(p->b1); mix(p->m2); mix(p->m3); mix(p->b4);mem(a101, sizeof a101); mem(&s101, sizeof s101); mix(v);
}
struct S102 { unsigned char b0 : 6; unsigned long long : 46; short m2; unsigned short b3 : 16; };
static struct S102 s102 = { 5, 9, -416412498534335908LL }, d102 = { .b0 = 1490932464, .m2 = 1809690777, .b3 = -711532577 }, a102[2] = { { 5, 9, -416412498534335908LL }, { 9, -90425768608255782LL, -2 } };
static struct S102 *gp102(void){ calls++; return &a102[1]; }
static void t102(void){
	struct S102 l = { 5, 9, -416412498534335908LL }, *p = &a102[0], z; int i; long long v = -996158308; int w = 42; unsigned u = 3726124871U;
	mix(sizeof(struct S102)); mem(&s102, sizeof s102); mem(&d102, sizeof d102); mem(a102, sizeof a102);
	mix(s102.b0); mix(s102.m2); mix(s102.b3);mix(d102.b0); mix(d102.m2); mix(d102.b3);mix(a102[1].b0); mix(a102[1].m2); mix(a102[1].b3);mix(l.b0); mix(l.m2); mix(l.b3);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.m2); mix(z.b3);
	i = 1; v ^= (l.b3 /= 13LL); mix(calls);
	i = 0; mix(gp102()->b0--); mix(calls);
	i = 1; mix(s102.b0--); mix(calls);
	i = 0; if(gp102()->b0 %= 3U) mix(3); else mix(4); mix(calls);
	i = 1; p->m2 ^= (l.b3 < w); mix(calls);
	i = 1; v ^= (a102[i].b3 ? z.m2 : w); mix(calls);
	i = 0; v ^= (s102.b0++); mix(calls);
	i = 0; mix(l.b3 -= two(3)); mix(calls);
	i = 0; mix(a102[i].m2 &= two(5) + z.m2); mix(calls);
	i = 1; mix(p->m2 = z.b0 + w); mix(calls);
	i = 1; if(a102[i].b0 ^= (z.m2 = w)) mix(3); else mix(4); mix(calls);
	i = 0; z.b3 ^= two(w); mix(calls);
	i = 1; if(s102.b3 |= !l.b3) mix(3); else mix(4); mix(calls);
	i = 0; --gp102()->b3; mix(calls);
	z = l; mix(l.b0); mix(l.m2); mix(l.b3);mix(z.b0); mix(z.m2); mix(z.b3);mix(p->b0); mix(p->m2); mix(p->b3);mem(a102, sizeof a102); mem(&s102, sizeof s102); mix(v);
}
struct S103 { long long b0 : 64; signed char b1 : 8; short b2 : 16; int b3 : 6; unsigned short b4 : 14; int m5; };
static struct S103 s103 = { 525714941, -700697131100614400LL, 8, -1640290842, -32902154124162434LL, 255009924 }, d103 = { .b0 = -1423124746783678859LL, .b1 = 8, .b2 = 0, .b3 = -1069952701 }, a103[2] = { { 525714941, -700697131100614400LL, 8, -1640290842, -32902154124162434LL, 255009924 }, { 4442147176702897730LL, -1624356595, -833391797452597453LL, -6, -2433650730348921710LL, -2090721384 } };
static struct S103 *gp103(void){ calls++; return &a103[1]; }
static void t103(void){
	struct S103 l = { 525714941, -700697131100614400LL, 8, -1640290842, -32902154124162434LL, 255009924 }, *p = &a103[0], z; int i; long long v = 1996924979; int w = 73; unsigned u = 586666819U;
	mix(sizeof(struct S103)); mem(&s103, sizeof s103); mem(&d103, sizeof d103); mem(a103, sizeof a103);
	mix(s103.b0); mix(s103.b1); mix(s103.b2); mix(s103.b3); mix(s103.b4); mix(s103.m5);mix(d103.b0); mix(d103.b1); mix(d103.b2); mix(d103.b3); mix(d103.b4); mix(d103.m5);mix(a103[1].b0); mix(a103[1].b1); mix(a103[1].b2); mix(a103[1].b3); mix(a103[1].b4); mix(a103[1].m5);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.m5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.m5);
	i = 1; if(gp103()->b4--) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (a103[i].b0 = (z.b0 = w)); mix(calls);
	i = 1; v ^= (z.b2 += two(3)); mix(calls);
	i = 0; v ^= (l.b1--); mix(calls);
	i = 1; mix(a103[i].b4 /= 3U); mix(calls);
	i = 1; if(++l.b2) mix(3); else mix(4); mix(calls);
	i = 1; mix(z.b4 = (z.b4 < w)); mix(calls);
	i = 0; v ^= (s103.m5 = v); mix(calls);
	i = 1; if(l.b2 = (U)z.b1 << 2) mix(3); else mix(4); mix(calls);
	i = 0; if(--s103.b1) mix(3); else mix(4); mix(calls);
	i = 1; z.b4 = two(5) + z.b0; mix(calls);
	i = 0; v ^= (l.m5 &= !l.b3); mix(calls);
	i = 0; mix(s103.m5 |= two(w)); mix(calls);
	i = 1; v ^= (l.b2--); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.m5);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.m5);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->m5);mem(a103, sizeof a103); mem(&s103, sizeof s103); mix(v);
}
struct S104 { signed char b0 : 8; unsigned short b1 : 1; int b2 : 32; unsigned short b3 : 16; unsigned short b4 : 9; short b5 : 16; };
static struct S104 s104 = { -1449397714, -5, 2049244510743985850LL, -426249697, -3, -3353134327348790665LL }, d104 = { .b0 = 1670210216, .b1 = -3971336134307564220LL, .b2 = 122562112, .b3 = 3547075989022002113LL, .b4 = 1451134672, .b5 = -4 }, a104[2] = { { -1449397714, -5, 2049244510743985850LL, -426249697, -3, -3353134327348790665LL }, { 3, 5, -1423362573, 3921331513565428479LL, -474192382, -1 } };
static struct S104 *gp104(void){ calls++; return &a104[1]; }
static void t104(void){
	struct S104 l = { -1449397714, -5, 2049244510743985850LL, -426249697, -3, -3353134327348790665LL }, *p = &a104[0], z; int i; long long v = 402088780; int w = -71; unsigned u = 3906217198U;
	mix(sizeof(struct S104)); mem(&s104, sizeof s104); mem(&d104, sizeof d104); mem(a104, sizeof a104);
	mix(s104.b0); mix(s104.b1); mix(s104.b2); mix(s104.b3); mix(s104.b4); mix(s104.b5);mix(d104.b0); mix(d104.b1); mix(d104.b2); mix(d104.b3); mix(d104.b4); mix(d104.b5);mix(a104[1].b0); mix(a104[1].b1); mix(a104[1].b2); mix(a104[1].b3); mix(a104[1].b4); mix(a104[1].b5);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5);
	i = 1; mix(l.b0 %= -5); mix(calls);
	i = 0; v ^= (z.b3 = (l.b1 > -1)); mix(calls);
	i = 0; gp104()->b1 >>= 0; mix(calls);
	i = 0; mix(s104.b3 ? l.b5 : w); mix(calls);
	i = 0; v ^= (l.b0 |= w); mix(calls);
	i = 1; v ^= (z.b5 |= -p->b1); mix(calls);
	i = 0; s104.b2 ^= -p->b5; mix(calls);
	i = 0; if(p->b4 ? p->b4 : w) mix(3); else mix(4); mix(calls);
	i = 1; mix(gp104()->b4 ? l.b3 : w); mix(calls);
	i = 1; mix(z.b5 = (z.b2 < w)); mix(calls);
	i = 0; l.b0 = two(5) + l.b1; mix(calls);
	i = 0; gp104()->b4 %= 7; mix(calls);
	i = 0; if(--p->b3) mix(3); else mix(4); mix(calls);
	i = 1; s104.b0 = two(w); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5);mem(a104, sizeof a104); mem(&s104, sizeof s104); mix(v);
}
struct S105 { short : 9; int b1 : 1; unsigned short b2 : 11; unsigned long long b3 : 17; signed char b4 : 1; unsigned b5 : 32; signed char m6; };
static struct S105 s105 = { 8, -866204786, -976377526, 1067358557, -2110498146, -1508579352 }, d105 = { .b1 = -583405127, .b4 = 2407811575709805862LL, .b5 = -3169697285086258963LL, .m6 = -3576812566977548632LL }, a105[2] = { { 8, -866204786, -976377526, 1067358557, -2110498146, -1508579352 }, { 7, 1516550257, -85502105322726872LL, 1635282971225515044LL, 1899722266, 2814504800941582259LL } };
static struct S105 *gp105(void){ calls++; return &a105[1]; }
static void t105(void){
	struct S105 l = { 8, -866204786, -976377526, 1067358557, -2110498146, -1508579352 }, *p = &a105[0], z; int i; long long v = 422029566; int w = -12; unsigned u = 720684930U;
	mix(sizeof(struct S105)); mem(&s105, sizeof s105); mem(&d105, sizeof d105); mem(a105, sizeof a105);
	mix(s105.b1); mix(s105.b2); mix(s105.b3); mix(s105.b4); mix(s105.b5); mix(s105.m6);mix(d105.b1); mix(d105.b2); mix(d105.b3); mix(d105.b4); mix(d105.b5); mix(d105.m6);mix(a105[1].b1); mix(a105[1].b2); mix(a105[1].b3); mix(a105[1].b4); mix(a105[1].b5); mix(a105[1].m6);mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.m6);
	memset(&z, w, sizeof z); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.m6);
	i = 0; v ^= (z.b2 -= w); mix(calls);
	i = 0; mix(l.m6 = !l.b5); mix(calls);
	i = 0; mix(z.b3 = !z.b1); mix(calls);
	i = 1; if(gp105()->m6 = v) mix(3); else mix(4); mix(calls);
	i = 1; if(++gp105()->b2) mix(3); else mix(4); mix(calls);
	i = 1; mix(a105[i].b5 = w); mix(calls);
	i = 0; v ^= (gp105()->b1++); mix(calls);
	i = 1; v ^= (gp105()->b5 = two(5) + z.b5); mix(calls);
	i = 0; if(s105.b1 = (z.b2 < w)) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (s105.b5 ? z.m6 : w); mix(calls);
	i = 1; mix(a105[i].b5 /= -5); mix(calls);
	i = 1; gp105()->b5 &= !l.b4; mix(calls);
	i = 1; if(z.b4 = (U)z.m6 << 2) mix(3); else mix(4); mix(calls);
	i = 1; if(l.m6 = w) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.m6);mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.m6);mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5); mix(p->m6);mem(a105, sizeof a105); mem(&s105, sizeof s105); mix(v);
}
struct S106 { unsigned : 31; unsigned char b1 : 1; signed char b2 : 8; int b3 : 32; int b4 : 22; };
static struct S106 s106 = { 6, -2926073522296662605LL, -3, -2706782788913145311LL }, d106 = { .b1 = -4556419389291181991LL, .b2 = -8, .b4 = 148117019 }, a106[2] = { { 6, -2926073522296662605LL, -3, -2706782788913145311LL }, { -1945470767, -1308949247137390159LL, 1259640190, -3003263519707693171LL } };
static struct S106 *gp106(void){ calls++; return &a106[1]; }
static void t106(void){
	struct S106 l = { 6, -2926073522296662605LL, -3, -2706782788913145311LL }, *p = &a106[0], z; int i; long long v = 816227419487848932LL; int w = 75; unsigned u = 2181063404U;
	mix(sizeof(struct S106)); mem(&s106, sizeof s106); mem(&d106, sizeof d106); mem(a106, sizeof a106);
	mix(s106.b1); mix(s106.b2); mix(s106.b3); mix(s106.b4);mix(d106.b1); mix(d106.b2); mix(d106.b3); mix(d106.b4);mix(a106[1].b1); mix(a106[1].b2); mix(a106[1].b3); mix(a106[1].b4);mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4);
	memset(&z, w, sizeof z); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4);
	i = 0; mix(gp106()->b4 -= 7); mix(calls);
	i = 0; if(z.b3 = two(w)) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (l.b4 = (U)z.b1 << 2); mix(calls);
	i = 0; v ^= (p->b3 = two(w)); mix(calls);
	i = 0; mix(s106.b2 ? l.b2 : w); mix(calls);
	i = 1; mix(s106.b4 /= 13LL); mix(calls);
	i = 0; v ^= (gp106()->b4 %= 3U); mix(calls);
	i = 0; if(gp106()->b2 -= two(3)) mix(3); else mix(4); mix(calls);
	i = 1; mix(s106.b4 -= two(3)); mix(calls);
	i = 0; if(gp106()->b1 += w) mix(3); else mix(4); mix(calls);
	i = 0; mix(l.b4 ^= two(w)); mix(calls);
	i = 1; s106.b3 = (z.b3 < w); mix(calls);
	i = 0; if(s106.b1 *= 4) mix(3); else mix(4); mix(calls);
	i = 1; z.b1 %= 1; mix(calls);
	z = l; mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4);mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4);mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4);mem(a106, sizeof a106); mem(&s106, sizeof s106); mix(v);
}
struct S107 { short m0; unsigned b1 : 32; unsigned : 8; short b3 : 9; };
static struct S107 s107 = { 4161319761534881402LL, 153596542, -3616686097035925275LL }, d107 = { .b1 = 7602534581391186LL, .b3 = 1910545927 }, a107[2] = { { 4161319761534881402LL, 153596542, -3616686097035925275LL }, { -114958752, -6, -4050652988020044392LL } };
static struct S107 *gp107(void){ calls++; return &a107[1]; }
static void t107(void){
	struct S107 l = { 4161319761534881402LL, 153596542, -3616686097035925275LL }, *p = &a107[0], z; int i; long long v = -1738185453240543433LL; int w = -80; unsigned u = 928865527U;
	mix(sizeof(struct S107)); mem(&s107, sizeof s107); mem(&d107, sizeof d107); mem(a107, sizeof a107);
	mix(s107.m0); mix(s107.b1); mix(s107.b3);mix(d107.m0); mix(d107.b1); mix(d107.b3);mix(a107[1].m0); mix(a107[1].b1); mix(a107[1].b3);mix(l.m0); mix(l.b1); mix(l.b3);
	memset(&z, w, sizeof z); mix(z.m0); mix(z.b1); mix(z.b3);
	i = 1; s107.b1 >>= 3; mix(calls);
	i = 0; mix(s107.b3 = -p->m0); mix(calls);
	i = 1; v ^= (gp107()->b1 = (z.b3 = w)); mix(calls);
	i = 0; a107[i].b1 = ~p->b1; mix(calls);
	i = 0; z.b1 = (z.m0 < w); mix(calls);
	i = 1; v ^= (gp107()->b3 = (U)z.m0 << 2); mix(calls);
	i = 1; mix(gp107()->b3 ? l.m0 : w); mix(calls);
	i = 1; z.m0 = two(5) + p->m0; mix(calls);
	i = 1; mix(a107[i].b3 /= 13LL); mix(calls);
	i = 0; v ^= (gp107()->b3 %= 7); mix(calls);
	i = 0; v ^= (l.b1 = v); mix(calls);
	i = 1; if(a107[i].b3 += w) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (z.b3++); mix(calls);
	i = 1; --z.b3; mix(calls);
	z = l; mix(l.m0); mix(l.b1); mix(l.b3);mix(z.m0); mix(z.b1); mix(z.b3);mix(p->m0); mix(p->b1); mix(p->b3);mem(a107, sizeof a107); mem(&s107, sizeof s107); mix(v);
}
struct S108 { int b0 : 9; unsigned char b1 : 1; long long b2 : 1; unsigned char b3 : 1; unsigned short b4 : 1; short b5 : 1; };
static struct S108 s108 = { 8, -1642710929443918259LL, 9, -3, 1264441361, 7 }, d108 = { .b4 = -3719832650738443528LL, .b5 = 257537154 }, a108[2] = { { 8, -1642710929443918259LL, 9, -3, 1264441361, 7 }, { 6, 7, -9, 0, 957508843, 407879014 } };
static struct S108 *gp108(void){ calls++; return &a108[1]; }
static void t108(void){
	struct S108 l = { 8, -1642710929443918259LL, 9, -3, 1264441361, 7 }, *p = &a108[0], z; int i; long long v = 8; int w = 82; unsigned u = 3550750603U;
	mix(sizeof(struct S108)); mem(&s108, sizeof s108); mem(&d108, sizeof d108); mem(a108, sizeof a108);
	mix(s108.b0); mix(s108.b1); mix(s108.b2); mix(s108.b3); mix(s108.b4); mix(s108.b5);mix(d108.b0); mix(d108.b1); mix(d108.b2); mix(d108.b3); mix(d108.b4); mix(d108.b5);mix(a108[1].b0); mix(a108[1].b1); mix(a108[1].b2); mix(a108[1].b3); mix(a108[1].b4); mix(a108[1].b5);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5);
	i = 0; v ^= (++a108[i].b4); mix(calls);
	i = 1; if(p->b5 = (U)p->b3 << 2) mix(3); else mix(4); mix(calls);
	i = 0; if(gp108()->b1 = (U)l.b5 << 2) mix(3); else mix(4); mix(calls);
	i = 0; mix(--s108.b2); mix(calls);
	i = 0; v ^= (p->b1 ? l.b2 : w); mix(calls);
	i = 1; mix(--gp108()->b5); mix(calls);
	i = 0; v ^= (l.b0 = (l.b5 > -1)); mix(calls);
	i = 0; mix(z.b3 -= two(3)); mix(calls);
	i = 0; mix(s108.b3 >>= 0); mix(calls);
	i = 1; mix(p->b2 ? p->b5 : w); mix(calls);
	i = 1; p->b4 = (z.b2 = w); mix(calls);
	i = 0; if(a108[i].b4 = ~p->b2) mix(3); else mix(4); mix(calls);
	i = 0; mix(++z.b1); mix(calls);
	i = 1; mix(a108[i].b4 |= (l.b4 < w)); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5);mem(a108, sizeof a108); mem(&s108, sizeof s108); mix(v);
}
struct S109 { signed char b0 : 4; unsigned short b1 : 1; unsigned short b2 : 9; unsigned long long b3 : 1; unsigned long long b4 : 1; unsigned b5 : 16; signed char b6 : 1; };
static struct S109 s109 = { 2486688669599976610LL, -1301054728, 9, 1679338573859597239LL, -3796343722931807978LL, 4042716927265083488LL, 7 }, d109 = { .b0 = -996786188, .b2 = -3706242879043881578LL, .b3 = 1760324413, .b4 = 3261767888879878628LL, .b5 = 1069217662, .b6 = -1505825780 }, a109[2] = { { 2486688669599976610LL, -1301054728, 9, 1679338573859597239LL, -3796343722931807978LL, 4042716927265083488LL, 7 }, { 239429139, -3396657327022254022LL, 2047245015927927139LL, 2142142941, -2045991795, -1659962016, 7 } };
static struct S109 *gp109(void){ calls++; return &a109[1]; }
static void t109(void){
	struct S109 l = { 2486688669599976610LL, -1301054728, 9, 1679338573859597239LL, -3796343722931807978LL, 4042716927265083488LL, 7 }, *p = &a109[0], z; int i; long long v = 1; int w = -13; unsigned u = 4006704448U;
	mix(sizeof(struct S109)); mem(&s109, sizeof s109); mem(&d109, sizeof d109); mem(a109, sizeof a109);
	mix(s109.b0); mix(s109.b1); mix(s109.b2); mix(s109.b3); mix(s109.b4); mix(s109.b5); mix(s109.b6);mix(d109.b0); mix(d109.b1); mix(d109.b2); mix(d109.b3); mix(d109.b4); mix(d109.b5); mix(d109.b6);mix(a109[1].b0); mix(a109[1].b1); mix(a109[1].b2); mix(a109[1].b3); mix(a109[1].b4); mix(a109[1].b5); mix(a109[1].b6);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.b6);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.b6);
	i = 1; l.b6 = z.b4 + w; mix(calls);
	i = 0; mix(a109[i].b6 ? p->b4 : w); mix(calls);
	i = 0; v ^= (p->b2 -= two(3)); mix(calls);
	i = 1; gp109()->b2 %= 13LL; mix(calls);
	i = 1; z.b5 *= 8; mix(calls);
	i = 0; if(p->b0 = two(5) + p->b5) mix(3); else mix(4); mix(calls);
	i = 0; if(z.b4 |= p->b5) mix(3); else mix(4); mix(calls);
	i = 0; if(l.b5 /= 3U) mix(3); else mix(4); mix(calls);
	i = 1; --gp109()->b2; mix(calls);
	i = 0; v ^= (a109[i].b0 ? z.b2 : w); mix(calls);
	i = 0; if(p->b1 -= two(3)) mix(3); else mix(4); mix(calls);
	i = 0; l.b3 %= 3; mix(calls);
	i = 0; mix(l.b0 ? l.b3 : w); mix(calls);
	i = 0; mix(l.b1 = u); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.b6);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.b6);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5); mix(p->b6);mem(a109, sizeof a109); mem(&s109, sizeof s109); mix(v);
}
struct S110 { unsigned long long : 48; unsigned char b1 : 1; int b2 : 32; signed char m3; long long b4 : 44; };
static struct S110 s110 = { 4198599198601992440LL, 1023846730, 1533998354, 4079957078226867287LL }, d110 = { .b1 = 168795219232976983LL, .b2 = -9, .b4 = 3828383607368694112LL }, a110[2] = { { 4198599198601992440LL, 1023846730, 1533998354, 4079957078226867287LL }, { -753593400775395841LL, 1578883054895485128LL, -1939949176301917344LL, -269039823 } };
static struct S110 *gp110(void){ calls++; return &a110[1]; }
static void t110(void){
	struct S110 l = { 4198599198601992440LL, 1023846730, 1533998354, 4079957078226867287LL }, *p = &a110[0], z; int i; long long v = -6; int w = -8; unsigned u = 3932098161U;
	mix(sizeof(struct S110)); mem(&s110, sizeof s110); mem(&d110, sizeof d110); mem(a110, sizeof a110);
	mix(s110.b1); mix(s110.b2); mix(s110.m3); mix(s110.b4);mix(d110.b1); mix(d110.b2); mix(d110.m3); mix(d110.b4);mix(a110[1].b1); mix(a110[1].b2); mix(a110[1].m3); mix(a110[1].b4);mix(l.b1); mix(l.b2); mix(l.m3); mix(l.b4);
	memset(&z, w, sizeof z); mix(z.b1); mix(z.b2); mix(z.m3); mix(z.b4);
	i = 1; s110.m3 %= 13LL; mix(calls);
	i = 0; if(s110.b2 = -l.b1) mix(3); else mix(4); mix(calls);
	i = 1; if(p->b4 &= -l.m3) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (a110[i].m3 = (z.b4 = w)); mix(calls);
	i = 0; v ^= (gp110()->b2 ^= -l.b1); mix(calls);
	i = 0; if(gp110()->b4 /= 13LL) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (p->b4 = u); mix(calls);
	i = 1; s110.m3 /= 13LL; mix(calls);
	i = 0; if(z.m3 = w) mix(3); else mix(4); mix(calls);
	i = 0; mix(p->b4 = w); mix(calls);
	i = 1; l.m3 = v; mix(calls);
	i = 0; l.b1 %= 3; mix(calls);
	i = 1; mix(p->b2 ? p->b4 : w); mix(calls);
	i = 1; mix(a110[i].b2 ? l.b2 : w); mix(calls);
	z = l; mix(l.b1); mix(l.b2); mix(l.m3); mix(l.b4);mix(z.b1); mix(z.b2); mix(z.m3); mix(z.b4);mix(p->b1); mix(p->b2); mix(p->m3); mix(p->b4);mem(a110, sizeof a110); mem(&s110, sizeof s110); mix(v);
}
struct S111 { unsigned char b0 : 1; unsigned short b1 : 16; unsigned char b2 : 1; long long m3; };
static struct S111 s111 = { -8, 1739957149128688235LL, -7, 1260388436 }, d111 = { .b0 = -556416854003733567LL, .b1 = 39197609776898526LL, .b2 = 1594040363, .m3 = -8 }, a111[2] = { { -8, 1739957149128688235LL, -7, 1260388436 }, { -1018283394807324057LL, -613159269, 1607658690, 2518597554326534333LL } };
static struct S111 *gp111(void){ calls++; return &a111[1]; }
static void t111(void){
	struct S111 l = { -8, 1739957149128688235LL, -7, 1260388436 }, *p = &a111[0], z; int i; long long v = -2; int w = 26; unsigned u = 3768235506U;
	mix(sizeof(struct S111)); mem(&s111, sizeof s111); mem(&d111, sizeof d111); mem(a111, sizeof a111);
	mix(s111.b0); mix(s111.b1); mix(s111.b2); mix(s111.m3);mix(d111.b0); mix(d111.b1); mix(d111.b2); mix(d111.m3);mix(a111[1].b0); mix(a111[1].b1); mix(a111[1].b2); mix(a111[1].m3);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.m3);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.m3);
	i = 1; if(++p->b1) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (a111[i].b2 = (U)p->b2 << 2); mix(calls);
	i = 0; mix(p->b0 /= 1); mix(calls);
	i = 0; if(p->m3 = w) mix(3); else mix(4); mix(calls);
	i = 1; mix(s111.b2 = two(w)); mix(calls);
	i = 0; v ^= (l.b2 %= 1); mix(calls);
	i = 1; if(z.b0 = (U)l.b0 << 2) mix(3); else mix(4); mix(calls);
	i = 0; mix(p->b2 *= 5); mix(calls);
	i = 0; if(gp111()->b2 = (U)p->b2 << 2) mix(3); else mix(4); mix(calls);
	i = 0; mix(l.b0 = (U)l.b1 << 2); mix(calls);
	i = 1; v ^= (s111.b1--); mix(calls);
	i = 0; if(gp111()->m3 = p->b1) mix(3); else mix(4); mix(calls);
	i = 0; mix(p->b1 |= (l.b1 > -1)); mix(calls);
	i = 0; mix(p->m3 = (l.b2 > -1)); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.m3);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.m3);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->m3);mem(a111, sizeof a111); mem(&s111, sizeof s111); mix(v);
}
struct S200 { int m0; int b1 : 17; };
static struct S200 s200 = { -1467234430, 2647694684703611791LL }, d200 = { .m0 = -549496852 }, a200[2] = { { -1467234430, 2647694684703611791LL }, { -236849453, 1723174376 } };
static struct S200 *gp200(void){ calls++; return &a200[1]; }
static void t200(void){
	struct S200 l = { -1467234430, 2647694684703611791LL }, *p = &a200[0], z; int i; long long v = -9; int w = -6; unsigned u = 1632151663U;
	mix(sizeof(struct S200)); mem(&s200, sizeof s200); mem(&d200, sizeof d200); mem(a200, sizeof a200);
	mix(s200.m0); mix(s200.b1);mix(d200.m0); mix(d200.b1);mix(a200[1].m0); mix(a200[1].b1);mix(l.m0); mix(l.b1);
	memset(&z, w, sizeof z); mix(z.m0); mix(z.b1);
	i = 1; mix(p->m0 &= v); mix(calls);
	i = 1; v ^= (gp200()->m0 &= !z.b1); mix(calls);
	i = 0; v ^= (s200.b1 >>= 3); mix(calls);
	i = 1; if(gp200()->b1 = (U)z.b1 << 2) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (z.b1 &= l.b1 + w); mix(calls);
	i = 1; if(z.b1--) mix(3); else mix(4); mix(calls);
	i = 1; gp200()->m0 = -p->b1; mix(calls);
	i = 1; mix(l.m0 = -z.m0); mix(calls);
	i = 1; s200.m0 = l.m0; mix(calls);
	i = 0; s200.m0 = l.b1; mix(calls);
	i = 1; mix(l.m0 = v); mix(calls);
	i = 0; mix(gp200()->m0 >>= 0); mix(calls);
	i = 1; if(s200.m0 = -z.m0) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (s200.b1 = !p->m0); mix(calls);
	z = l; mix(l.m0); mix(l.b1);mix(z.m0); mix(z.b1);mix(p->m0); mix(p->b1);mem(a200, sizeof a200); mem(&s200, sizeof s200); mix(v);
}
struct S201 { unsigned long long b0 : 64; signed char b1 : 3; unsigned b2 : 32; long long : 0; int b4 : 1; long long m5; };
static struct S201 s201 = { -4032433726643033550LL, -3254971101149154994LL, 9, 2, 4 }, d201 = { .b0 = -1770293792, .b2 = -6, .b4 = -2, .m5 = -9 }, a201[2] = { { -4032433726643033550LL, -3254971101149154994LL, 9, 2, 4 }, { -152887461, 152614531, -735277699491246026LL, 3239228920205749957LL, 348220078 } };
static struct S201 *gp201(void){ calls++; return &a201[1]; }
static void t201(void){
	struct S201 l = { -4032433726643033550LL, -3254971101149154994LL, 9, 2, 4 }, *p = &a201[0], z; int i; long long v = 1638259633; int w = 8; unsigned u = 2496840614U;
	mix(sizeof(struct S201)); mem(&s201, sizeof s201); mem(&d201, sizeof d201); mem(a201, sizeof a201);
	mix(s201.b0); mix(s201.b1); mix(s201.b2); mix(s201.b4); mix(s201.m5);mix(d201.b0); mix(d201.b1); mix(d201.b2); mix(d201.b4); mix(d201.m5);mix(a201[1].b0); mix(a201[1].b1); mix(a201[1].b2); mix(a201[1].b4); mix(a201[1].m5);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b4); mix(l.m5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b4); mix(z.m5);
	i = 1; if(s201.b0 = !l.b4) mix(3); else mix(4); mix(calls);
	i = 0; if(l.b2 = two(5) + z.b2) mix(3); else mix(4); mix(calls);
	i = 1; mix(a201[i].b1++); mix(calls);
	i = 1; if(l.m5 = two(w)) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (a201[i].b0 = w); mix(calls);
	i = 0; if(a201[i].b1 += w) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (z.b4++); mix(calls);
	i = 1; v ^= (a201[i].b2 = (l.b2 > -1)); mix(calls);
	i = 1; if(z.m5 = (z.b4 > -1)) mix(3); else mix(4); mix(calls);
	i = 0; p->b4 *= 8; mix(calls);
	i = 0; p->b0 = u; mix(calls);
	i = 0; if(s201.b0 %= -5) mix(3); else mix(4); mix(calls);
	i = 1; mix(gp201()->b0 %= 3U); mix(calls);
	i = 0; v ^= (z.b1 = (U)l.b4 << 2); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b4); mix(l.m5);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b4); mix(z.m5);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b4); mix(p->m5);mem(a201, sizeof a201); mem(&s201, sizeof s201); mix(v);
}
struct S202 { long long b0 : 24; long long b1 : 53; unsigned b2 : 1; long long b3 : 41; unsigned long long b4 : 23; };
static struct S202 s202 = { -1217506405, 2504802939399301410LL, 2582251728832795434LL, 450280618368232699LL, 4423596314592659270LL }, d202 = { .b1 = -141360774, .b3 = -3268295046124155092LL, .b4 = 1742370770 }, a202[2] = { { -1217506405, 2504802939399301410LL, 2582251728832795434LL, 450280618368232699LL, 4423596314592659270LL }, { 1448226463, 4334993181103919966LL, 1565955821795839045LL, 1621444179, -2029252592 } };
static struct S202 *gp202(void){ calls++; return &a202[1]; }
static void t202(void){
	struct S202 l = { -1217506405, 2504802939399301410LL, 2582251728832795434LL, 450280618368232699LL, 4423596314592659270LL }, *p = &a202[0], z; int i; long long v = -1407493281423642507LL; int w = 95; unsigned u = 1737275403U;
	mix(sizeof(struct S202)); mem(&s202, sizeof s202); mem(&d202, sizeof d202); mem(a202, sizeof a202);
	mix(s202.b0); mix(s202.b1); mix(s202.b2); mix(s202.b3); mix(s202.b4);mix(d202.b0); mix(d202.b1); mix(d202.b2); mix(d202.b3); mix(d202.b4);mix(a202[1].b0); mix(a202[1].b1); mix(a202[1].b2); mix(a202[1].b3); mix(a202[1].b4);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4);
	i = 1; mix(p->b1 = two(5) + p->b0); mix(calls);
	i = 1; v ^= (gp202()->b0 = (U)p->b2 << 2); mix(calls);
	i = 1; a202[i].b1 = u; mix(calls);
	i = 0; mix(s202.b2 /= 3); mix(calls);
	i = 0; if(gp202()->b3 = (l.b4 > -1)) mix(3); else mix(4); mix(calls);
	i = 1; a202[i].b0--; mix(calls);
	i = 1; if(z.b0 |= p->b0 + w) mix(3); else mix(4); mix(calls);
	i = 1; if(a202[i].b0++) mix(3); else mix(4); mix(calls);
	i = 1; if(z.b3 |= -p->b1) mix(3); else mix(4); mix(calls);
	i = 0; if(p->b1 = p->b0) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (p->b1 ? p->b1 : w); mix(calls);
	i = 1; z.b2 %= 3; mix(calls);
	i = 1; v ^= (a202[i].b2 *= 7); mix(calls);
	i = 0; if(s202.b0 = u) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4);mem(a202, sizeof a202); mem(&s202, sizeof s202); mix(v);
}
struct S203 { long long b0 : 1; long long b1 : 1; unsigned short b2 : 1; };
static struct S203 s203 = { 18078356290544780LL, 2, 1 }, d203 = { .b0 = 2 }, a203[2] = { { 18078356290544780LL, 2, 1 }, { -3473737097900715601LL, 3316307303650872427LL, -979630420 } };
static struct S203 *gp203(void){ calls++; return &a203[1]; }
static void t203(void){
	struct S203 l = { 18078356290544780LL, 2, 1 }, *p = &a203[0], z; int i; long long v = 7; int w = 48; unsigned u = 3630853640U;
	mix(sizeof(struct S203)); mem(&s203, sizeof s203); mem(&d203, sizeof d203); mem(a203, sizeof a203);
	mix(s203.b0); mix(s203.b1); mix(s203.b2);mix(d203.b0); mix(d203.b1); mix(d203.b2);mix(a203[1].b0); mix(a203[1].b1); mix(a203[1].b2);mix(l.b0); mix(l.b1); mix(l.b2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2);
	i = 0; v ^= (z.b1 ^= two(5) + z.b2); mix(calls);
	i = 1; v ^= (gp203()->b1 = !p->b1); mix(calls);
	i = 1; p->b2--; mix(calls);
	i = 0; gp203()->b0--; mix(calls);
	i = 1; mix(a203[i].b1 *= 3); mix(calls);
	i = 1; v ^= (p->b0 = -p->b0); mix(calls);
	i = 0; mix(p->b0 -= two(3)); mix(calls);
	i = 0; if(gp203()->b2 |= v) mix(3); else mix(4); mix(calls);
	i = 0; mix(p->b2++); mix(calls);
	i = 0; mix(p->b2 |= (z.b0 = w)); mix(calls);
	i = 0; mix(s203.b2 >>= 0); mix(calls);
	i = 1; mix(p->b2 /= 3); mix(calls);
	i = 0; v ^= (a203[i].b1 /= 1); mix(calls);
	i = 1; mix(gp203()->b1 ^= two(w)); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2);mix(z.b0); mix(z.b1); mix(z.b2);mix(p->b0); mix(p->b1); mix(p->b2);mem(a203, sizeof a203); mem(&s203, sizeof s203); mix(v);
}
struct S204 { unsigned char b0 : 1; signed char m1; signed char b2 : 5; unsigned short b3 : 5; unsigned char b4 : 3; unsigned long long b5 : 1; int b6 : 27; };
static struct S204 s204 = { 3788216173747804258LL, -6, 410270663840430561LL, -656813208022543738LL, -1024452402, -462128655, 1063914305 }, d204 = { .m1 = -114922412, .b5 = -1091178473751644862LL, .b6 = -236474169 }, a204[2] = { { 3788216173747804258LL, -6, 410270663840430561LL, -656813208022543738LL, -1024452402, -462128655, 1063914305 }, { 6, 1096873505694625575LL, 2, 4083074065944059115LL, 9, -2801919517392466741LL, -9 } };
static struct S204 *gp204(void){ calls++; return &a204[1]; }
static void t204(void){
	struct S204 l = { 3788216173747804258LL, -6, 410270663840430561LL, -656813208022543738LL, -1024452402, -462128655, 1063914305 }, *p = &a204[0], z; int i; long long v = 1; int w = -85; unsigned u = 1892233001U;
	mix(sizeof(struct S204)); mem(&s204, sizeof s204); mem(&d204, sizeof d204); mem(a204, sizeof a204);
	mix(s204.b0); mix(s204.m1); mix(s204.b2); mix(s204.b3); mix(s204.b4); mix(s204.b5); mix(s204.b6);mix(d204.b0); mix(d204.m1); mix(d204.b2); mix(d204.b3); mix(d204.b4); mix(d204.b5); mix(d204.b6);mix(a204[1].b0); mix(a204[1].m1); mix(a204[1].b2); mix(a204[1].b3); mix(a204[1].b4); mix(a204[1].b5); mix(a204[1].b6);mix(l.b0); mix(l.m1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.b6);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.m1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.b6);
	i = 0; mix(z.b3 -= w); mix(calls);
	i = 1; --a204[i].b4; mix(calls);
	i = 0; if(p->b3 /= 3U) mix(3); else mix(4); mix(calls);
	i = 0; mix(++z.b4); mix(calls);
	i = 1; v ^= (s204.b4 -= two(3)); mix(calls);
	i = 0; mix(a204[i].b0 >>= 0); mix(calls);
	i = 0; mix(gp204()->m1 ? z.b0 : w); mix(calls);
	i = 1; a204[i].b3--; mix(calls);
	i = 0; v ^= (s204.b2++); mix(calls);
	i = 1; p->b5 = v; mix(calls);
	i = 0; mix(p->m1 ^= l.b5 + w); mix(calls);
	i = 0; mix(l.b5 ? z.b2 : w); mix(calls);
	i = 1; v ^= (p->b3--); mix(calls);
	i = 1; s204.b0 += two(3); mix(calls);
	z = l; mix(l.b0); mix(l.m1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.b6);mix(z.b0); mix(z.m1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.b6);mix(p->b0); mix(p->m1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5); mix(p->b6);mem(a204, sizeof a204); mem(&s204, sizeof s204); mix(v);
}
struct S205 { unsigned b0 : 32; short b1 : 16; signed char b2 : 6; long long b3 : 1; short b4 : 16; int b5 : 1; };
static struct S205 s205 = { 1862780455, -3443878876996917141LL, -135800552007261048LL, -3, 3, -1 }, d205 = { .b0 = 3263053046764043186LL, .b1 = 2, .b2 = 9, .b5 = 5 }, a205[2] = { { 1862780455, -3443878876996917141LL, -135800552007261048LL, -3, 3, -1 }, { -1616068789954640551LL, 2107899744, 2, -1, -1827243567882790259LL, 4058909229522608931LL } };
static struct S205 *gp205(void){ calls++; return &a205[1]; }
static void t205(void){
	struct S205 l = { 1862780455, -3443878876996917141LL, -135800552007261048LL, -3, 3, -1 }, *p = &a205[0], z; int i; long long v = -330759686; int w = 12; unsigned u = 942167541U;
	mix(sizeof(struct S205)); mem(&s205, sizeof s205); mem(&d205, sizeof d205); mem(a205, sizeof a205);
	mix(s205.b0); mix(s205.b1); mix(s205.b2); mix(s205.b3); mix(s205.b4); mix(s205.b5);mix(d205.b0); mix(d205.b1); mix(d205.b2); mix(d205.b3); mix(d205.b4); mix(d205.b5);mix(a205[1].b0); mix(a205[1].b1); mix(a205[1].b2); mix(a205[1].b3); mix(a205[1].b4); mix(a205[1].b5);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5);
	i = 1; ++a205[i].b5; mix(calls);
	i = 1; v ^= (gp205()->b4 *= 5); mix(calls);
	i = 0; v ^= (gp205()->b2 ^= -p->b4); mix(calls);
	i = 1; a205[i].b2 ^= !l.b2; mix(calls);
	i = 0; v ^= (--a205[i].b3); mix(calls);
	i = 0; mix(z.b3 = (U)z.b4 << 2); mix(calls);
	i = 1; mix(--z.b1); mix(calls);
	i = 1; s205.b3 /= 3; mix(calls);
	i = 0; if(l.b3 += w) mix(3); else mix(4); mix(calls);
	i = 1; s205.b2 &= two(5) + z.b4; mix(calls);
	i = 1; a205[i].b4 ^= ~p->b4; mix(calls);
	i = 0; s205.b4++; mix(calls);
	i = 1; mix(a205[i].b0 = -p->b2); mix(calls);
	i = 1; v ^= (gp205()->b1 %= 13LL); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5);mem(a205, sizeof a205); mem(&s205, sizeof s205); mix(v);
}
struct S206 { unsigned char b0 : 1; unsigned b1 : 1; unsigned long long : 31; unsigned short b3 : 1; unsigned b4 : 1; };
static struct S206 s206 = { -4489322032449853885LL, -602984611875136529LL, -7, 595140388 }, d206 = { .b0 = -6, .b1 = 305065318, .b3 = -513500251 }, a206[2] = { { -4489322032449853885LL, -602984611875136529LL, -7, 595140388 }, { 5, 5, -3451740860855076951LL, 6 } };
static struct S206 *gp206(void){ calls++; return &a206[1]; }
static void t206(void){
	struct S206 l = { -4489322032449853885LL, -602984611875136529LL, -7, 595140388 }, *p = &a206[0], z; int i; long long v = 1768844327; int w = 35; unsigned u = 1255657019U;
	mix(sizeof(struct S206)); mem(&s206, sizeof s206); mem(&d206, sizeof d206); mem(a206, sizeof a206);
	mix(s206.b0); mix(s206.b1); mix(s206.b3); mix(s206.b4);mix(d206.b0); mix(d206.b1); mix(d206.b3); mix(d206.b4);mix(a206[1].b0); mix(a206[1].b1); mix(a206[1].b3); mix(a206[1].b4);mix(l.b0); mix(l.b1); mix(l.b3); mix(l.b4);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b3); mix(z.b4);
	i = 1; v ^= (l.b0 &= u); mix(calls);
	i = 0; mix(z.b1 = (z.b0 = w)); mix(calls);
	i = 0; mix(z.b3 |= w); mix(calls);
	i = 0; if(l.b0 = (U)p->b3 << 2) mix(3); else mix(4); mix(calls);
	i = 0; if(z.b1 /= 1) mix(3); else mix(4); mix(calls);
	i = 1; if(gp206()->b1++) mix(3); else mix(4); mix(calls);
	i = 0; s206.b4 -= two(3); mix(calls);
	i = 0; mix(s206.b0 /= 1); mix(calls);
	i = 0; v ^= (++l.b1); mix(calls);
	i = 1; mix(a206[i].b0 ? p->b3 : w); mix(calls);
	i = 0; if(p->b0 -= 7) mix(3); else mix(4); mix(calls);
	i = 0; gp206()->b0 &= (z.b0 < w); mix(calls);
	i = 1; v ^= (--gp206()->b3); mix(calls);
	i = 0; p->b0 += 7; mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b3); mix(l.b4);mix(z.b0); mix(z.b1); mix(z.b3); mix(z.b4);mix(p->b0); mix(p->b1); mix(p->b3); mix(p->b4);mem(a206, sizeof a206); mem(&s206, sizeof s206); mix(v);
}
struct S207 { unsigned b0 : 22; short : 0; short b2 : 13; long long b3 : 60; unsigned char b4 : 4; long long m5; short b6 : 16; };
static struct S207 s207 = { -316986949278649790LL, 1087943851952692815LL, -6672324, 1470107355, -882351430, 3144399058973656297LL }, d207 = { .b0 = 4, .b2 = 523805894812822190LL, .b3 = -3, .b4 = -1691759131, .m5 = -718448587312755191LL, .b6 = 2025966429 }, a207[2] = { { -316986949278649790LL, 1087943851952692815LL, -6672324, 1470107355, -882351430, 3144399058973656297LL }, { -1326891623, 1684233118, -3314144972606763568LL, -190140301, 7, 2 } };
static struct S207 *gp207(void){ calls++; return &a207[1]; }
static void t207(void){
	struct S207 l = { -316986949278649790LL, 1087943851952692815LL, -6672324, 1470107355, -882351430, 3144399058973656297LL }, *p = &a207[0], z; int i; long long v = 3431029157099096818LL; int w = 44; unsigned u = 3283231112U;
	mix(sizeof(struct S207)); mem(&s207, sizeof s207); mem(&d207, sizeof d207); mem(a207, sizeof a207);
	mix(s207.b0); mix(s207.b2); mix(s207.b3); mix(s207.b4); mix(s207.m5); mix(s207.b6);mix(d207.b0); mix(d207.b2); mix(d207.b3); mix(d207.b4); mix(d207.m5); mix(d207.b6);mix(a207[1].b0); mix(a207[1].b2); mix(a207[1].b3); mix(a207[1].b4); mix(a207[1].m5); mix(a207[1].b6);mix(l.b0); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.m5); mix(l.b6);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.m5); mix(z.b6);
	i = 0; mix(z.b2 ^= (p->b2 > -1)); mix(calls);
	i = 0; gp207()->m5 = ~p->b3; mix(calls);
	i = 0; v ^= (a207[i].b6 = (z.m5 < w)); mix(calls);
	i = 1; if(s207.b2 = (p->m5 < w)) mix(3); else mix(4); mix(calls);
	i = 1; if(l.b2 *= 9) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (s207.b0 ^= two(5) + l.b6); mix(calls);
	i = 0; a207[i].b6 /= 7; mix(calls);
	i = 0; if(gp207()->b4 = u) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (z.b2 ? z.b6 : w); mix(calls);
	i = 0; mix(z.b6 += w); mix(calls);
	i = 1; if(gp207()->b0 -= w) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (z.b0 = (U)z.b0 << 2); mix(calls);
	i = 0; mix(++z.b6); mix(calls);
	i = 0; if(gp207()->b2 ? z.b2 : w) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b0); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.m5); mix(l.b6);mix(z.b0); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.m5); mix(z.b6);mix(p->b0); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->m5); mix(p->b6);mem(a207, sizeof a207); mem(&s207, sizeof s207); mix(v);
}
struct S208 { unsigned short : 0; unsigned short b1 : 1; };
static struct S208 s208 = { -920878257484574709LL }, d208 = { .b1 = -7 }, a208[2] = { { -920878257484574709LL }, { 2025450227275939259LL } };
static struct S208 *gp208(void){ calls++; return &a208[1]; }
static void t208(void){
	struct S208 l = { -920878257484574709LL }, *p = &a208[0], z; int i; long long v = -1345076406; int w = -46; unsigned u = 916965776U;
	mix(sizeof(struct S208)); mem(&s208, sizeof s208); mem(&d208, sizeof d208); mem(a208, sizeof a208);
	mix(s208.b1);mix(d208.b1);mix(a208[1].b1);mix(l.b1);
	memset(&z, w, sizeof z); mix(z.b1);
	i = 1; if(l.b1 /= 3) mix(3); else mix(4); mix(calls);
	i = 1; if(l.b1 -= two(3)) mix(3); else mix(4); mix(calls);
	i = 0; mix(z.b1 &= !l.b1); mix(calls);
	i = 0; mix(l.b1++); mix(calls);
	i = 0; a208[i].b1 -= 7; mix(calls);
	i = 1; v ^= (s208.b1 ^= u); mix(calls);
	i = 1; z.b1 += w; mix(calls);
	i = 0; p->b1 = w; mix(calls);
	i = 0; ++a208[i].b1; mix(calls);
	i = 0; mix(p->b1 *= 6); mix(calls);
	i = 0; z.b1 &= w; mix(calls);
	i = 0; if(a208[i].b1 = -l.b1) mix(3); else mix(4); mix(calls);
	i = 0; z.b1 += w; mix(calls);
	i = 1; mix(a208[i].b1 -= 7); mix(calls);
	z = l; mix(l.b1);mix(z.b1);mix(p->b1);mem(a208, sizeof a208); mem(&s208, sizeof s208); mix(v);
}
struct S209 { unsigned short b0 : 16; unsigned b1 : 4; unsigned short b2 : 2; unsigned long long : 37; long long b4 : 1; signed char b5 : 3; };
static struct S209 s209 = { -2102837086350143268LL, -3510481761031678252LL, 76705645067376301LL, 1441244140, 6 }, d209 = { .b0 = 4 }, a209[2] = { { -2102837086350143268LL, -3510481761031678252LL, 76705645067376301LL, 1441244140, 6 }, { -9, 302311850647392097LL, -2, 3721827010790908518LL, -4312685131527041654LL } };
static struct S209 *gp209(void){ calls++; return &a209[1]; }
static void t209(void){
	struct S209 l = { -2102837086350143268LL, -3510481761031678252LL, 76705645067376301LL, 1441244140, 6 }, *p = &a209[0], z; int i; long long v = 4; int w = 36; unsigned u = 1823007673U;
	mix(sizeof(struct S209)); mem(&s209, sizeof s209); mem(&d209, sizeof d209); mem(a209, sizeof a209);
	mix(s209.b0); mix(s209.b1); mix(s209.b2); mix(s209.b4); mix(s209.b5);mix(d209.b0); mix(d209.b1); mix(d209.b2); mix(d209.b4); mix(d209.b5);mix(a209[1].b0); mix(a209[1].b1); mix(a209[1].b2); mix(a209[1].b4); mix(a209[1].b5);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b4); mix(l.b5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b4); mix(z.b5);
	i = 0; if(gp209()->b4 ? z.b4 : w) mix(3); else mix(4); mix(calls);
	i = 0; z.b5--; mix(calls);
	i = 1; mix(gp209()->b2 *= 8); mix(calls);
	i = 0; mix(p->b0 %= 13LL); mix(calls);
	i = 1; v ^= (p->b5 = v); mix(calls);
	i = 0; if(++z.b5) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (gp209()->b1 *= 6); mix(calls);
	i = 0; mix(z.b2 ? l.b4 : w); mix(calls);
	i = 1; if(++l.b5) mix(3); else mix(4); mix(calls);
	i = 1; mix(s209.b4 &= v); mix(calls);
	i = 0; if(gp209()->b1 %= 7) mix(3); else mix(4); mix(calls);
	i = 1; if(z.b2 *= 9) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (--gp209()->b5); mix(calls);
	i = 1; v ^= (l.b0 += 7); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b4); mix(l.b5);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b4); mix(z.b5);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b4); mix(p->b5);mem(a209, sizeof a209); mem(&s209, sizeof s209); mix(v);
}
struct S210 { long long b0 : 64; unsigned long long b1 : 64; unsigned short b2 : 1; int b3 : 2; int b4 : 16; int b5 : 32; short m6; };
static struct S210 s210 = { -941444285654173543LL, -4, -955120431, 1105236915, -4209052749648024437LL, -2, -1638872097 }, d210 = { .b0 = -1243664606, .b1 = -1531456588, .b2 = 2782291155045548456LL, .b3 = -989814515, .b4 = -436759072987104052LL }, a210[2] = { { -941444285654173543LL, -4, -955120431, 1105236915, -4209052749648024437LL, -2, -1638872097 }, { -1129220016, 4596241667475243906LL, 2335723070221759592LL, 7, 0, 315466294, 3088368229154582458LL } };
static struct S210 *gp210(void){ calls++; return &a210[1]; }
static void t210(void){
	struct S210 l = { -941444285654173543LL, -4, -955120431, 1105236915, -4209052749648024437LL, -2, -1638872097 }, *p = &a210[0], z; int i; long long v = -6; int w = -52; unsigned u = 735229423U;
	mix(sizeof(struct S210)); mem(&s210, sizeof s210); mem(&d210, sizeof d210); mem(a210, sizeof a210);
	mix(s210.b0); mix(s210.b1); mix(s210.b2); mix(s210.b3); mix(s210.b4); mix(s210.b5); mix(s210.m6);mix(d210.b0); mix(d210.b1); mix(d210.b2); mix(d210.b3); mix(d210.b4); mix(d210.b5); mix(d210.m6);mix(a210[1].b0); mix(a210[1].b1); mix(a210[1].b2); mix(a210[1].b3); mix(a210[1].b4); mix(a210[1].b5); mix(a210[1].m6);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.m6);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.m6);
	i = 0; gp210()->b2 |= -l.m6; mix(calls);
	i = 0; mix(gp210()->b4--); mix(calls);
	i = 1; if(s210.b1 = (z.b0 = w)) mix(3); else mix(4); mix(calls);
	i = 1; mix(++a210[i].b2); mix(calls);
	i = 0; if(s210.b1 /= -5) mix(3); else mix(4); mix(calls);
	i = 0; if(a210[i].b2 = -z.b5) mix(3); else mix(4); mix(calls);
	i = 1; if(z.b5 |= ~z.m6) mix(3); else mix(4); mix(calls);
	i = 0; s210.b4 /= 3U; mix(calls);
	i = 0; mix(z.b5 = (z.b4 > -1)); mix(calls);
	i = 1; mix(gp210()->b0 &= z.b0 + w); mix(calls);
	i = 0; v ^= (s210.b4 -= two(3)); mix(calls);
	i = 0; a210[i].m6 &= u; mix(calls);
	i = 0; if(s210.b3 /= 7) mix(3); else mix(4); mix(calls);
	i = 1; mix(z.b3 >>= 0); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4); mix(l.b5); mix(l.m6);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4); mix(z.b5); mix(z.m6);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4); mix(p->b5); mix(p->m6);mem(a210, sizeof a210); mem(&s210, sizeof s210); mix(v);
}
struct S211 { unsigned short b0 : 3; unsigned short b1 : 12; int b2 : 32; unsigned char b3 : 8; unsigned short b4 : 8; };
static struct S211 s211 = { -2064737936413219312LL, -4542635658869473450LL, 687039089, -2020353681191595933LL, 2859462716052201635LL }, d211 = { .b0 = -2934782400342352441LL, .b1 = 5, .b2 = -1946427929, .b3 = -1419386276439849806LL, .b4 = 1870919222246007257LL }, a211[2] = { { -2064737936413219312LL, -4542635658869473450LL, 687039089, -2020353681191595933LL, 2859462716052201635LL }, { 1438831123, 3842163378996358395LL, -365185187, 1034255587, 7 } };
static struct S211 *gp211(void){ calls++; return &a211[1]; }
static void t211(void){
	struct S211 l = { -2064737936413219312LL, -4542635658869473450LL, 687039089, -2020353681191595933LL, 2859462716052201635LL }, *p = &a211[0], z; int i; long long v = -687733846999638589LL; int w = 64; unsigned u = 906183546U;
	mix(sizeof(struct S211)); mem(&s211, sizeof s211); mem(&d211, sizeof d211); mem(a211, sizeof a211);
	mix(s211.b0); mix(s211.b1); mix(s211.b2); mix(s211.b3); mix(s211.b4);mix(d211.b0); mix(d211.b1); mix(d211.b2); mix(d211.b3); mix(d211.b4);mix(a211[1].b0); mix(a211[1].b1); mix(a211[1].b2); mix(a211[1].b3); mix(a211[1].b4);mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4);
	i = 1; mix(a211[i].b0 ? l.b0 : w); mix(calls);
	i = 0; mix(p->b2 >>= 3); mix(calls);
	i = 0; mix(p->b4 &= w); mix(calls);
	i = 1; s211.b1 ^= (l.b0 > -1); mix(calls);
	i = 1; mix(p->b4--); mix(calls);
	i = 0; v ^= (--p->b1); mix(calls);
	i = 0; if(gp211()->b2 ^= u) mix(3); else mix(4); mix(calls);
	i = 0; mix(++gp211()->b0); mix(calls);
	i = 1; gp211()->b3 += w; mix(calls);
	i = 1; v ^= (gp211()->b4 = u); mix(calls);
	i = 1; v ^= (a211[i].b2 /= 3U); mix(calls);
	i = 1; l.b2 = two(5) + l.b0; mix(calls);
	i = 1; mix(p->b2 = u); mix(calls);
	i = 0; gp211()->b0 -= two(3); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2); mix(l.b3); mix(l.b4);mix(z.b0); mix(z.b1); mix(z.b2); mix(z.b3); mix(z.b4);mix(p->b0); mix(p->b1); mix(p->b2); mix(p->b3); mix(p->b4);mem(a211, sizeof a211); mem(&s211, sizeof s211); mix(v);
}
struct S300 { short b0 : 12; unsigned long long b1 : 1; unsigned long long b2 : 1; };
static struct S300 s300 = { -5, 2581376845810185264LL, -1671276211023356591LL }, d300 = { .b1 = -1, .b2 = 939841569 }, a300[2] = { { -5, 2581376845810185264LL, -1671276211023356591LL }, { 2674102797020666587LL, 3590124759606647300LL, -2813971191045115325LL } };
static struct S300 *gp300(void){ calls++; return &a300[1]; }
static void t300(void){
	struct S300 l = { -5, 2581376845810185264LL, -1671276211023356591LL }, *p = &a300[0], z; int i; long long v = 6; int w = -44; unsigned u = 2886395106U;
	mix(sizeof(struct S300)); mem(&s300, sizeof s300); mem(&d300, sizeof d300); mem(a300, sizeof a300);
	mix(s300.b0); mix(s300.b1); mix(s300.b2);mix(d300.b0); mix(d300.b1); mix(d300.b2);mix(a300[1].b0); mix(a300[1].b1); mix(a300[1].b2);mix(l.b0); mix(l.b1); mix(l.b2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2);
	i = 0; if(a300[i].b2 = (U)z.b1 << 2) mix(3); else mix(4); mix(calls);
	i = 1; s300.b2 &= -z.b0; mix(calls);
	i = 0; p->b2 *= 6; mix(calls);
	i = 1; mix(a300[i].b1 = l.b2 + w); mix(calls);
	i = 0; v ^= (a300[i].b0 = w); mix(calls);
	i = 0; s300.b2--; mix(calls);
	i = 0; mix(l.b1 ? l.b0 : w); mix(calls);
	i = 1; if(gp300()->b1 = u) mix(3); else mix(4); mix(calls);
	i = 1; a300[i].b1--; mix(calls);
	i = 1; v ^= (s300.b2 ^= -p->b2); mix(calls);
	i = 1; if(s300.b1 = z.b2 + w) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (gp300()->b0 -= w); mix(calls);
	i = 0; s300.b1 *= 9; mix(calls);
	i = 1; if(--s300.b2) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2);mix(z.b0); mix(z.b1); mix(z.b2);mix(p->b0); mix(p->b1); mix(p->b2);mem(a300, sizeof a300); mem(&s300, sizeof s300); mix(v);
}
struct S301 { unsigned b0 : 32; unsigned char b1 : 8; int b2 : 1; };
static struct S301 s301 = { -2733038370365737564LL, 1544982079265795822LL, 3475933436096953355LL }, d301 = { .b2 = 3709680590208025544LL }, a301[2] = { { -2733038370365737564LL, 1544982079265795822LL, 3475933436096953355LL }, { -6, -3, 1443989525 } };
static struct S301 *gp301(void){ calls++; return &a301[1]; }
static void t301(void){
	struct S301 l = { -2733038370365737564LL, 1544982079265795822LL, 3475933436096953355LL }, *p = &a301[0], z; int i; long long v = 1662229911857909906LL; int w = 65; unsigned u = 2660010851U;
	mix(sizeof(struct S301)); mem(&s301, sizeof s301); mem(&d301, sizeof d301); mem(a301, sizeof a301);
	mix(s301.b0); mix(s301.b1); mix(s301.b2);mix(d301.b0); mix(d301.b1); mix(d301.b2);mix(a301[1].b0); mix(a301[1].b1); mix(a301[1].b2);mix(l.b0); mix(l.b1); mix(l.b2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2);
	i = 1; v ^= (a301[i].b2 *= 9); mix(calls);
	i = 0; mix(++gp301()->b1); mix(calls);
	i = 0; mix(gp301()->b0 ? z.b1 : w); mix(calls);
	i = 0; z.b2 /= 3; mix(calls);
	i = 0; v ^= (l.b2 = v); mix(calls);
	i = 1; mix(l.b2 += w); mix(calls);
	i = 0; if(gp301()->b2 = two(5) + z.b0) mix(3); else mix(4); mix(calls);
	i = 1; mix(gp301()->b0 = (p->b1 > -1)); mix(calls);
	i = 1; mix(gp301()->b0 ^= u); mix(calls);
	i = 1; mix(z.b0 = two(5) + z.b1); mix(calls);
	i = 1; if(gp301()->b1 = two(5) + z.b2) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (p->b0 = w); mix(calls);
	i = 1; mix(l.b0 = !z.b2); mix(calls);
	i = 1; if(s301.b1 >>= 2) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2);mix(z.b0); mix(z.b1); mix(z.b2);mix(p->b0); mix(p->b1); mix(p->b2);mem(a301, sizeof a301); mem(&s301, sizeof s301); mix(v);
}
struct S302 { long long b0 : 16; long long b1 : 11; long long b2 : 6; };
static struct S302 s302 = { -16528737, 3145426159641065688LL, 3889309921611955834LL }, d302 = { .b0 = 1301964981, .b1 = -318450083, .b2 = -9 }, a302[2] = { { -16528737, 3145426159641065688LL, 3889309921611955834LL }, { -2371311048551680536LL, -1618575407, -2709213420402555399LL } };
static struct S302 *gp302(void){ calls++; return &a302[1]; }
static void t302(void){
	struct S302 l = { -16528737, 3145426159641065688LL, 3889309921611955834LL }, *p = &a302[0], z; int i; long long v = -4521273341701395671LL; int w = 22; unsigned u = 616406675U;
	mix(sizeof(struct S302)); mem(&s302, sizeof s302); mem(&d302, sizeof d302); mem(a302, sizeof a302);
	mix(s302.b0); mix(s302.b1); mix(s302.b2);mix(d302.b0); mix(d302.b1); mix(d302.b2);mix(a302[1].b0); mix(a302[1].b1); mix(a302[1].b2);mix(l.b0); mix(l.b1); mix(l.b2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b2);
	i = 1; mix(gp302()->b1 += two(3)); mix(calls);
	i = 1; if(l.b0++) mix(3); else mix(4); mix(calls);
	i = 0; gp302()->b0 ^= !z.b0; mix(calls);
	i = 0; mix(gp302()->b2 &= ~p->b0); mix(calls);
	i = 1; v ^= (p->b0 >>= 2); mix(calls);
	i = 0; v ^= (a302[i].b1--); mix(calls);
	i = 1; mix(a302[i].b2--); mix(calls);
	i = 1; v ^= (p->b2++); mix(calls);
	i = 0; if(p->b2 |= two(w)) mix(3); else mix(4); mix(calls);
	i = 1; mix(++gp302()->b0); mix(calls);
	i = 0; if(s302.b1 >>= 1) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (a302[i].b0++); mix(calls);
	i = 1; gp302()->b2 = (z.b2 = w); mix(calls);
	i = 0; if(p->b1 = (z.b0 < w)) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b2);mix(z.b0); mix(z.b1); mix(z.b2);mix(p->b0); mix(p->b1); mix(p->b2);mem(a302, sizeof a302); mem(&s302, sizeof s302); mix(v);
}
struct S303 { int b0 : 9; int b1 : 32; signed char m2; };
static struct S303 s303 = { -2435568969852177061LL, 0, 5 }, d303 = { .b0 = -273927255, .m2 = -1812620939 }, a303[2] = { { -2435568969852177061LL, 0, 5 }, { 9, 2599515179753375383LL, 1 } };
static struct S303 *gp303(void){ calls++; return &a303[1]; }
static void t303(void){
	struct S303 l = { -2435568969852177061LL, 0, 5 }, *p = &a303[0], z; int i; long long v = -1; int w = -80; unsigned u = 2858013192U;
	mix(sizeof(struct S303)); mem(&s303, sizeof s303); mem(&d303, sizeof d303); mem(a303, sizeof a303);
	mix(s303.b0); mix(s303.b1); mix(s303.m2);mix(d303.b0); mix(d303.b1); mix(d303.m2);mix(a303[1].b0); mix(a303[1].b1); mix(a303[1].m2);mix(l.b0); mix(l.b1); mix(l.m2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.m2);
	i = 1; if(gp303()->b0--) mix(3); else mix(4); mix(calls);
	i = 0; if(z.b1 = -z.b1) mix(3); else mix(4); mix(calls);
	i = 1; gp303()->m2 = w; mix(calls);
	i = 0; mix(z.m2 &= ~z.b1); mix(calls);
	i = 0; if(a303[i].b1 ? l.m2 : w) mix(3); else mix(4); mix(calls);
	i = 1; mix(z.m2 ? z.m2 : w); mix(calls);
	i = 0; mix(s303.b1 = (l.b1 < w)); mix(calls);
	i = 0; if(gp303()->m2 = two(5) + z.m2) mix(3); else mix(4); mix(calls);
	i = 1; mix(l.b1 = v); mix(calls);
	i = 0; if(s303.m2 = two(5) + p->m2) mix(3); else mix(4); mix(calls);
	i = 0; p->b1 = ~p->b0; mix(calls);
	i = 0; v ^= (p->b0 >>= 1); mix(calls);
	i = 0; if(gp303()->b0 &= ~l.m2) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (l.b1 >>= 2); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.m2);mix(z.b0); mix(z.b1); mix(z.m2);mix(p->b0); mix(p->b1); mix(p->m2);mem(a303, sizeof a303); mem(&s303, sizeof s303); mix(v);
}
struct S304 { int b0 : 1; signed char b1 : 4; long long m2; short m3; long long m4; int m5; };
static struct S304 s304 = { -1796543146312767063LL, -7, -4140978244181257090LL, -1144979054, -6020624, 1846073918 }, d304 = { .b0 = 1726483540507343957LL, .b1 = 3449997090563935627LL, .m2 = 4335017304343197088LL, .m4 = 1232174595 }, a304[2] = { { -1796543146312767063LL, -7, -4140978244181257090LL, -1144979054, -6020624, 1846073918 }, { -7, -1645038987494971780LL, -114763859, -767591923353421242LL, -4180598105214973572LL, 1104230741 } };
static struct S304 *gp304(void){ calls++; return &a304[1]; }
static void t304(void){
	struct S304 l = { -1796543146312767063LL, -7, -4140978244181257090LL, -1144979054, -6020624, 1846073918 }, *p = &a304[0], z; int i; long long v = -1280405855875290188LL; int w = 17; unsigned u = 3862942055U;
	mix(sizeof(struct S304)); mem(&s304, sizeof s304); mem(&d304, sizeof d304); mem(a304, sizeof a304);
	mix(s304.b0); mix(s304.b1); mix(s304.m2); mix(s304.m3); mix(s304.m4); mix(s304.m5);mix(d304.b0); mix(d304.b1); mix(d304.m2); mix(d304.m3); mix(d304.m4); mix(d304.m5);mix(a304[1].b0); mix(a304[1].b1); mix(a304[1].m2); mix(a304[1].m3); mix(a304[1].m4); mix(a304[1].m5);mix(l.b0); mix(l.b1); mix(l.m2); mix(l.m3); mix(l.m4); mix(l.m5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.m2); mix(z.m3); mix(z.m4); mix(z.m5);
	i = 1; v ^= (s304.m5 = (z.m2 = w)); mix(calls);
	i = 1; mix(p->b1 = (U)p->b0 << 2); mix(calls);
	i = 0; mix(l.b1 >>= 1); mix(calls);
	i = 0; p->b0 &= (z.m4 = w); mix(calls);
	i = 0; v ^= (s304.m3 = v); mix(calls);
	i = 0; v ^= (a304[i].b0 ^= l.m3); mix(calls);
	i = 1; p->m3 = ~p->b1; mix(calls);
	i = 1; v ^= (z.m4 = two(w)); mix(calls);
	i = 0; s304.b1 = (U)l.m4 << 2; mix(calls);
	i = 0; l.m5 = ~z.m3; mix(calls);
	i = 1; l.m5 = !l.b0; mix(calls);
	i = 1; v ^= (gp304()->b1++); mix(calls);
	i = 1; mix(l.m2 >>= 0); mix(calls);
	i = 0; v ^= (gp304()->m3 %= -5); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.m2); mix(l.m3); mix(l.m4); mix(l.m5);mix(z.b0); mix(z.b1); mix(z.m2); mix(z.m3); mix(z.m4); mix(z.m5);mix(p->b0); mix(p->b1); mix(p->m2); mix(p->m3); mix(p->m4); mix(p->m5);mem(a304, sizeof a304); mem(&s304, sizeof s304); mix(v);
}
struct S305 { short b0 : 14; unsigned long long : 45; long long b2 : 1; signed char m3; unsigned char b4 : 1; signed char b5 : 8; };
static struct S305 s305 = { -4580943826344055942LL, 3, -2674840962988260597LL, -810361317, -7 }, d305 = { .b2 = -9 }, a305[2] = { { -4580943826344055942LL, 3, -2674840962988260597LL, -810361317, -7 }, { 0, 1271280618217858000LL, 4011887561401909174LL, -7, -6 } };
static struct S305 *gp305(void){ calls++; return &a305[1]; }
static void t305(void){
	struct S305 l = { -4580943826344055942LL, 3, -2674840962988260597LL, -810361317, -7 }, *p = &a305[0], z; int i; long long v = 1541391764; int w = -74; unsigned u = 3836624786U;
	mix(sizeof(struct S305)); mem(&s305, sizeof s305); mem(&d305, sizeof d305); mem(a305, sizeof a305);
	mix(s305.b0); mix(s305.b2); mix(s305.m3); mix(s305.b4); mix(s305.b5);mix(d305.b0); mix(d305.b2); mix(d305.m3); mix(d305.b4); mix(d305.b5);mix(a305[1].b0); mix(a305[1].b2); mix(a305[1].m3); mix(a305[1].b4); mix(a305[1].b5);mix(l.b0); mix(l.b2); mix(l.m3); mix(l.b4); mix(l.b5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b2); mix(z.m3); mix(z.b4); mix(z.b5);
	i = 1; if(a305[i].b0 += two(3)) mix(3); else mix(4); mix(calls);
	i = 1; v ^= (z.b4 += 7); mix(calls);
	i = 1; if(gp305()->b2 /= 1) mix(3); else mix(4); mix(calls);
	i = 0; mix(l.b2 = (U)z.b4 << 2); mix(calls);
	i = 1; ++l.b2; mix(calls);
	i = 0; v ^= (s305.m3 |= (l.b2 < w)); mix(calls);
	i = 1; v ^= (++s305.b5); mix(calls);
	i = 0; l.b4 &= v; mix(calls);
	i = 0; mix(gp305()->b2++); mix(calls);
	i = 0; if(a305[i].b2 = (U)p->m3 << 2) mix(3); else mix(4); mix(calls);
	i = 0; mix(--a305[i].b2); mix(calls);
	i = 1; if(z.b2 = (U)p->b4 << 2) mix(3); else mix(4); mix(calls);
	i = 1; gp305()->b4 = (U)z.b4 << 2; mix(calls);
	i = 0; s305.b4 ^= (p->m3 < w); mix(calls);
	z = l; mix(l.b0); mix(l.b2); mix(l.m3); mix(l.b4); mix(l.b5);mix(z.b0); mix(z.b2); mix(z.m3); mix(z.b4); mix(z.b5);mix(p->b0); mix(p->b2); mix(p->m3); mix(p->b4); mix(p->b5);mem(a305, sizeof a305); mem(&s305, sizeof s305); mix(v);
}
struct S306 { short b0 : 1; long long m1; unsigned b2 : 1; };
static struct S306 s306 = { -1, -694629451, -2881056151637819737LL }, d306 = { .b0 = 957320184, .m1 = -8 }, a306[2] = { { -1, -694629451, -2881056151637819737LL }, { -8, -1556973741238672421LL, 2996234438223668139LL } };
static struct S306 *gp306(void){ calls++; return &a306[1]; }
static void t306(void){
	struct S306 l = { -1, -694629451, -2881056151637819737LL }, *p = &a306[0], z; int i; long long v = 1421620402; int w = -13; unsigned u = 2370210864U;
	mix(sizeof(struct S306)); mem(&s306, sizeof s306); mem(&d306, sizeof d306); mem(a306, sizeof a306);
	mix(s306.b0); mix(s306.m1); mix(s306.b2);mix(d306.b0); mix(d306.m1); mix(d306.b2);mix(a306[1].b0); mix(a306[1].m1); mix(a306[1].b2);mix(l.b0); mix(l.m1); mix(l.b2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.m1); mix(z.b2);
	i = 0; v ^= (p->m1 = v); mix(calls);
	i = 1; mix(z.m1 = !z.b2); mix(calls);
	i = 0; v ^= (l.m1 ? z.b0 : w); mix(calls);
	i = 1; if(a306[i].m1 = (p->m1 > -1)) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (gp306()->b2--); mix(calls);
	i = 0; if(a306[i].m1 = ~z.b0) mix(3); else mix(4); mix(calls);
	i = 1; gp306()->b2 -= 7; mix(calls);
	i = 1; v ^= (l.m1 = v); mix(calls);
	i = 1; s306.b0 >>= 0; mix(calls);
	i = 0; mix(l.m1 >>= 2); mix(calls);
	i = 0; a306[i].m1 ^= (z.m1 = w); mix(calls);
	i = 0; if(l.b2 += two(3)) mix(3); else mix(4); mix(calls);
	i = 1; if(--a306[i].b2) mix(3); else mix(4); mix(calls);
	i = 0; mix(l.b2++); mix(calls);
	z = l; mix(l.b0); mix(l.m1); mix(l.b2);mix(z.b0); mix(z.m1); mix(z.b2);mix(p->b0); mix(p->m1); mix(p->b2);mem(a306, sizeof a306); mem(&s306, sizeof s306); mix(v);
}
struct S307 { short b0 : 15; signed char m1; short m2; };
static struct S307 s307 = { 638435303, -1904713143277052064LL, -5 }, d307 = { .b0 = 2093870954, .m1 = -6, .m2 = -5 }, a307[2] = { { 638435303, -1904713143277052064LL, -5 }, { 3, 1782257099, -1070322660946304845LL } };
static struct S307 *gp307(void){ calls++; return &a307[1]; }
static void t307(void){
	struct S307 l = { 638435303, -1904713143277052064LL, -5 }, *p = &a307[0], z; int i; long long v = 2; int w = -63; unsigned u = 4208740000U;
	mix(sizeof(struct S307)); mem(&s307, sizeof s307); mem(&d307, sizeof d307); mem(a307, sizeof a307);
	mix(s307.b0); mix(s307.m1); mix(s307.m2);mix(d307.b0); mix(d307.m1); mix(d307.m2);mix(a307[1].b0); mix(a307[1].m1); mix(a307[1].m2);mix(l.b0); mix(l.m1); mix(l.m2);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.m1); mix(z.m2);
	i = 1; v ^= (s307.b0 += two(3)); mix(calls);
	i = 1; v ^= (--s307.b0); mix(calls);
	i = 1; v ^= (s307.m2 ? p->m2 : w); mix(calls);
	i = 1; mix(s307.b0 &= (z.m2 < w)); mix(calls);
	i = 1; mix(p->m1 = v); mix(calls);
	i = 1; l.b0 >>= 2; mix(calls);
	i = 0; if(gp307()->m1 = p->m2 + w) mix(3); else mix(4); mix(calls);
	i = 1; if(gp307()->m1 %= 13LL) mix(3); else mix(4); mix(calls);
	i = 0; if(s307.m1 = w) mix(3); else mix(4); mix(calls);
	i = 1; mix(p->m2 = two(5) + p->m2); mix(calls);
	i = 1; gp307()->m1 = ~l.m1; mix(calls);
	i = 0; v ^= (a307[i].b0 /= 7); mix(calls);
	i = 0; v ^= (l.m1 |= !p->b0); mix(calls);
	i = 1; mix(z.b0 ? p->m1 : w); mix(calls);
	z = l; mix(l.b0); mix(l.m1); mix(l.m2);mix(z.b0); mix(z.m1); mix(z.m2);mix(p->b0); mix(p->m1); mix(p->m2);mem(a307, sizeof a307); mem(&s307, sizeof s307); mix(v);
}
struct S308 { unsigned b0 : 32; unsigned char b1 : 8; unsigned : 0; signed char m3; };
static struct S308 s308 = { 4, -9, 1 }, d308 = { .b0 = -682019658559295009LL }, a308[2] = { { 4, -9, 1 }, { 783551760, 40736794, -463811412136544337LL } };
static struct S308 *gp308(void){ calls++; return &a308[1]; }
static void t308(void){
	struct S308 l = { 4, -9, 1 }, *p = &a308[0], z; int i; long long v = 1676320086; int w = -21; unsigned u = 815661890U;
	mix(sizeof(struct S308)); mem(&s308, sizeof s308); mem(&d308, sizeof d308); mem(a308, sizeof a308);
	mix(s308.b0); mix(s308.b1); mix(s308.m3);mix(d308.b0); mix(d308.b1); mix(d308.m3);mix(a308[1].b0); mix(a308[1].b1); mix(a308[1].m3);mix(l.b0); mix(l.b1); mix(l.m3);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.m3);
	i = 1; l.b0 = v; mix(calls);
	i = 1; if(a308[i].b1 >>= 1) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (l.b1 = (z.b1 < w)); mix(calls);
	i = 1; l.m3 = l.b1 + w; mix(calls);
	i = 1; mix(z.m3 ^= ~p->b1); mix(calls);
	i = 0; mix(l.m3 = -l.b1); mix(calls);
	i = 1; if(p->m3 ? l.b0 : w) mix(3); else mix(4); mix(calls);
	i = 1; if(z.b1 |= z.b1) mix(3); else mix(4); mix(calls);
	i = 1; if(gp308()->m3 = z.b0 + w) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (z.m3 = z.m3); mix(calls);
	i = 0; v ^= (p->b1 &= p->m3); mix(calls);
	i = 0; if(a308[i].b0 &= l.m3 + w) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (a308[i].b1 = (z.b0 < w)); mix(calls);
	i = 1; p->b1 *= 7; mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.m3);mix(z.b0); mix(z.b1); mix(z.m3);mix(p->b0); mix(p->b1); mix(p->m3);mem(a308, sizeof a308); mem(&s308, sizeof s308); mix(v);
}
struct S309 { unsigned char b0 : 8; short b1 : 1; unsigned : 0; long long b3 : 64; signed char b4 : 8; short m5; long long : 0; };
static struct S309 s309 = { 2738181, 2880595293732112505LL, -2493854802396529824LL, -1950818548364725186LL, -1685124089 }, d309 = { .b0 = 4476828346205106942LL, .b1 = 2, .b3 = 711082984122697859LL, .m5 = 2097804134 }, a309[2] = { { 2738181, 2880595293732112505LL, -2493854802396529824LL, -1950818548364725186LL, -1685124089 }, { 1819630290, 3190682546560374802LL, 3186992239104839167LL, 288501905, 0 } };
static struct S309 *gp309(void){ calls++; return &a309[1]; }
static void t309(void){
	struct S309 l = { 2738181, 2880595293732112505LL, -2493854802396529824LL, -1950818548364725186LL, -1685124089 }, *p = &a309[0], z; int i; long long v = 1365869728824754570LL; int w = 42; unsigned u = 696152747U;
	mix(sizeof(struct S309)); mem(&s309, sizeof s309); mem(&d309, sizeof d309); mem(a309, sizeof a309);
	mix(s309.b0); mix(s309.b1); mix(s309.b3); mix(s309.b4); mix(s309.m5);mix(d309.b0); mix(d309.b1); mix(d309.b3); mix(d309.b4); mix(d309.m5);mix(a309[1].b0); mix(a309[1].b1); mix(a309[1].b3); mix(a309[1].b4); mix(a309[1].m5);mix(l.b0); mix(l.b1); mix(l.b3); mix(l.b4); mix(l.m5);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1); mix(z.b3); mix(z.b4); mix(z.m5);
	i = 1; if(gp309()->b4 |= (z.b1 = w)) mix(3); else mix(4); mix(calls);
	i = 0; mix(gp309()->b0 |= (p->b0 < w)); mix(calls);
	i = 1; if(gp309()->b0 >>= 2) mix(3); else mix(4); mix(calls);
	i = 1; s309.b0 ^= z.b4 + w; mix(calls);
	i = 1; mix(a309[i].b1 -= 7); mix(calls);
	i = 0; if(gp309()->b3 ^= -l.m5) mix(3); else mix(4); mix(calls);
	i = 0; mix(l.b3 = (l.b3 < w)); mix(calls);
	i = 0; v ^= (l.b4 -= w); mix(calls);
	i = 1; v ^= (p->b3 = (z.m5 = w)); mix(calls);
	i = 0; gp309()->b3 >>= 1; mix(calls);
	i = 0; if(z.b1 -= two(3)) mix(3); else mix(4); mix(calls);
	i = 0; z.b3 = ~z.b0; mix(calls);
	i = 1; mix(++z.b1); mix(calls);
	i = 1; mix(s309.b0 &= ~z.m5); mix(calls);
	z = l; mix(l.b0); mix(l.b1); mix(l.b3); mix(l.b4); mix(l.m5);mix(z.b0); mix(z.b1); mix(z.b3); mix(z.b4); mix(z.m5);mix(p->b0); mix(p->b1); mix(p->b3); mix(p->b4); mix(p->m5);mem(a309, sizeof a309); mem(&s309, sizeof s309); mix(v);
}
struct S310 { short b0 : 4; long long b1 : 64; };
static struct S310 s310 = { -9, 4 }, d310 = { .b0 = -739532746, .b1 = -2737269805368245218LL }, a310[2] = { { -9, 4 }, { -3, 1311758966 } };
static struct S310 *gp310(void){ calls++; return &a310[1]; }
static void t310(void){
	struct S310 l = { -9, 4 }, *p = &a310[0], z; int i; long long v = 1870698120; int w = 71; unsigned u = 3097911841U;
	mix(sizeof(struct S310)); mem(&s310, sizeof s310); mem(&d310, sizeof d310); mem(a310, sizeof a310);
	mix(s310.b0); mix(s310.b1);mix(d310.b0); mix(d310.b1);mix(a310[1].b0); mix(a310[1].b1);mix(l.b0); mix(l.b1);
	memset(&z, w, sizeof z); mix(z.b0); mix(z.b1);
	i = 1; mix(a310[i].b0 = (l.b1 > -1)); mix(calls);
	i = 0; mix(a310[i].b0 >>= 2); mix(calls);
	i = 0; v ^= (l.b1 %= 3U); mix(calls);
	i = 1; if(z.b1 = z.b1) mix(3); else mix(4); mix(calls);
	i = 0; v ^= (a310[i].b0 += 7); mix(calls);
	i = 0; gp310()->b0 = (U)l.b1 << 2; mix(calls);
	i = 0; a310[i].b1 = (l.b0 < w); mix(calls);
	i = 1; gp310()->b0--; mix(calls);
	i = 1; if(z.b0++) mix(3); else mix(4); mix(calls);
	i = 1; s310.b1 = ~z.b0; mix(calls);
	i = 0; p->b0 >>= 1; mix(calls);
	i = 0; v ^= (a310[i].b1 = l.b0 + w); mix(calls);
	i = 1; if(a310[i].b1 = p->b1 + w) mix(3); else mix(4); mix(calls);
	i = 1; a310[i].b1 |= two(w); mix(calls);
	z = l; mix(l.b0); mix(l.b1);mix(z.b0); mix(z.b1);mix(p->b0); mix(p->b1);mem(a310, sizeof a310); mem(&s310, sizeof s310); mix(v);
}
struct S311 { unsigned long long : 54; unsigned b1 : 4; unsigned short b2 : 16; short m3; unsigned long long b4 : 56; unsigned b5 : 25; long long b6 : 64; };
static struct S311 s311 = { -1554537901, -3, -2697522771481328389LL, 4210901481931195780LL, 12229706, -288766801 }, d311 = { .b2 = 788801519, .m3 = -2815194684001544003LL, .b4 = 2695482494438616002LL, .b5 = -2473967902424870752LL, .b6 = -3 }, a311[2] = { { -1554537901, -3, -2697522771481328389LL, 4210901481931195780LL, 12229706, -288766801 }, { -2238490294772111004LL, -1703555952215889877LL, 4, 541978829, 1839053387, 8 } };
static struct S311 *gp311(void){ calls++; return &a311[1]; }
static void t311(void){
	struct S311 l = { -1554537901, -3, -2697522771481328389LL, 4210901481931195780LL, 12229706, -288766801 }, *p = &a311[0], z; int i; long long v = 1; int w = -18; unsigned u = 2372477468U;
	mix(sizeof(struct S311)); mem(&s311, sizeof s311); mem(&d311, sizeof d311); mem(a311, sizeof a311);
	mix(s311.b1); mix(s311.b2); mix(s311.m3); mix(s311.b4); mix(s311.b5); mix(s311.b6);mix(d311.b1); mix(d311.b2); mix(d311.m3); mix(d311.b4); mix(d311.b5); mix(d311.b6);mix(a311[1].b1); mix(a311[1].b2); mix(a311[1].m3); mix(a311[1].b4); mix(a311[1].b5); mix(a311[1].b6);mix(l.b1); mix(l.b2); mix(l.m3); mix(l.b4); mix(l.b5); mix(l.b6);
	memset(&z, w, sizeof z); mix(z.b1); mix(z.b2); mix(z.m3); mix(z.b4); mix(z.b5); mix(z.b6);
	i = 1; mix(s311.b2 |= w); mix(calls);
	i = 0; mix(p->b2 %= 13LL); mix(calls);
	i = 0; if(a311[i].b5 /= 3U) mix(3); else mix(4); mix(calls);
	i = 1; mix(s311.b5 /= 3U); mix(calls);
	i = 1; ++gp311()->b2; mix(calls);
	i = 0; v ^= (s311.b5--); mix(calls);
	i = 1; if(s311.b2 += 7) mix(3); else mix(4); mix(calls);
	i = 0; p->b6 = (p->b5 < w); mix(calls);
	i = 1; s311.b2 ^= u; mix(calls);
	i = 1; if(++gp311()->b1) mix(3); else mix(4); mix(calls);
	i = 1; a311[i].b1 &= (z.b4 = w); mix(calls);
	i = 1; v ^= (s311.b1 >>= 1); mix(calls);
	i = 1; v ^= (z.b4 = (p->m3 < w)); mix(calls);
	i = 0; if(gp311()->b5++) mix(3); else mix(4); mix(calls);
	z = l; mix(l.b1); mix(l.b2); mix(l.m3); mix(l.b4); mix(l.b5); mix(l.b6);mix(z.b1); mix(z.b2); mix(z.m3); mix(z.b4); mix(z.b5); mix(z.b6);mix(p->b1); mix(p->b2); mix(p->m3); mix(p->b4); mix(p->b5); mix(p->b6);mem(a311, sizeof a311); mem(&s311, sizeof s311); mix(v);
}

static struct { void (*f)(void); int n; U r64, r32; } tab[] = {
	{ t100, 1, 0x8f8da43f376e1fbeULL, 0x8f8da43f376e1fbeULL },
	{ t101, 2, 0x94596b40f07d5bb6ULL, 0xf6edb53347e888c1ULL },
	{ t102, 3, 0x4fa8eb9a80bd325dULL, 0x4fa8eb9a80bd325dULL },
	{ t103, 4, 0x19ebd4161e54ae68ULL, 0xa17625f10c5d96d2ULL },
	{ t104, 5, 0xf9ea1625d7f75854ULL, 0xf9ea1625d7f75854ULL },
	{ t105, 6, 0x1f51eb8f6f7035dbULL, 0x1f51eb8f6f7035dbULL },
	{ t106, 7, 0x69226c0de8bf50c6ULL, 0x69226c0de8bf50c6ULL },
	{ t107, 8, 0xba1676fd683133e2ULL, 0xba1676fd683133e2ULL },
	{ t108, 9, 0xc4ab30886616953fULL, 0xe82eb9b71b581b01ULL },
	{ t109, 10, 0xbb737144ffd2d401ULL, 0xbb737144ffd2d401ULL },
	{ t110, 11, 0x919a102c13844f03ULL, 0xc4ecaea0bf2f245fULL },
	{ t111, 12, 0xf1d1a70a930905bcULL, 0xf1d1a70a930905bcULL },
	{ t200, 1, 0x3039fb55315b3ef5ULL, 0x3039fb55315b3ef5ULL },
	{ t201, 2, 0x17a5459a6c769debULL, 0x804574e7764816cdULL },
	{ t202, 3, 0x1f54632641269d63ULL, 0xc1c30e79cbbe7d72ULL },
	{ t203, 4, 0x82d34ea2a0d5df64ULL, 0x66c507c7b9dc06d5ULL },
	{ t204, 5, 0x17343c9af5f1e1bfULL, 0x17343c9af5f1e1bfULL },
	{ t205, 6, 0xbb7ac7ca5bc6324fULL, 0x7e7ed4e0fde73d8fULL },
	{ t206, 7, 0xfa8aa7aa3c89916cULL, 0xfa8aa7aa3c89916cULL },
	{ t207, 8, 0x636893acda759626ULL, 0xad3fb838d18bf758ULL },
	{ t208, 9, 0x123467c4e14b6341ULL, 0x123467c4e14b6341ULL },
	{ t209, 10, 0x1ad0569455c028f3ULL, 0x1ad0569455c028f3ULL },
	{ t210, 11, 0xd6dd473287295a30ULL, 0x6405a7512145aea2ULL },
	{ t211, 12, 0xe589e2256ae04d91ULL, 0xe589e2256ae04d91ULL },
	{ t300, 1, 0xb3f94749459e02f6ULL, 0xeee4c9e287c83512ULL },
	{ t301, 2, 0xd9db55ff1ff35ec3ULL, 0xd9db55ff1ff35ec3ULL },
	{ t302, 3, 0xc139197b59448fd9ULL, 0xc139197b59448fd9ULL },
	{ t303, 4, 0x3278b98e7438e15aULL, 0x3278b98e7438e15aULL },
	{ t304, 5, 0x1ae0a9315dd2d23cULL, 0x87f8346cb9e36db2ULL },
	{ t305, 6, 0x900f96f58da7174eULL, 0x6bf3f5acef1ae050ULL },
	{ t306, 7, 0x3a4b3882ef19f08dULL, 0xd23a2c079ee8b156ULL },
	{ t307, 8, 0xe02178f7cd4425c1ULL, 0xe02178f7cd4425c1ULL },
	{ t308, 9, 0xe5afbbca531ae444ULL, 0xe5afbbca531ae444ULL },
	{ t309, 10, 0x16819ac02280755fULL, 0x633afb3ace2bce96ULL },
	{ t310, 11, 0xe701513a33fd6961ULL, 0x15bd7e3d6f8d722fULL },
	{ t311, 12, 0x5b4771a8d564a0b1ULL, 0x881e80d776537981ULL },
};

int
main(void)
{
	int i, fails;
	U r;

	fails = 0;
	for(i = 0; i < (int)(sizeof tab/sizeof tab[0]); i++) {
		h = tab[i].n;
		if(i%12 == 0)
			calls = 0;
		tab[i].f();
		r = sizeof(void *) == 8? tab[i].r64: tab[i].r32;
		if(h == r)
			printf("PASS  %d\n", i);
		else {
			printf("FAIL  %d: %llx, want %llx\n", i, h, r);
			fails++;
		}
	}
	printf("bitrand-test: %d failure(s)\n", fails);
	return fails;
}
