#!/bin/sh
# ccdep-test.sh [cc] -- cc -MD and its relatives: rules for make
#
# Without them automake says "dependency style of cc... none" and a changed
# header does not compile what includes it. Passes with gcc. The exit status is
# the number of failures.
C=${1:-cc}
fails=0
check() {
	if [ $? = 0 ]; then echo "PASS: $1"; else echo "FAIL: $1"; fails=$((fails+1)); fi
}
d=/tmp/ccdep.$$; mkdir -p $d/s && cd $d || exit 99
echo '#include <stdio.h>
#include "a.h"
#include "a.h"
int main(void) { return A - 5; }' >s/m.c
echo '#pragma once
#include "b.h"' >s/a.h
echo '#define A 5' >s/b.h
flat() { tr '\\\n' '  ' <$1 | tr -s ' '; }

$C -c -o s/m.o -MT s/m.o -MD -MP -MF s/m.Tpo s/m.c;	check 'as automake calls it'
[ -s s/m.o ] && flat s/m.Tpo | grep '^s/m.o: s/m.c .*s/a.h s/b.h' >/dev/null; check 'the rule'
flat s/m.Tpo | grep '/stdio.h' >/dev/null;		check 'system headers too'
grep '^s/b.h:$' s/m.Tpo >/dev/null;			check '-MP: an empty rule for a header'
[ `grep -c '^s/m.c:' s/m.Tpo` = 0 ];			check 'but not for the source'
$C -MMD -c -o s/x.o s/m.c && [ "`flat s/x.d`" = 's/x.o: s/m.c s/a.h s/b.h ' ]; check '-MMD, the names from -o'
$C -MM s/m.c >o && flat o | grep '^m\.[a-z0-9]: s/m.c s/a.h s/b.h $' >/dev/null;	check '-MM: to standard output, nothing else'
[ ! -f m.o ];						check 'and nothing is compiled'
$C -MM -MT 'one two' -MF f s/m.c && grep '^one two:' f >/dev/null;	check '-MT -MF'
cat >Makefile <<E
s/m.o: ; $C -c -o s/m.o -MD -MP -MF s/m.P s/m.c
include s/m.P
E
rm s/m.o; $C -M -MT s/m.o -MF s/m.P s/m.c; make >/dev/null; sleep 1; make -q; check 'make: up to date'
touch s/b.h; make -q; [ $? = 1 ];			check 'a header changes: not'
i=0; echo >many.c; while [ $i -lt 200 ]; do echo '#include "s/a.h"'; i=$((i+1)); done >>many.c; echo 'int x = A;' >>many.c
$C -c -o many.o many.c;					check '#pragma once 200 times'
cd /; rm -rf $d
echo "ccdep-test: $fails failure(s)"
exit $fails
