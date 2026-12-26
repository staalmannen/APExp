#!/bin/sh
# tls-test.sh -- `__thread' and `_Thread_local' must be refused.
#
#	sh tls-test.sh
#
# kencc dropped both words without a message, so a variable meant to be one
# per thread was one for all of them, and a configure that asked was told yes.
# On gcc the first three fail: it has thread-local storage.
D=${TMPDIR:-/tmp}/tls.$$
CC=${CC:-pcc}
bad=0
mkdir -p $D && cd $D || exit 1
t() {	# name, wanted (yes or no), command ...
	n=$1; w=$2; shift 2
	rm -f o
	if "$@" >out 2>&1 && test -f o; then g=yes; else g=no; fi
	if test $g = no && test $w = no && ! grep 'thread-local storage' out >/dev/null; then
		g="no, for another reason: $(sed 2q out)"
	fi
	if test "$g" = $w; then echo "PASS: $n"; else echo "FAIL: $n: compiles: $g"; bad=$((bad+1)); fi
}
echo 'static __thread int n = 1; int f(void) { return n; }' >a.c
echo 'extern _Thread_local int n; int f(void) { return n; }' >b.c
echo 'int f(void) { static __thread int n; return ++n; }' >c.c
echo 'int my__thread, __threads; char *s = "__thread"; int f(void) { return my__thread + __threads; }' >d.c
t '__thread' no $CC -c -o o a.c
t '_Thread_local' no $CC -c -o o b.c
t '__thread in a function' no $CC -c -o o c.c
t 'other names, and a string' yes $CC -c -o o d.c
t '-D__thread= shares it on purpose' yes $CC -c -D__thread= -o o a.c
if test $CC = pcc && type eccp >/dev/null 2>&1; then
	echo 'thread_local int n = 1; int f() { return ++n; }' >e.cpp
	echo 'int n = 1; int f() { return ++n; }' >g.cpp
	t 'thread_local in C++' no eccp -c -o o e.cpp
	t 'C++ without it' yes eccp -c -o o g.cpp
fi
cd /; rm -rf $D
echo "tls-test: $bad failure(s)"
exit $bad
