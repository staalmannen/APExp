#define OCAML_OS_TYPE "Unix"
#define OCAML_STDLIB_DIR "/sys/lib/ocaml"
/*
 * APE has a conforming <stdint.h>, so ocaml must not define the C99
 * types itself.  config.h's fallback is guarded `#ifndef HAS_STDINT_H`
 * and its own comment says "Not a C99 compiler, typically MSVC" -- with
 * the answer missing, every TU that reaches caml/config.h typedefs
 * int32_t/int64_t/uint64_t from ARCH_*_TYPE in m.h.
 *
 * On APExp both spellings are `long long`, so this is not known to break
 * the VM build: it is a duplicate typedef of an identical type, which
 * C11 permits outright and kencc has never been seen to refuse.  What it
 * DOES break is any check of these sources on an LP64 host, where
 * glibc's int64_t is `long` and ocaml's is `long long` -- two genuinely
 * different types and a hard error in 48 of byterun's 49 files.  The
 * answer is wrong either way and the host is where it shows.
 */
#define HAS_STDINT_H
#define HAS_TIMES
#define HAS_UNISTD
#define HAS_OFF_T
#define HAS_DIRENT
#define HAS_GETCWD
#define HAS_SELECT
#define HAS_GETTIMEOFDAY
#define HAS_MKFIFO
#define HAS_SOCKETS
