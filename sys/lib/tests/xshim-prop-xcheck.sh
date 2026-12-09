#!/bin/sh
# Host check of xshim's properties and selections; see xshim-prop-xcheck.c.
# APE headers include each other by absolute /sys paths, so this binds the
# repository's sys over /sys in a private mount namespace (needs root).
if [ "$XS_INNS" != 1 ]; then
	XS_INNS=1 exec unshare -m sh "$0" "$@"
fi
R=$(cd "$(dirname "$0")/../../.." && pwd)
test -d "$R/sys/src/ape/lib/xshim" || { echo "root guard: $R is not the tree" >&2; exit 2; }
mount --bind "$R/sys" /sys || exit 1
X=/sys/src/ape/lib/xshim
O=${TMPDIR:-/tmp}/xshim-prop-xcheck.$$
gcc -w -D_POSIX_SOURCE -D_PLAN9_SOURCE -o $O -I$X -I/sys/src/ape/lib/ap/include \
	-I/sys/include/ape -I$R/amd64/include/ape \
	/sys/lib/tests/xshim-prop-xcheck.c $X/xs_prop.c $X/xs_sel.c $X/xs_win.c || exit 1
$O; st=$?
rm -f $O
exit $st
