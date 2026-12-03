#!/bin/sh
# xtlayout-xcheck.sh -- compile xtlayout-xcheck.c with the host-built kencc
# (hostkencc/hostkencc.sh builds it) against the installed X11 headers.
# Gates: exit 1 if XrmResource and XtResource disagree under kencc's LLP64.
# --control also compiles against a copy of IntrinsicP.h with the fields put
# back to upstream's `long`, which MUST fail -- a check that passes both ways
# is not compiling what it claims (it did once: the include order put the real
# header first and the control passed).
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
test -f "$ROOT/sys/include/ape/X11/IntrinsicP.h" || { echo "root guard: $ROOT is not the APExp root"; exit 2; }
K="$HERE/hostkencc/out/bin/6c"
test -x "$K" || { echo "no host kencc; run hostkencc/hostkencc.sh first"; exit 2; }
PATH="$HERE/hostkencc/out/bin:$PATH"; export PATH
export objtype=amd64
CC="$K -J -p -Fw -D_POSIX_SOURCE -D_PLAN9_SOURCE"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
# stddef_arch.h includes "/sys/include/ape/stddef.h" by absolute path, which
# exists only on Plan 9: shadow it, as clisp-mirror.sh does
mkdir -p "$T/shadow"
sed 's#"/sys/include/ape/#"#' "$ROOT/amd64/include/ape/stddef_arch.h" > "$T/shadow/stddef_arch.h"
INC="-I$T/shadow -I$ROOT/amd64/include/ape -I$ROOT/sys/include/ape"
st=0
if $CC $INC -o "$T/x.6" "$HERE/xtlayout-xcheck.c"; then
	echo "PASS: XrmResource overlays XtResource"
else
	echo "FAIL: XrmResource does not overlay XtResource"; st=1
fi
if [ "$1" = --control ]; then
	mkdir -p "$T/old/X11"
	sed 's/^    intptr_t\txrm_/    long\txrm_/' "$ROOT/sys/include/ape/X11/IntrinsicP.h" > "$T/old/X11/IntrinsicP.h"
	grep -q '^    long	xrm_name' "$T/old/X11/IntrinsicP.h" || { echo "CONTROL: sed matched nothing"; exit 2; }
	n=$($CC -I"$T/old" $INC -o "$T/y.6" "$HERE/xtlayout-xcheck.c" 2>&1 | grep -c 'positive constant')
	if [ "$n" -gt 0 ]; then echo "CONTROL fired: $n checks fail with long fields"
	else echo "CONTROL did NOT fire"; st=1; fi
fi
exit $st
