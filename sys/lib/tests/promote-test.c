/*
 * promote-test.c -- the integer promotions are VALUE-preserving.
 *
 * C99 6.3.1.1p2: char, unsigned char, short and unsigned short are
 * promoted to int before arithmetic, because int holds every value of
 * each.  kencc's `tab' in cc/sub.c was UNSIGNED-preserving (pre-ANSI):
 * `int >= unsigned char' compared as unsigned int, so -1 >= 0 was TRUE,
 * and `unsigned char - unsigned char' was unsigned int.
 *
 * What it cost: Lua 5.5 could not compile a five-line function.
 * lcode.c's freereg() is `if (reg >= luaY_nvarstack(fs)) fs->freereg--;'
 * with reg == -1 for a constant operand and luaY_nvarstack() returning
 * lu_byte, so freereg wrapped 0 -> 255 and the next luaK_checkstack
 * reported "too many registers (limit is 255)".  NetHack's nhlib.lua
 * died on `if (u.role == "Monk") then return "health food shop"; end'.
 *
 *	pcc -o promote-test promote-test.c && ./promote-test
 *	gcc -o promote-test promote-test.c && ./promote-test	# reference
 *
 * Prints PASS/FAIL per case and exits with the number of failures.
 * Sections 1-3 are the bug; section 4 is controls that must pass on
 * the old compiler too (unsigned stays unsigned where C says so), so a
 * fix that made everything signed is caught.
 */
#include <stdio.h>

typedef unsigned char lu_byte;

static int fails;

static void
check(char *name, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	if(!ok)
		fails++;
}

/* volatile so no compiler can fold the answer at compile time */
static volatile int vneg1 = -1;
static volatile unsigned char vuc0 = 0, vuc1 = 1, vuc2 = 2, vuc255 = 255;
static volatile unsigned short vus1 = 1;
static volatile signed char vsc_1 = -1;
static volatile long vlneg1 = -1;
static volatile unsigned int vui_neg1 = (unsigned int)-1;

/* the Lua shape, transcribed */
typedef struct FuncState { lu_byte nactvar; lu_byte freereg; } FuncState;

static lu_byte
nvarstack(FuncState *fs)
{
	return fs->nactvar;
}

static void
freereg(FuncState *fs, int reg)
{
	if(reg >= nvarstack(fs))
		fs->freereg--;
}

int
main(void)
{
	FuncState fs;
	int x;
	long long ll;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("promote-test: starting\n");

	printf("-- 1: int against a narrow unsigned, compared\n");
	check("1a  -1 >= (uchar)0 is false", !(vneg1 >= vuc0));
	check("1b  -1 < (uchar)1 is true", vneg1 < vuc1);
	check("1c  -1 < (ushort)1 is true", vneg1 < vus1);
	check("1d  (long)-1 < (ushort)1 is true", vlneg1 < vus1);
	check("1e  (schar)-1 != (uchar)255", vsc_1 != vuc255);
	check("1f  (schar)-1 < (uchar)0 is true", vsc_1 < vuc0);

	printf("-- 2: Lua's freereg, transcribed\n");
	fs.nactvar = 0;
	fs.freereg = 1;
	freereg(&fs, 0);	/* a real register: freed */
	freereg(&fs, -1);	/* a constant: must NOT be freed */
	check("2a  freereg(-1) leaves freereg alone", fs.freereg == 0);

	printf("-- 3: narrow arithmetic is int arithmetic\n");
	check("3a  (uchar)1 - (uchar)2 < 0", vuc1 - vuc2 < 0);
	ll = vuc1 - vuc2;
	check("3b  (long long)((uchar)1 - (uchar)2) == -1", ll == -1);
	ll = -vuc1;
	check("3c  (long long)-(uchar)1 == -1", ll == -1);
	ll = ~vuc0;
	check("3d  (long long)~(uchar)0 == -1", ll == -1);
	x = -6;
	x /= vuc2;
	check("3e  int -6 /= (uchar)2 gives -3", x == -3);
	x = -6;
	check("3f  -6 / (uchar)2 == -3", x / vuc2 == -3);
	check("3g  -6 % (uchar)4 == -2", x % (vuc2 + vuc2) == -2);

	printf("-- 4: controls, unsigned where C says unsigned\n");
	check("4a  (uint)-1 > (uchar)0", vui_neg1 > vuc0);
	check("4b  (uchar)255 > (uchar)1", vuc255 > vuc1);
	check("4c  (uchar)255 == 255", vuc255 == 255);
	check("4d  sizeof((uchar)1 + (uchar)1) == sizeof(int)",
		sizeof(vuc1 + vuc1) == sizeof(int));
	/* gcc's -Wsign-compare fires here, and that is the point */
	check("4e  -1 < (uint)0 is false", !(vneg1 < (vui_neg1 + 1u)));

	printf("-- 5: long long holds every unsigned int, so they meet in long long\n");
	{
		volatile long long m7 = -7;
		volatile unsigned int u3 = 3;
		long long y = -7;

		check("5a  -7LL % 3U == -1", m7 % u3 == -1);
		check("5b  -7LL / 3U == -2", m7 / u3 == -2);
		check("5c  -7LL < 3U", m7 < u3);
		y %= u3;
		check("5d  y = -7LL, y %= 3U gives -1", y == -1);
		y = -7;
		y /= 3U;
		check("5e  y = -7LL, y /= 3U gives -2", y == -2);
		check("5f  control: -7LL > 3ULL", m7 > (unsigned long long)u3);
	}

	printf("promote-test: %d failure(s)\n", fails);
	return fails;
}
