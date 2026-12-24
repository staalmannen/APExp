#!/bin/sh
# autotools-test.sh -- autoconf and automake make a package that builds
#
#	sh autotools-test.sh [directory for it, /tmp/at-test.$$]
#
# From configure.ac and Makefile.am to a program that runs, then `make dist'.
# The answers of configure that are checked are ones which it gets by
# compiling, linking and running programs, so a compiler that says yes to
# everything, or no, fails here. The exit status is the number of failures.
# Passes with GNU autoconf 2.69 or later anywhere.
fails=0
check() {
	if [ $? = 0 ]; then echo "PASS: $1"; else echo "FAIL: $1"; fails=$((fails+1)); fi
}
d=${1:-/tmp/at-test.$$}
mkdir -p $d/src && cd $d || exit 99

cat >configure.ac <<'E'
AC_INIT([hello], [1.2], [nobody@example.com])
AC_CONFIG_SRCDIR([src/main.c])
AC_CONFIG_HEADERS([config.h])
AM_INIT_AUTOMAKE([foreign])
AC_PROG_CC
AC_CHECK_HEADERS([unistd.h no-such-header.h])
AC_CHECK_FUNCS([strdup no_such_function])
AC_CHECK_SIZEOF([long])
AC_CHECK_SIZEOF([void *])
AC_CHECK_MEMBERS([struct stat.st_mtime, struct stat.st_nothing])
AC_C_BIGENDIAN
AC_ARG_ENABLE([greeting], [AS_HELP_STRING([--enable-greeting], [say more])],
	[AC_DEFINE([GREETING], [1], [say more])])
AC_CONFIG_FILES([Makefile])
AC_OUTPUT
E
cat >Makefile.am <<'E'
bin_PROGRAMS = hello
hello_SOURCES = src/main.c src/say.c src/say.h
TESTS = check.sh
EXTRA_DIST = check.sh
AUTOMAKE_OPTIONS = subdir-objects
E
cat >check.sh <<'E'
#!/bin/sh
test "`./hello`" = "hello 1.2"
E
chmod +x check.sh
cat >src/say.h <<'E'
void say(const char *);
E
cat >src/say.c <<'E'
#include <stdio.h>
#include "say.h"
void say(const char *s) { printf("%s", s); }
E
cat >src/main.c <<'E'
#include <config.h>
#include <stdio.h>
#include "say.h"
int
main(void)
{
#ifndef HAVE_UNISTD_H
#error unistd.h
#endif
	if(SIZEOF_LONG != sizeof(long) || SIZEOF_VOID_P != sizeof(void *)) return 2;
	say("hello ");
	printf("%s\n", VERSION);
#ifdef GREETING
	printf("and welcome\n");
#endif
	return 0;
}
E

autoreconf -i >reconf.log 2>&1
check 'autoreconf -i'
[ -x configure -a -s Makefile.in -a -s config.h.in -a -s aclocal.m4 ]
check 'it made configure, Makefile.in, config.h.in and aclocal.m4'
sh ./configure --prefix=$d/inst >conf.log 2>&1
check configure
grep '^#define HAVE_UNISTD_H 1' config.h >/dev/null &&
	grep '^#define HAVE_STRDUP 1' config.h >/dev/null
check 'configure finds what is there'
grep 'undef HAVE_NO_SUCH_HEADER_H' config.h >/dev/null &&
	grep 'undef HAVE_NO_SUCH_FUNCTION' config.h >/dev/null &&
	grep 'undef HAVE_STRUCT_STAT_ST_NOTHING' config.h >/dev/null
check 'and not what is not'
make >make.log 2>&1
check make
[ "`./hello`" = 'hello 1.2' ]
check 'the program runs'
make check >check.log 2>&1 && grep '^# PASS:  *1' check.log >/dev/null
check 'make check'
make install >inst.log 2>&1 && [ "`inst/bin/hello`" = 'hello 1.2' ]
check 'make install'
make dist >dist.log 2>&1 && gzip -dc hello-1.2.tar.gz | tar tf - | grep 'hello-1.2/src/say.h' >/dev/null
check 'make dist'
sh ./configure --enable-greeting >conf2.log 2>&1 && make >make2.log 2>&1 &&
	[ "`./hello | sed -n 2p`" = 'and welcome' ]
check 'configure again, with an option: config.h is newer, all is made again'
sleep 1; touch configure.ac
make >make3.log 2>&1 && grep 'autoconf' make3.log >/dev/null
check 'make runs autoconf when configure.ac changes'

if [ $fails = 0 -a -z "$1" ]; then cd /; rm -rf $d; else echo "logs in $d"; fi
echo "autotools-test: $fails failure(s)"
exit $fails
