/*
 * config.h for re2c 4.6 on APExp -- HAND-ANSWERED, as php's and
 * clisp's are, and for the same reason this tree gives every time:
 * *a working configure would get this machine wrong.*  There is no
 * configure run here, and `re2c/config.h.in' is an INVENTORY OF
 * QUESTIONS rather than a set of answers -- 26 `#undef's, of which
 * re2c's sources read exactly eight.  The rest are autoconf boilerplate
 * (PACKAGE_*, STDC_HEADERS, LT_OBJDIR, the benchmark and RE2
 * comparison harnesses) that nothing under `src/' ever tests.
 *
 * The eight that are read, and where:
 *
 *   PACKAGE_VERSION    5 sites (the banner and --version)
 *   HAVE_FCNTL_H       2  src/util/file_utils.cc
 *   HAVE_UNISTD_H      1  src/util/file_utils.cc
 *   HAVE_SYS_TYPES_H   1  src/util/file_utils.cc
 *   HAVE_SYS_STAT_H    1  src/util/file_utils.cc
 *   HAVE_IO_H          1  src/util/file_utils.cc  (Windows; NO)
 *   RE2C_DEBUG        28  behind automake's `if DEBUG', off by default
 *   RE2C_STDLIB_DIR    1  src/parse/input.cc -- a `-D', not a config
 *                         name, so it is NOT here: see the mkfile
 *
 * `cfghdr-sweep.py' gates on a `#define' in the TEMPLATE that this
 * file does not carry, since `autoheader' emits only `#undef' and
 * anything spelled `#define' in a `.h.in' is text copied straight
 * through.  `config.h.in' here has none -- checked, not assumed.
 */

#ifndef APEXP_RE2C_CONFIG_H
#define APEXP_RE2C_CONFIG_H

/* APE has all four of these. */
#define HAVE_FCNTL_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1

/* <io.h> is Windows'. */
/* #undef HAVE_IO_H */

/* Answered because something reads them, from re2c's own CMakeLists.txt. */
#define PACKAGE_VERSION "4.6"
#define PACKAGE_STRING "re2c 4.6"
#define PACKAGE_NAME "re2c"
#define PACKAGE_TARNAME "re2c"
#define PACKAGE "re2c"
#define VERSION "4.6"
#define PACKAGE_BUGREPORT "re2c-general@lists.sourceforge.net"
#define PACKAGE_URL "https://re2c.org/"

/*
 * RE2C_DEBUG is upstream's `if DEBUG' arm and is OFF in a normal
 * build.  Turning it on compiles the eight `src/debug/dump_*.cc'
 * bodies, which are in OFILES either way -- they are empty
 * translation units without it, exactly as libwebp's SIMD files are.
 */
/* #undef RE2C_DEBUG */

/*
 * Deliberately silent, the way php's template leaves 474 of its 696
 * questions: nothing under `src/' reads any of these.
 *
 *   HAVE_BENCHMARK_BENCHMARK_H  HAVE_RE2_RE2_H   (comparison harnesses)
 *   HAVE_DLFCN_H HAVE_INTTYPES_H HAVE_MINIX_CONFIG_H HAVE_STDINT_H
 *   HAVE_STDIO_H HAVE_STDLIB_H HAVE_STRINGS_H HAVE_STRING_H
 *   HAVE_WCHAR_H STDC_HEADERS LT_OBJDIR
 */

#endif /* APEXP_RE2C_CONFIG_H */
