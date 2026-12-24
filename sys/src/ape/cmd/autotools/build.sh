#!/bin/sh
# build.sh ACSRC AMSRC DIR -- autoconf and automake, ready to copy, in DIR:
#
#	DIR/bin		the commands
#	DIR/lib		what goes to /sys/lib/ape
#
# What their configure and make do comes to this. All of it is text that is
# the same on every architecture: scripts with names filled in, and autoconf's
# macros read once by m4 and dumped ("frozen"), for m4 to start from.
# Frozen files belong to the m4 that made them: build this again after m4.
set -e
ac=$1 am=$2 d=$3

lib=/sys/lib/ape
acver=`sed -n 's/^PACKAGE_VERSION=.\([0-9.]*\).*/\1/p' $ac/configure`
amver=`sed -n 's/^PACKAGE_VERSION=.\([0-9.]*\).*/\1/p' $am/configure`
year=`sed -n 's/^ *RELEASE_YEAR=\([0-9]*\).*/\1/p' $ac/configure | sed 1q`
amyear=`sed -n 's/^ *RELEASE_YEAR=\([0-9]*\).*/\1/p' $am/configure | sed 1q`
amapi=`echo $amver | sed 's/^\([0-9]*\.[0-9]*\).*/\1/'`
test -n "$acver" -a -n "$amapi" -a -n "$year" -a -n "$amyear"

rm -rf $d
mkdir -p $d/bin $d/lib/autoconf $d/lib/automake-$amapi/Automake \
	$d/lib/aclocal-$amapi $d/lib/aclocal

cat >$d/ac.sed <<EOF
s|@SHELL@|/bin/sh|g
s|@PERL@|/bin/perl|g
s|@PERL_FLOCK@|yes|g
s|@bindir@|/bin|g
s|@pkgdatadir@|$lib/autoconf|g
s|@\(auto[a-z0-9]*\)-name@|\1|g
s|@M4@|/bin/m4|g
s|@M4_DEBUGFILE@|--debugfile|g
s|@M4_GNU@|--gnu|g
s|@PACKAGE_NAME@|GNU Autoconf|g
s|@PACKAGE_TARNAME@|autoconf|g
s|@PACKAGE_STRING@|GNU Autoconf $acver|g
s|@PACKAGE_BUGREPORT@|bug-autoconf@gnu.org|g
s|@PACKAGE_URL@|https://www.gnu.org/software/autoconf/|g
s|@\(PACKAGE_\)*VERSION@|$acver|g
s|@RELEASE_YEAR@|$year|g
s|@configure_input@|Made by sys/src/ape/cmd/autotools/build.sh.|g
EOF
cat >$d/am.sed <<EOF
s|@SHELL@|/bin/sh|g
s|@PERL@|/bin/perl|g
s|@datadir@|$lib|g
s|@PACKAGE@|automake|g
s|@APIVERSION@|$amapi|g
s|@VERSION@|$amver|g
s|@RELEASE_YEAR@|$amyear|g
s|@PACKAGE_BUGREPORT@|bug-automake@gnu.org|g
s|@PACKAGE_URL@|https://www.gnu.org/software/automake/|g
s|@am_AUTOCONF@|autoconf|g
s|@am_AUTOM4TE@|autom4te|g
s|@configure_input@|Made by sys/src/ape/cmd/autotools/build.sh.|g
EOF

# --- autoconf
for i in autoconf autoheader autom4te autoreconf autoscan autoupdate ifnames; do
	sed -f $d/ac.sed $ac/bin/$i.in >$d/bin/$i
done
l=$d/lib/autoconf
for i in Autom4te autoconf autotest m4sugar; do
	mkdir $l/$i
	cp $ac/lib/$i/*.[pm]* $l/$i
done
mkdir $l/autoscan $l/build-aux
cp $ac/build-aux/config.guess $ac/build-aux/config.sub \
	$ac/build-aux/install-sh $l/build-aux
cp $ac/INSTALL $l
sed -f $d/ac.sed $ac/lib/autom4te.in >$l/autom4te.cfg
sed -f $d/ac.sed $ac/lib/autoconf_version.in >$l/autoconf_version.m4

autom4te() {
	autom4te_perllibdir=$l AUTOM4TE_CFG=$l/autom4te.cfg \
		perl $d/bin/autom4te -B $l "$@"
}
# m4sugar.m4f is the first: the rest start from the plain files anyway
for i in m4sugar/m4sugar m4sugar/m4sh autotest/autotest autoconf/autoconf; do
	lang=${i##*/}
	test $lang = autoconf && lang=autoconf-without-aclocal-m4
	echo freeze $i
	autom4te --cache $d/cache --language=$lang --freeze --output=$l/$i.m4f
done
{
	echo '# Made by build.sh from autoscan.pre and the macros.'
	sed '/^[#]/!q' $ac/lib/autoscan/autoscan.pre
	{
		sed -n '/^[^#]/p' $ac/lib/autoscan/autoscan.pre
		autom4te --cache '' -M -l autoconf-without-aclocal-m4 \
			-t'AN_OUTPUT:$1: $2		$3' </dev/null
	} | LC_ALL=C sort
} >$l/autoscan/autoscan.list

# --- automake; its tests and its manual are not in the tree
for i in automake aclocal; do
	sed -f $d/am.sed $am/bin/$i.in >$d/bin/$i
	cp $d/bin/$i $d/bin/$i-$amapi
done
l=$d/lib/automake-$amapi
cp $am/lib/Automake/*.pm $l/Automake
sed -f $d/am.sed $am/lib/Automake/Config.in >$l/Automake/Config.pm
mkdir $l/am
cp $am/lib/am/*.am $l/am
for i in COPYING INSTALL ar-lib compile config.guess config.sub depcomp \
	install-sh mdate-sh missing mkinstalldirs py-compile tap-driver.sh \
	test-driver texinfo.tex ylwrap; do
	cp $am/lib/$i $l
done
l=$d/lib/aclocal-$amapi
mkdir $l/internal
cp $am/m4/*.m4 $l
cp $am/m4/internal/*.m4 $l/internal
rm -f $l/amversion.m4	# read-only
sed -f $d/am.sed $am/m4/amversion.in >$l/amversion.m4

# --- the macros of other packages in this tree
cp $ac/../pkgconf/pkg.m4 $ac/../slibtool/m4/slibtool.m4 $d/lib/aclocal

chmod 755 $d/bin/*
if grep -l '@[A-Za-z_]*@' $d/bin/ifnames $d/bin/autom4te $d/bin/aclocal \
	$d/lib/automake-$amapi/Automake/Config.pm; then
	echo 'build.sh: a name is not filled in' >&2
	exit 1
fi
touch $d/made
