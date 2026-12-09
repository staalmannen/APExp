#!/bin/sh
#
# lzmacrc-xcheck.sh -- build liblzma's real CRC sources with gcc and ask
# them for a published check value.
#
# FROM: every correctly made .xz file was rejected with `Compressed data
# is corrupt' while this tree's own round-tripped.  The field was named
# by `archive-roundtrip' section 5c (the stream-header CRC32 came out
# `00 00 ff ff' where it must be `e6 d6 b4 46') and the mechanism by
# this script: `check/crc32_small.c' fills `lzma_crc32_table' from a
# function that NOTHING CALLS, because the
# `__attribute__((__constructor__))' is commented out in this tree --
# kencc swallows the attribute whole -- while config.h claimed
# HAVE_FUNC_ATTRIBUTE_CONSTRUCTOR, which compiles out the fallback call
# as well.  An all-zero table, and so a CRC that is a function of the
# LENGTH alone.
#
# This is a HOST cross-check and it is sound, because a CRC is a pure
# function of its input: the answer does not depend on the ABI, on
# `long' being 32 bits, or on anything else kencc and gcc disagree
# about.  What it CANNOT see is whether the VM's archive still holds a
# stale `crc32_small.$O' -- see `sys/src/ape/lib/lzma/mkfile'.
#
#   ./lzmacrc-xcheck.sh            build the arm the mkfile selects and check it
#   ./lzmacrc-xcheck.sh --all      check both arms (small and fast)
#   ./lzmacrc-xcheck.sh --control  replay the pre-fix config; MUST fail
#
# Gates: a nonzero exit is a finding.

set -u

here=`dirname "$0"`
here=`cd "$here" && pwd`
root=`cd "$here/../../.." && pwd`

# Root guard.  This has fired on the first run of five instruments in
# this tree, every one of them off by a single level.
if [ ! -f "$root/CLAUDE.md" ] || [ ! -d "$root/sys/src/ape/lib/lzma" ]; then
	echo "lzmacrc-xcheck: root guard: $root is not the APExp root" >&2
	exit 2
fi

mkf="$root/sys/src/ape/lib/lzma/mkfile"
chk="$root/sys/src/external/xz/src/liblzma/check"
drv="$here/lzmacrc-xcheck.c"

for f in "$mkf" "$drv" "$chk/crc32_fast.c"; do
	[ -f "$f" ] || { echo "lzmacrc-xcheck: missing $f" >&2; exit 2; }
done

# ---- the flags are DERIVED from the mkfile, not transcribed ----------
#
# `php-mirror.sh' pays for this rule: a harness that carries its own
# copy of a flag set measures the copy.  Join the continuations, take
# the one assignment, expand $XZSRC by hand (there is exactly one
# variable in there), and GATE if anything is left unexpanded.
derive() {
	sed -e ':a' -e '/\\$/{N;s/\\\n//;ta' -e '}' "$mkf" \
	| sed -n "s/^$1[ 	]*=[ 	]*//p" \
	| head -1 \
	| tr -s ' \t' ' '
}

XZSRC=`sed -n 's/^XZSRC=//p' "$mkf" | head -1`
case "$XZSRC" in
''|*'$'*) echo "lzmacrc-xcheck: cannot read XZSRC from $mkf" >&2; exit 2;;
esac
# The mkfile's path is relative to its own directory.
xzsrc=`cd "$root/sys/src/ape/lib/lzma" && cd "$XZSRC" && pwd`

INCLUDES=`derive INCLUDES`
DEFS=`derive DEFS`
for v in "$INCLUDES" "$DEFS"; do
	case "$v" in
	'') echo "lzmacrc-xcheck: empty INCLUDES/DEFS from $mkf" >&2; exit 2;;
	esac
done
INCLUDES=`printf '%s' "$INCLUDES" | sed "s|\\\$XZSRC|$xzsrc|g"`
case "$INCLUDES$DEFS" in
*'$'*) echo "lzmacrc-xcheck: unexpanded variable in flags: $INCLUDES $DEFS" >&2
       exit 2;;
esac

CFLAGS="-DHAVE_CONFIG_H $DEFS $INCLUDES"

tmp=`mktemp -d`
trap 'rm -rf "$tmp"' 0 1 2 3 15

# ---- which arm does the mkfile actually select? ----------------------
#
# Upstream's `check/Makefile.inc' is an EITHER/OR on COND_SMALL, so
# listing both puts two definitions of `lzma_crc32' in one archive and
# the first member wins.  That is not a thing to measure around; it is
# the finding.
small_listed=no
grep -q '^[ 	]*crc32_small\.\$O' "$mkf" && small_listed=yes
fast_listed=no
grep -q '^[ 	]*crc32_fast\.\$O' "$mkf" && fast_listed=yes

arm=""
if [ "$small_listed" = yes ] && [ "$fast_listed" = yes ]; then
	echo "FAIL: the mkfile lists BOTH crc32_small.\$O and crc32_fast.\$O --"
	echo "      two definitions of lzma_crc32 in one archive, and which one"
	echo "      wins the link is an accident of member order."
	exit 1
elif [ "$small_listed" = yes ]; then
	arm=small
elif [ "$fast_listed" = yes ]; then
	arm=fast
else
	echo "FAIL: the mkfile lists neither crc32_small.\$O nor crc32_fast.\$O"
	exit 1
fi
echo "lzmacrc-xcheck: the mkfile selects the '$arm' arm"

# ---- build one arm and run the driver --------------------------------
#
# $1 = small|fast, $2 = extra flags.  Echoes the driver's output and
# returns its exit status.
run_arm() {
	_a=$1; shift
	_extra=$*
	for _f in crc32_$_a crc64_$_a; do
		gcc -c $CFLAGS $_extra "$chk/$_f.c" -o "$tmp/$_f.o" || return 99
	done
	gcc -o "$tmp/run_$_a" "$drv" "$tmp/crc32_$_a.o" "$tmp/crc64_$_a.o" \
		-I"$xzsrc/api" || return 99
	"$tmp/run_$_a"
}

case "${1:-}" in
--control)
	# ---- the control, and it must FIRE ---------------------------
	#
	# A clean run of the real thing looks identical whether the fix
	# was needed or not, so replay the pre-fix state: the config
	# macro forced back on, over the `_small' sources whose
	# constructor attribute is commented out in this tree.  That is
	# exactly the build the VM was running.
	#
	# MEASURED: 11 failures, i.e. every assertion in the file --
	# including 4b, which was predicted to hold trivially for a
	# constant answer and does not, the seed being folded in.  The
	# number recorded here is the one that ran, not the one that was
	# reasoned about.
	#
	# What makes this a POSITIVE result rather than "it fails": 1a's
	# diagnostic prints `00 00 ff ff', which is the stream-header
	# field `archive-roundtrip' section 5c read out of a file APExp's
	# own xz had just written.  The control reproduces the
	# observation to the byte.
	echo "lzmacrc-xcheck --control: forcing HAVE_FUNC_ATTRIBUTE_CONSTRUCTOR=1"
	echo "                          over the _small sources (the pre-fix build)"
	out="$tmp/control.out"
	run_arm small -DHAVE_FUNC_ATTRIBUTE_CONSTRUCTOR=1 >"$out" 2>&1
	st=$?
	sed 's/^/    /' "$out"
	if [ $st -eq 99 ]; then
		echo "CONTROL INCONCLUSIVE: the pre-fix build did not compile" >&2
		exit 2
	fi
	# Read the DIAGNOSTIC, not just the status: a control that fires
	# for the wrong reason is the fault `cxxlib-host.sh --instantiate'
	# shipped once.  3a and 3b are the zero-table signature by name.
	if [ $st -gt 0 ] \
	   && grep -q '^FAIL: 1a ' "$out" \
	   && grep -q '^FAIL: 3a ' "$out" \
	   && grep -q '^FAIL: 3b ' "$out"; then
		echo "CONTROL FIRED as expected: $st failures, including the"
		echo "  all-zero-table signature (3a/3b) and the stream-header"
		echo "  constant (1a).  The instrument can tell the bug from a fix."
		exit 0
	fi
	echo "CONTROL DID NOT FIRE: status $st, and the zero-table signature" >&2
	echo "  was not reported -- this harness cannot see the bug it was" >&2
	echo "  written for." >&2
	exit 1
	;;
--all)
	rc=0
	for a in small fast; do
		echo "---- $a ----"
		run_arm $a
		st=$?
		[ $st -eq 99 ] && { echo "FAIL: $a did not compile"; st=1; }
		[ $st -ne 0 ] && rc=1
	done
	exit $rc
	;;
'')
	run_arm "$arm"
	st=$?
	[ $st -eq 99 ] && { echo "FAIL: the '$arm' arm did not compile"; exit 1; }
	exit $st
	;;
*)
	echo "usage: $0 [--all | --control]" >&2
	exit 2
	;;
esac
