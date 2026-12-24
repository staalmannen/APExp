#!/bin/sh
# gzip-test.sh [gzip] -- gzip as scripts, tar and make dist call it
#
# Plan 9's gzip has no -d, so `tar xzf' and `make dist' did not work. Passes
# with GNU gzip. The exit status is the number of failures.
G=${1:-gzip}
fails=0
check() {
	if [ $? = 0 ]; then echo "PASS: $1"; else echo "FAIL: $1"; fails=$((fails+1)); fi
}
d=/tmp/gzip-test.$$; mkdir $d && cd $d || exit 99
awk 'BEGIN { for(i = 0; i < 60000; i++) print i, i*i, "the quick brown fox" }' >big
cp big orig; : >empty

$G -c big | $G -dc | cmp - orig;			check 'a pipe, both ways'
[ -f big ];						check '-c keeps the file'
$G --best -c <big | $G -d | cmp - orig;			check '--best'
$G big && [ -f big.gz -a ! -f big ];			check 'FILE becomes FILE.gz'
$G -t big.gz;						check '-t, a good one'
$G -d big.gz && [ ! -f big.gz ] && cmp big orig;	check '-d FILE.gz'
$G -9k big && [ -f big ] && rm big && $G -d big && cmp big orig;	check '-k; -d of a name without .gz'
echo old >big.gz; $G -k big </dev/null 2>/dev/null; [ $? != 0 -a "`cat big.gz`" = old ]
check 'no overwriting'
$G -kf big && $G -t big.gz;				check '-f does'
$G -c empty | $G -d | cmp - empty;			check 'an empty file'
{ echo one | $G; echo two | $G; } | $G -dc | tr '\n' ' ' | grep '^one two $' >/dev/null
check 'two members'
dd if=big.gz of=cut.gz bs=1000 count=20 2>/dev/null; $G -t cut.gz 2>/dev/null; [ $? = 1 ]
check 'a file cut short is an error'
$G -d cut.gz 2>/dev/null; [ -f cut.gz -a ! -f cut ];	check 'and leaves no output, and stays'
{ dd if=big.gz bs=1000 count=20; echo garbage in the middle; dd if=big.gz bs=1000 skip=21; } 2>/dev/null >bad.gz
$G -t bad.gz 2>/dev/null; [ $? = 1 ];			check 'a damaged one is an error'
echo text | $G -d >/dev/null 2>&1; [ $? = 1 ];		check 'text is not in gzip format'
$G -n -c big >a; sleep 1; touch big; $G -n -c big | cmp - a; check '-n: the same bytes at any time'
mkdir t; cp big empty t; rm -f t.tgz; tar czf t.tgz t; check 'tar czf'
mkdir x; (cd x && tar xzf ../t.tgz && cmp t/big ../orig); check 'tar xzf'
cp t.tgz u.tgz; $G -d u.tgz && tar tf u.tar >/dev/null;	check '.tgz becomes .tar'
$G -r t && [ -f t/big.gz -a -f t/empty.gz ];		check '-r'
$G --version >/dev/null && ! $G --nonsense </dev/null >/dev/null 2>&1; check '--version; an unknown option'

cd /; rm -rf $d
echo "gzip-test: $fails failure(s)"
exit $fails
