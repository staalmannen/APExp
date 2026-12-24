#!/bin/sh
# ocaml-mirror.sh -- compile ocaml's byterun on the build host, and GATE.
#
# WHAT THIS IS FOR.  `sys/src/ape/cmd/ocaml' has never completed a build,
# and every round of it costs a VM rebuild to learn about one compile
# error.  byterun is the C runtime -- 48 translation units that reach
# `caml/*.h', the plan9 overlay's `m.h'/`s.h', and a short list of libc
# headers -- so gcc can compile it here and answer the compile-time
# questions in one command.  It replaced the round that found
# `HAS_STDINT_H', which is the reason the file exists; see below.
#
# WHAT IT IS SOUND FOR, AND WHAT IT IS NOT.  The host is LP64 and kencc
# is LLP64, so this is the same bargain `hostkencc/' strikes everywhere:
# sound for whether a file COMPILES, for diagnostics, and for A/B of two
# builds of one source -- VOID for anything keyed on `long' being 4
# bytes, and void at run time.  ocaml's own `m.h' answers the width
# questions for the target, so a host run says nothing about whether
# those answers are right; it says whether the sources are consistent
# with them.
#
# WHY ONLY byterun.  `otherlibs/unix' and `otherlibs/str' are in the same
# link, and they are deliberately NOT built here.  Those stubs are socket,
# termios, directory and signal glue written against APE's headers, so a
# gcc compile of them measures GLIBC -- which is `cxxapp-host.sh's own
# stated limit biting, and it is cheaper to write that down than to find
# it again.  The OCaml half of the build (everything `ocamlrun' compiles)
# cannot be mirrored at all: it needs the runtime this script checks.
#
# THE TWO GENERATED HEADERS ARE MADE HERE AND NOT COPIED.  `caml/version.h'
# comes from an rc script and there is no rc on the build host, so the
# five defines are computed from `VERSION' with sed/awk exactly as
# `make-version-header.rc' does -- including the awk, which is there so
# that a minor of `08' or `09' is not written into C as an invalid octal
# constant.  `caml/jumptbl.h' is upstream's own sed from
# `byterun/Makefile:167', derived from `cmd/ocaml/mkfile' rather than
# transcribed, so a change to that rule is a gate failure here.
#
# WHAT IT FOUND, WHICH IS THE WHOLE CASE FOR IT.  The first run answered
# `compiled 1, errors 48' and 48 of the 48 were `conflicting types for
# int64_t'.  That reads exactly like the LP64/LLP64 artifact this file
# warns about -- and it is not.  `caml/config.h:75' is
# `#ifndef HAS_STDINT_H / typedef ARCH_INT64_TYPE int64_t;', with
# upstream's comment saying "Not a C99 compiler, typically MSVC", and the
# plan9 overlay's `s.h' never answered `HAS_STDINT_H' although APE has a
# conforming `<stdint.h>'.  So ocaml was typedef'ing the C99 types itself.
# On APExp both spellings are `long long', so the VM build was not known
# to break; on the host glibc's is `long' and the two differ, which is why
# the host is where a wrong answer shows.  One line in `s.h' took this
# from 1 of 48 to 48 of 48.  *The errors that look most like the
# instrument's own limit are the ones to read before dismissing.*
#
# USAGE
#   ./ocaml-mirror.sh              compile byterun, report, gate
#   ./ocaml-mirror.sh --flags      print the compile line and exit
#   ./ocaml-mirror.sh --control    replay the pre-fix `s.h' answer; MUST FAIL

set -u

self=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$self/../../../.." && pwd)

# root guard.  This directory is four levels below the root, not three:
# that has now fired on the first run of four separate scripts here.
if [ ! -f "$ROOT/CLAUDE.md" ] || [ ! -d "$ROOT/sys/src/external/ocaml" ]; then
	echo "ocaml-mirror: ROOT=$ROOT is not the APExp tree" >&2
	exit 2
fi

OCSRC="$ROOT/sys/src/external/ocaml/ocaml-4.06.1"
OCPLAN9="$ROOT/sys/src/external/ocaml/plan9"
MKFILE="$ROOT/sys/src/ape/cmd/ocaml/mkfile.runtime"

for d in "$OCSRC/byterun" "$OCPLAN9/byterun/caml" "$MKFILE"; do
	[ -e "$d" ] || { echo "ocaml-mirror: missing $d" >&2; exit 2; }
done

TMP=${TMPDIR:-/tmp}/ocaml-mirror.$$
trap 'rm -rf "$TMP"' EXIT INT TERM
mkdir -p "$TMP/byterun/caml"

# ---- the generated headers ------------------------------------------------

# caml/jumptbl.h, by the mkfile's own sed rather than a transcription.
jsed=$(sed -n "/^byterun\/caml\/jumptbl.h:/,/^\$/p" "$MKFILE" | sed -n 's/^	sed \(.*\) \$prereq.*/\1/p')
if [ -z "$jsed" ]; then
	echo "ocaml-mirror: GATE -- cannot find the jumptbl.h sed in $MKFILE" >&2
	exit 2
fi
eval "sed $jsed \"\$OCSRC/byterun/caml/instruct.h\"" > "$TMP/byterun/caml/jumptbl.h"
nlbl=$(grep -c 'lbl_' "$TMP/byterun/caml/jumptbl.h" || true)
# The three bogus labels an earlier version of that rule produced.  A
# compile-only check cannot see them -- they are valid C -- so they are
# asserted by name.
if grep -q 'lbl_FIRST_UNIMPLEMENTED_OP\|lbl_CAML_INTERNALS\|lbl_CAML_INSTRUCT_H' \
   "$TMP/byterun/caml/jumptbl.h"; then
	echo "ocaml-mirror: GATE -- jumptbl.h carries a non-opcode label" >&2
	grep -o 'lbl_FIRST_UNIMPLEMENTED_OP\|lbl_CAML_[A-Z_]*' "$TMP/byterun/caml/jumptbl.h" >&2
	exit 1
fi
[ "$nlbl" -gt 20 ] || { echo "ocaml-mirror: GATE -- jumptbl.h has $nlbl labels" >&2; exit 1; }

# caml/version.h, computed as make-version-header.rc does.
version=$(sed -e 1q "$OCSRC/VERSION" | tr -d '\r')
major=$(echo "$version"   | sed -n -e '1s/^\([0-9]*\)\..*/\1/p')
minor=$(echo "$version"   | sed -n -e '1s/^[0-9]*\.\([0-9]*\).*/\1/p')
patchlvl=$(echo "$version"| sed -n -e '1s/^[0-9]*\.[0-9]*\.\([0-9]*\).*/\1/p')
suffix=$(echo "$version"  | sed -n -e '1s/^[^+]*+\(.*\)/\1/p')
[ -n "$major" ] && [ -n "$minor" ] || { echo "ocaml-mirror: GATE -- VERSION '$version' did not parse" >&2; exit 2; }
[ -n "$patchlvl" ] || patchlvl=0
{
	echo "#define OCAML_VERSION_MAJOR $major"
	# awk, not echo: a minor of 08 or 09 is not a valid octal constant.
	awk "BEGIN{printf(\"#define OCAML_VERSION_MINOR %d\n\", $minor)}"
	echo "#define OCAML_VERSION_PATCHLEVEL $patchlvl"
	if [ -z "$suffix" ]; then echo "#undef OCAML_VERSION_ADDITIONAL"
	else echo "#define OCAML_VERSION_ADDITIONAL \"$suffix\""; fi
	awk "BEGIN{printf(\"#define OCAML_VERSION %d%02d%02d\n\", $major, $minor, $patchlvl)}"
	echo "#define OCAML_VERSION_STRING \"$version\""
} > "$TMP/byterun/caml/version.h"

# ---- the compile line, DERIVED from RUNCFLAGS ------------------------------
#
# Only the -D set is taken from the mkfile; the -I paths are this script's,
# since $OCBLD is the VM's build directory and the generated headers are in
# $TMP here.  `-Bc' is pcc's and is dropped.
DEFS=$(sed -n 's/^RUNCFLAGS=.*/&/p' "$MKFILE" | tr ' ' '\n' | sed -n 's/^\(-D[A-Za-z_0-9=]*\)$/\1/p' | tr '\n' ' ')
case "$DEFS" in
	*RUNCFLAGS*|'') echo "ocaml-mirror: GATE -- RUNCFLAGS did not expand: '$DEFS'" >&2; exit 2;;
esac
# _PLAN9_SOURCE and friends select APE's own header arms and mean nothing
# to glibc; CAML_NAME_SPACE is ocaml's and is the one that matters.
DEFS="-DCAML_NAME_SPACE"

INCS="-I$TMP/byterun -I$TMP/byterun/caml -I$OCSRC/byterun -I$OCSRC/byterun/caml -I$OCPLAN9/byterun/amd64 -I$OCPLAN9/byterun/caml"

if [ "${1:-}" = "--flags" ]; then
	echo "gcc -fsyntax-only $INCS $DEFS <file>.c"
	exit 0
fi

# ---- --control: replay the pre-fix s.h answer -----------------------------
#
# The fix is one `#define' in a tracked file, so HEAD cannot show the
# finding; the control removes it in a staged copy.  It must FAIL.
if [ "${1:-}" = "--control" ]; then
	# `caml/config.h:23' is `#include "s.h"' -- a PLAIN include, so it
	# resolves against config.h's own directory and then the -I list, where
	# the overlay's caml/ sits.  The staged copy therefore goes at the ROOT
	# of its -I directory and not under caml/.  The first version put it at
	# `ctl/caml/s.h', where nothing looks, and the control reported "did not
	# fire" -- an instrument fault that reads exactly like the finding being
	# absent.
	mkdir -p "$TMP/ctl"
	cp "$OCPLAN9/byterun/caml/s.h" "$TMP/ctl/s.h"
	grep -v '^#define HAS_STDINT_H$' "$TMP/ctl/s.h" > "$TMP/ctl/s.h.new"
	if cmp -s "$TMP/ctl/s.h" "$TMP/ctl/s.h.new"; then
		echo "CONTROL INCONCLUSIVE: s.h does not define HAS_STDINT_H, so"
		echo "removing it changes nothing.  Either the fix was reverted or"
		echo "this control has expired."
		exit 1
	fi
	mv "$TMP/ctl/s.h.new" "$TMP/ctl/s.h"
	cfail=0
	for f in "$OCSRC/byterun"/*.c; do
		case $(basename "$f") in main.c|win32.c) continue;; esac
		gcc -fsyntax-only -I"$TMP/ctl" $INCS $DEFS "$f" >/dev/null 2>"$TMP/ctl.err" || {
			cfail=$((cfail+1))
			grep -q "conflicting types for 'int64_t'" "$TMP/ctl.err" || {
				echo "CONTROL: $(basename "$f") failed for some OTHER reason:" >&2
				sed -n '1,3p' "$TMP/ctl.err" >&2
				exit 1
			}
		}
	done
	if [ "$cfail" -eq 0 ]; then
		echo "CONTROL DID NOT FIRE: byterun compiles with HAS_STDINT_H removed."
		exit 1
	fi
	echo "CONTROL FIRED: $cfail files, every one on conflicting types for 'int64_t'"
	exit 0
fi

# ---- the run ---------------------------------------------------------------

ok=0; bad=0; skipped=''
: > "$TMP/err"
for f in "$OCSRC/byterun"/*.c; do
	b=$(basename "$f")
	case $b in
		# main.c comes from the plan9 overlay, not upstream -- the mkfile
		# has its own rule for it -- and win32.c is not in BYTEOBJS.
		main.c|win32.c) skipped="$skipped $b"; continue;;
	esac
	if gcc -fsyntax-only $INCS $DEFS "$f" 2>>"$TMP/err"; then
		ok=$((ok+1))
	else
		bad=$((bad+1))
		echo "FAIL $b"
		sed -n "/$b:/{p;q;}" "$TMP/err" | sed 's/^/     /'
	fi
done

nwarn=$(grep -c 'warning:' "$TMP/err" 2>/dev/null || true)
echo "byterun: compiled $ok, errors $bad (skipped:$skipped; $nwarn warnings)"
[ "$bad" -eq 0 ] || exit 1
exit 0
