#!/bin/bash
# binarch-test.sh [arch ...]: is every program in ARCH/bin and ARCH/bin/ape one for ARCH?
#
# Run it in the root of APExp.  unrar and re2c for 386 were amd64 programs: their mkfiles
# named the program without $O, so the second architecture found it up to date.  An amd64
# kernel runs both, and so no test said a word.  `rl' was an object file.
fail=0 n=0
[ $# = 0 ] && set -- ${objtype:-amd64}
for a; do
	case $a in
	386) m=000001eb;; amd64) m=00008a97;; arm64) m=00008c47;; arm) m=00000647;;
	riscv64) m=00008e17;; *) echo "FAIL  $a: which magic?"; exit 1;;
	esac
	for f in $a/bin/* $a/bin/ape/*; do
		[ -f "$f" ] || continue
		n=$((n+1))
		h=$(od -An -N4 -tx1 "$f" | tr -d ' \n')
		case $h in
		$m|2321*) ;;
		*) echo "FAIL  $f begins with $h"; fail=$((fail+1));;
		esac
	done
done
echo "binarch-test: $n files, $fail failure(s)"
exit $((fail != 0))
