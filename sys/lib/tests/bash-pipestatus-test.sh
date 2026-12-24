# PIPESTATUS, `set -o pipefail' and what a pipeline waits for.
#
#	bash bash-pipestatus-test.sh	(exit status: the number of failures)
#
# bash without JOB_CONTROL -- there is no foreground process group here --
# knew nothing of pipelines: PIPESTATUS had one element, which was the exit
# status of some earlier builtin, pipefail did nothing without saying so, and
# `sleep 5 | true' came back at once. nojobs.c keeps the pipeline now.
# Correct on any bash.
fail=0
is() {
	if [ "$2" = "$3" ]; then echo "PASS $1"
	else echo "FAIL $1: got '$2', wanted '$3'"; fail=$((fail+1)); fi
}
true | false;			is "two processes" "$? ${PIPESTATUS[*]}" "1 0 1"
true | false;			x="${PIPESTATUS[*]}"; is "two" "$x" "0 1"
(exit 7) | true | (exit 3);	x="$? ${PIPESTATUS[*]}"; is "three" "$x" "3 7 0 3"
(exit 4);			x="$? ${PIPESTATUS[*]}"; is "one subshell" "$x" "4 4"
/bin/cat /no/such/file 2>/dev/null; x="$? ${PIPESTATUS[*]}"; is "one program" "$x" "1 1"
false;				x="$? ${PIPESTATUS[*]}"; is "one builtin" "$x" "1 1"
! false | true;			x="$? ${PIPESTATUS[*]}"; is "inverted" "$x" "1 1 0"
{ (exit 2) | (exit 5); } | cat;	x="$? ${PIPESTATUS[*]}"; is "nested" "$x" "0 5 0"
y=$( (exit 6) | true; echo ${PIPESTATUS[*]}); is "in a substitution" "$y" "6 0"
(exit 9) | cat $(true | false); x="${PIPESTATUS[*]}"; is "around a substitution" "$x" "9 0"
set -o pipefail
(exit 7) | true | (exit 3) | true;	is "pipefail, the last failure" $? 3
true | true;			is "pipefail, none" $? 0
(set -e; false | true; echo no);	is "pipefail and set -e" $? 1
set +o pipefail
SECONDS=0; sleep 2 | true;	is "waits for the first command" $((SECONDS >= 1)) 1
shopt -s lastpipe
echo a b | read v;		x="${PIPESTATUS[*]} [$v]"; is "lastpipe" "$x" "0 0 [a b]"
(exit 5) | { true | false; true; }; x="$? ${PIPESTATUS[*]}"; is "lastpipe, a pipeline inside" "$x" "0 5 0"
set -o pipefail
(exit 5) | read v;		is "lastpipe and pipefail" $? 1
(exit 5) | true;		is "lastpipe and pipefail 2" $? 5
set +o pipefail
i=0; while [ $i -lt 100 ]; do true | (exit 3) | true; [ "${PIPESTATUS[*]}" = "0 3 0" ] || break; i=$((i+1)); done
is "a hundred" $i 100
(exit 3) & wait $!;		is "wait for a background pid" $? 3
echo "failures: $fail"
exit $fail
