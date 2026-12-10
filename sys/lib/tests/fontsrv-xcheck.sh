#!/bin/sh
# fontsrv-xcheck.sh: build xshim's REAL xs_xlfd.c with gcc beside
# fontsrv-xcheck.c, against a fake bitmap font tree and a fake fontsrv
# mount, and run it twice -- "on", and "off" (XS_FONTSRV=off) as the
# control.  Both must report 0 failures; see fontsrv-xcheck.c.  A third
# run, "noto", serves the names in sys/lib/fonts/fontsrv.map -- the
# fonts apexp-sh starts fontsrv with -- and asks which X family each
# lands in.
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
[ -f "$root/sys/src/ape/lib/xshim/xs_xlfd.c" ] || { echo "root guard: $root"; exit 99; }
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT

# bitmap fonts: times at 10 and 14, pelm at 13, lucida at 12 -- the last
# two being LATER members of the times and courier alias lists at sizes
# those families lack, which is what Tk run 11 tripped over on 9front
mkdir -p "$t/bit/times" "$t/bit/pelm" "$t/bit/lucida" "$t/srv"
echo "10 8" > "$t/bit/times/latin1.10.font"
echo "14 11" > "$t/bit/times/latin1.14.font"
echo "13 10" > "$t/bit/pelm/unicode.13.font"
echo "12 9" > "$t/bit/lucida/unicode.12.font"
# fontsrv's root lists font names; the size directories are synthesized
for n in DejaVuSerif DejaVuSerif-Bold DejaVuSerif-BoldItalic.ttf Go-Mono; do
	mkdir -p "$t/srv/$n"
done

gcc -Wall -Wextra -o "$t/x" "$here/fontsrv-xcheck.c" "$root/sys/src/ape/lib/xshim/xs_xlfd.c"
st=0
XS_FONTSRV="$t/srv" "$t/x" "$t/bit" on || st=$((st + $?))
XS_FONTSRV=off "$t/x" "$t/bit" off || st=$((st + $?))
# The names apexp-sh actually serves, DERIVED from the map rather than
# transcribed: the first word of every non-comment line.
map="$root/sys/lib/fonts/fontsrv.map"
[ -f "$map" ] || { echo "no $map"; exit 99; }
mkdir -p "$t/noto"
n=0
for f in $(sed 's/#.*//' "$map" | awk 'NF { print $1 }'); do
	mkdir -p "$t/noto/$f"; n=$((n + 1))
done
[ "$n" -gt 0 ] || { echo "map names nothing"; exit 99; }
XS_FONTSRV="$t/noto" "$t/x" "$t/bit" noto || st=$((st + $?))
echo "fontsrv-xcheck.sh: total failures $st"
exit $st
