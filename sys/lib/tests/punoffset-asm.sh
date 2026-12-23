#!/bin/sh
#
# punoffset-asm.sh -- does a store survive when only PART of it is read
# back through a cast pointer, in all ten compilers?
#
#	sh hostkencc/hostkencc.sh && sh punoffset-asm.sh
#	sh punoffset-asm.sh /path/to/other/bin
#
# punoffset-test.c asks this by running, so only of the machine it runs
# on.  This asks the assembly of every compiler, on the build host.
#
# WHERE IT CAME FROM.  mkvar() in [1-9kqv]c/reg.c keys a variable on its
# offset, so x and the upper half of x were two variables, the store to
# x had no reader and was removed.  6c was fixed first (clisp's consp());
# the other nine still did it: a function returning the upper half of
# g()'s result returned whatever the stack held.  7c had a second one in
# peep.c, storeprop(), which passed a register on past the store that had
# changed the variable.
#
# The rule: writepart() must LOAD x again after the half store, and
# readpart() must store g()'s result before it reads the half.

cd "$(dirname "$0")" || exit 99
BIN=$(cd "${1:-hostkencc/out/bin}" && pwd) || exit 99
T=$(mktemp -d) || exit 99
trap 'rm -rf "$T"' 0
cd "$T" || exit 99	# 1c and 2c leave an object behind, -S or not
cat >"$T/pun.c" <<'X'
typedef unsigned short u16;
typedef unsigned long u32;
u32 g(void);
int readpart(void) { u32 x; x = g(); return *((u16*)&x + 1); }
X
cat >"$T/pun2.c" <<'X'
typedef unsigned short u16;
typedef unsigned long u32;
u32 g(void);
u32 writepart(void) { u32 x; x = g(); *((u16*)&x + 1) = 0x1eef; return x; }
X
fail=0
say() {
	if [ "$2" -gt 0 ]; then echo "PASS  $1"
	else echo "FAIL  $1"; fail=$((fail+1)); fi
}
for c in 1c 2c 5c 6c 7c 8c 9c kc qc vc; do
	[ -x "$BIN/$c" ] || { echo "FAIL  $c: not built"; fail=$((fail+1)); continue; }
	PATH=$BIN:$PATH "$BIN/$c" -S "$T/pun.c" >"$T/r" 2>&1
	PATH=$BIN:$PATH "$BIN/$c" -S "$T/pun2.c" >"$T/w" 2>&1
	say "$c: whole x stored before half of it is read" \
		"$(grep -c ',x[+]*-4(SP)$' "$T/r")"
	say "$c: x loaded again after half of it is written" \
		"$(sed '1,/,x[+]*-2(SP)$/d' "$T/w" | grep -c 'x[+]*-4(SP),')"
done
echo "$fail failure(s)"
exit $fail
