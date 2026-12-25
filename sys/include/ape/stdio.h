#ifndef	_STDIO_H_
#define	_STDIO_H_
#pragma lib "/$M/lib/ape/libap.a"

/*
 * pANS stdio.h
 */
#include <stdarg.h>
#include <stddef.h>
#include <sys/types.h>

/*
 * struct _IO_FILE only. This used to be <stdio_impl.h>, musl's internal
 * header, which also pulls errno, unistd, fcntl and pthread in -- so
 * every file including <stdio.h> got every O_ and F_ macro with it.
 * See the note in <_iofile.h>.
 */
#include <_iofile.h>

/* FILE is now the musl struct _IO_FILE */
typedef struct _IO_FILE FILE;

typedef long long fpos_t;
#ifndef NULL
#ifdef __cplusplus
#define NULL 0
#else
#define NULL ((void*)0)
#endif
#endif

/*
 * Third arg of setvbuf
 */
#define	_IOFBF	1			/* block-buffered */
#define	_IOLBF	2			/* line-buffered */
#define	_IONBF	3			/* unbuffered */
#define	BUFSIZ	4096			/* size of setbuf buffer */
#define	EOF	(-1)			/* returned on end of file */
#define	FOPEN_MAX	90		/* max files open */
#define	FILENAME_MAX	BUFSIZ		/* silly filename length */
#define	L_tmpnam	20		/* sizeof "/tmp/abcdefghij9999 */
/*
 * P_tmpdir is XSI <stdio.h>, and it was missing here.  Nineteen
 * vendored packages ask for it -- bash, tcl, gmake, coreutils, m4,
 * gnulib, diffutils, sljit, perl's File::Temp, php -- and **all but
 * one of them cope**: each wraps it in `#ifdef' and falls back to
 * "/tmp", and bash and tcl go further and stat it first.
 *
 * ***php DOES NOT, AND THE SHAPE IS WORTH KEEPING.***
 * `main/php_open_temporary_file.c:49' is
 *
 *	#if !defined(P_tmpdir)
 *	#define P_tmpdir ""
 *	#endif
 *
 * and `:300' is `if (P_tmpdir) { ...estrdup(P_tmpdir); return; }'
 * with the real "/tmp" default on the line AFTER it.  `if ("")' tests
 * the ADDRESS of a string literal, which is never null, so **the arm
 * always wins and the last-ditch default is unreachable** -- and the
 * comment above that default says "Shouldn't ever(!) end up here".
 * `sys_get_temp_dir()' therefore answered the EMPTY STRING, `tempnam'
 * returned false, and php 8 raised an uncaught ValueError out of
 * `ZipArchive::open('')'.  *The test of a macro's truth is not a test
 * of its content*, and on glibc `P_tmpdir' is "/tmp" so nobody has
 * ever reached the dead line.
 *
 * Defining it here is the fix for php and a no-op for the other
 * eighteen, who computed "/tmp" by another route.  Unconditional
 * because nothing in this header is feature-test gated, and safe
 * because every `#define P_tmpdir' under `sys/src/external' is behind
 * an `#ifndef' -- checked, not assumed.
 */
#define	P_tmpdir	"/tmp"		/* XSI; see above */
#define	L_cuserid	32		/* maximum size user name */
#define	L_ctermid	32		/* size of name of controlling tty */
#define	SEEK_CUR	1
#define	SEEK_END	2
#define	SEEK_SET	0
#define	TMP_MAX		64		/* very hard to set correctly */

/* stdin, stdout, stderr are now extern pointers to static FILE objects in stdio.c */
extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;

#define	_IO_CHMASK	0377		/* mask for 8 bit characters */

#ifdef __cplusplus
extern "C" {
#endif

extern int remove(const char *);
extern int rename(const char *, const char *);
extern FILE *tmpfile(void);
extern char *tmpnam(char *);
extern char *tempnam(const char *, const char *);
extern int fclose(FILE *);
extern int fflush(FILE *);
extern FILE *fopen(const char *, const char *);
extern FILE *freopen(const char *, const char *, FILE *);
extern int setbuf(FILE *, char *);
extern int setvbuf(FILE *, char *, int, size_t);
extern int fprintf(FILE *, const char *, ...);
extern int fscanf(FILE *, const char *, ...);
extern int printf(const char *, ...);
extern int scanf(const char *, ...);
extern int sprintf(char *, const char *, ...);
extern int snprintf(char *, size_t, const char *, ...);
extern int vsnprintf(char *, size_t, const char *, va_list);
extern int sscanf(const char *, const char *, ...);
extern int vfprintf(FILE *, const char *, va_list);
extern int vprintf(const char *, va_list);
extern int vsprintf(char *, const char *, va_list);
extern int vfscanf(FILE *, const char *, va_list);
extern int vscanf(const char *, va_list);
extern int vsscanf(const char *, const char *, va_list);
extern int fgetc(FILE *);
extern char *fgets(char *, int, FILE *);
extern int fputc(int, FILE *);
extern int fputs(const char *, FILE *);
extern int getc(FILE *);
extern int getchar(void);
#define	getchar()	getc(stdin)
extern char *gets(char *);
extern int putc(int, FILE *);
extern int putchar(int);
#define	putchar(c)	putc(c, stdout)
extern int puts(const char *);
extern int ungetc(int, FILE *);
extern size_t fread(void *, size_t, size_t, FILE *);
extern size_t fwrite(const void *, size_t, size_t, FILE *);
extern int fgetpos(FILE *, fpos_t *);
extern int fseek(FILE *, long, int);
extern int fseeko(FILE *, off_t, int);
extern int fsetpos(FILE *, const fpos_t *);
extern long ftell(FILE *);
extern off_t ftello(FILE *);
extern void rewind(FILE *);
extern void clearerr(FILE *);


extern int feof(FILE *);
extern int ferror(FILE *);
extern void perror(const char *);

extern int fileno(FILE *);
extern FILE* fdopen(int, const char*);
extern char *ctermid(char *);

extern char *tmpnam_r(char *);
extern char *ctermid_r(char *);

extern FILE *popen(char *, char *);
extern int	pclose(FILE *);

/* from musl libc */
extern int asprintf(char**, const char *, ...);
extern int vasprintf(char **, const char *, va_list);

/* GNU extensions */
extern char *asnprintf(char *, size_t *, const char *, ...);
extern char *vasnprintf(char *, size_t *, const char *, va_list);
extern size_t _fpending(FILE *);
extern size_t __fpending(FILE *);

extern FILE *fmemopen(void *, size_t, const char *);
extern FILE *open_memstream(char **, size_t *);

extern ssize_t getdelim(char **, size_t *, int, FILE *);
extern ssize_t getline (char **, size_t *, FILE *);

extern int dprintf(int, const char *, ...);
extern int vdprintf(int, const char *, va_list);

extern double pow10(int n);                                   /* stdio/pow10.c why not in math?*/
extern void setlinebuf(FILE *f);

extern void flockfile(FILE *);
extern void funlockfile(FILE *);
extern int ftrylockfile(FILE *);

/*
 * The _unlocked family, in stdio/unlocked.c. The first four are POSIX;
 * the rest are GNU's, and are here because portable code uses them --
 * bash's input path is written entirely in terms of them.
 *
 * Four of these used to exist as macros in stdio_impl.h, which this
 * header included, so programs saw them by accident and libap never
 * defined them. See the note at the top of unlocked.c for why they are
 * functions and not macros now.
 */
extern int getc_unlocked(FILE *);
extern int putc_unlocked(int, FILE *);
extern int getchar_unlocked(void);
extern int putchar_unlocked(int);

extern int fgetc_unlocked(FILE *);
extern int fputc_unlocked(int, FILE *);
extern int feof_unlocked(FILE *);
extern int ferror_unlocked(FILE *);
extern void clearerr_unlocked(FILE *);
extern int fileno_unlocked(FILE *);
extern int fflush_unlocked(FILE *);
extern size_t fread_unlocked(void *, size_t, size_t, FILE *);
extern size_t fwrite_unlocked(const void *, size_t, size_t, FILE *);
extern char *fgets_unlocked(char *, int, FILE *);
extern int fputs_unlocked(const char *, FILE *);

#ifdef __cplusplus
}
#endif

#endif
