#define OCAML_OS_TYPE "Unix"
/* OCAML_STDLIB_DIR is in m.h: the library has archives and m.h in it */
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

/*
 * The rest of upstream's questions (config/s-templ.h, configure), each asked
 * of libap with sys/lib/tests/apfunc-sweep.py and by reading the function.
 * They had no answer, which is a no: Unix.waitpid raised "not implemented".
 *
 * Left unanswered, that is no: SYMLINK, GETGROUPS, SETGROUPS and INITGROUPS
 * (libap's only ever fail), GETRUSAGE (it says 0; times() is right), MMAP
 * (it would not write back to the file), LOCKF, ACCEPT4, IPV6 (not tried).
 */
#define HAS_C99_FLOAT_OPS
#define HAS_SOCKLEN_T
#define HAS_INET_ATON
#define HAS_SYS_SELECT_H
#define HAS_REWINDDIR
#define HAS_UTIME
#define HAS_UTIMES
#define HAS_DUP2
#define HAS_DUP3
#define HAS_PIPE2
#define HAS_FCHMOD
#define HAS_TRUNCATE
#define HAS_PWRITE
#define HAS_NANOSLEEP
#define HAS_WAIT4
#define HAS_WAITPID
#define HAS_EXECVPE
#define HAS_TERMIOS
#define HAS_SETITIMER
#define HAS_GETHOSTNAME
#define HAS_UNAME
#define HAS_MKTIME
#define HAS_SETSID
#define HAS_PUTENV
#define HAS_NICE
#define HAS_GETHOSTBYNAME_R 6
#define HAS_GETHOSTBYADDR_R 8
