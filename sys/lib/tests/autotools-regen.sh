#!/bin/sh
# autotools-regen.sh OUT EXTERNAL [package ...] -- configure scripts, made again
#
# autoconf, aclocal and automake over real packages of sys/src/external, in
# copies under OUT. Run it on 9front and on another system with the same
# versions of autoconf and automake: the results have to be the same bytes,
# and OUT/sums is made for `cmp'. Nothing here compiles anything.
out=$1 ext=$2; shift 2
test $# -gt 0 || set -- bash readline gmake re2c gtar libpng
mkdir -p $out || exit 99
for p; do (
	src=$ext/$p; test -d $src || src=$ext/c++/$p
	rm -rf $out/$p; mkdir $out/$p
	(cd $src && tar cf - --exclude='*.o' .) | (cd $out/$p && tar xf -)
	cd $out/$p
	# only macros, no libtoolize
	inc=; test -d m4 && inc="-I m4"
	if test -f Makefile.am; then
		{ aclocal --force $inc && autoconf -f && automake -a -c --force-missing; } >$out/$p.log 2>&1
	else
		autoconf -f >$out/$p.log 2>&1
	fi
	echo $p $?
	for f in configure aclocal.m4 `find . -name Makefile.in | sort`; do
		test -f $f && echo "$p `cksum <$f` $f"
	done >$out/$p.sums
) & done
wait
cat $out/*.sums >$out/sums
