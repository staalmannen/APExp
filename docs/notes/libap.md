# libap: patch history

Split out of `CLAUDE.md` (2026-09). Per-directory history of
`sys/src/ape/lib/ap/` -- locale, math, malloc, thread, signal, process, aio.
The `select()`/`_buf.c` work lives in `tcl-suite.md`, because that is where it
was found.

Cross-references to "the section above" or "below" may now point into a
sibling file under `docs/notes/`; `CLAUDE.md` has the index.

---

## libap Patch History

### locale/ — simplified for Plan9's single UTF-8 locale

Replaced complex musl locale machinery with Plan9-appropriate stubs:
- `locale_stubs.c`: replaces `setlocale.c`, `uselocale.c`, `newlocale.c`, `locale_map.c`
  — no `libc.global_locale` or pthread->locale references
- `dcngettext.c`: stub — always returns untranslated string
- `localeconv.c`: positional initializers (no designated initializers at file scope)
- `locale.h`: added 6 C99 `int_p_*`/`int_n_*` members to `struct lconv`

#### setlocale must report the locale it set, even when there is only one

Plan 9 has one locale, so `setlocale` changes no behaviour whatever it
is asked for. Keeping the **names** straight is a separate contract, and
the one callers actually test — C99 7.11.1.1p8 makes the return value a
string associated with the locale now in effect for that category, which
a later call can use to restore it.

`locale_stubs.c` used to ignore `name` entirely and answer `"C.UTF-8"`
to every set and every query. perl says so out loud:

```
locale.c: 3441: panic: Can't change locale for LC_NUMERIC (4)
  from 'C.UTF-8' to 'C'
```

That is `Perl_set_numeric_standard`, which pins LC_NUMERIC to `"C"` so
the radix character stays a dot whatever LC_CTYPE is doing — exactly the
case where one category's name must differ from the others, and exactly
what "everything is C.UTF-8" cannot express. miniperl died before
running a line of perl.

Now each category remembers the name it was last set to, a query returns
that name, and a set returns the name just stored. `""` resolves through
`LC_ALL`, the category's own variable and `LANG` (POSIX XBD 8.2), and
with none set gives C.UTF-8 — UTF-8 is Plan 9's native encoding, and the
native locale is what 7.11.1.1p3 leaves to the implementation. The
initial value is `"C"`, as 7.11.1.1p4 requires.

`setlocale(LC_ALL, NULL)` returns the bare name while every category
agrees, as glibc does, so the common case stays something a caller can
hand straight back; a mixture — which perl reaches the moment it pins
LC_NUMERIC — gives the `LC_CTYPE=x;LC_NUMERIC=y;...` composite. Setting
LC_ALL accepts that form **and** musl's bare `x;y;...`, because p8
requires whatever a query returned to be settable.

Note `LOCALE_NAME_MAX` is musl's, in `locale_impl.h` (23, the name field
in `struct __locale_map`); the limit for names kept here is `LCNAMEMAX`.

Covered by `sys/lib/tests/locale-test.c`. Every case in it is required
of any conforming `setlocale`, so it passes on glibc, which is how it
and the implementation were both checked.

### math/ — sin, cos and tan were Plan 9's, and cos(0) was not 1

`sin.c` was Plan 9's libc: a Hart & Cheney rational approximation from
1980 with a crude argument reduction, defining `sin` **and** `cos`.
Every musl helper it should have been using was already in the tree and
unreachable -- `__sin.c`, `__cos.c`, `__tan.c`, `__rem_pio2.c`,
`__rem_pio2_large.c`, and musl's own `sincos.c` -- because only the
double `sin`/`cos`/`tan` entry points were missing. They are musl's now.

It was wrong in two separate ways.

**It never returned exactly 1 for cos(0).** Plan 9's `cos` is
`sinus(x, 1)`, which shifts the quadrant and evaluates the polynomial at
the *end* of its interval instead of taking a shortcut for a tiny
argument:

```
cos(0.0) = 0.99999999999999956
```

Two ulp, and invisible in almost everything. Tk's canvas rotates every
text item by its `-angle` with

```c
Tk_PointToChar(layout, (int)(x*cs - y*s), (int)(y*cs + x*s));
```

and for an unrotated item `cs` is `cos(0)`. `(int)(12 * 0.999...956)` is
**11**, so `canvas index @x,y` was one pixel out everywhere and
`font-28.*`/`font-30.*` asked which character sat at the start of line 2
and were told line 1 -- 13 tests. **An exactness bug is not a rounding
bug**: truncation turns 2 ulp into a whole pixel, and that is the shape
to expect when a tiny error has a visible effect.

**The argument reduction fell apart away from zero**, which is the more
serious half. Against glibc:

| x | cos error, old | new |
|---|---|---|
| pi/2 | 5e15 ulp | 0 |
| 100 | 44 ulp | 0 |
| 1e6 | 162415 ulp | 0 |
| 1e15 | 4e14 ulp | 1 |

`cos(1e6)` had five wrong decimal digits and `cos(1e15)` no correct ones,
because the reduction was done in double alone (`x > 32764` fell back to
two `modf` calls). Anything doing trigonometry on a large angle -- a plot
axis, an accumulated phase, a time in seconds -- was quietly getting
noise. **Anything that called sin, cos or tan and was built before this
is suspect**, the same warning as the 6c spill and the `bool` fix.

Covered by `sys/lib/tests/sincos-test.c`. Every case in it is required of
any conforming libm, so it passes on glibc -- which is how both it and
the replacement were checked, by building the new files on the host and
diffing them against glibc ulp for ulp.

**The inverse functions were worse, and are musl's now too.** Measuring
the whole directory the same way -- building each file on the host and
diffing against glibc over its domain -- gave:

| | old | new |
|---|---|---|
| `atan` | 1.4e11 ulp | 1 |
| `acos` | 3029 ulp | 1 |
| `asin` | 12 ulp | 1 |

`atan(-1.02)` had six correct digits. `asin.c` defined `acos` as well,
which is why both moved together.

**`atan2` stays Plan 9's**, and deliberately: it only works out the
quadrant and calls `atan`, so with the new `atan` under it it measures
1 ulp. A musl `atan2` written for it measured worse and was dropped --
see the harness note below.

**exp, log, log2, log10 and pow are musl's now too**, which finishes the
elementary functions:

| | old | new |
|---|---|---|
| `exp` | 430 ulp near \|x\|=700 | 1 |
| `log` | 1 ulp | 0 |
| `log2` | 2 ulp, **not exact** | 1 |
| `log10` | 2 ulp, **not exact** | 1 |
| `pow` | 6 ulp | 1 |

`log` was already respectable; the reason to move it is the pair beside
it. `log2(8)` was 2.9999999999999996 and `log10(100)` 1.9999999999999998,
so **`(int)log2(8)` was 2** -- the same truncation trap as `cos(0)`, and
the one bug in the family that changes control flow rather than a last
digit. Plan 9's `log.c` defined all three, so they moved together.

These are ARM's optimized-routines, table-driven, and the tables
(`exp_data.c`, `log_data.c`, `log2_data.c`, `pow_data.c`) were **already
in the tree and already in the mkfile** -- compiled and unreferenced,
because only the double entry points had ever been written. They could
not have worked before the `hexfloat()` fix in any case: the tables are
nothing but hex floating constants, and every one was zero.

Covered by `sys/lib/tests/explog-test.c`.

**What is still Plan 9's, with its measured error**, so the next person
knows where to look rather than re-deriving it:

| | max error vs glibc | note |
|---|---|---|
| `erfc` | 4e6 ulp | far tail only, value ~1e-17 |
| `tanh` | 4 ulp | |
| `erf`, `sinh` | 2-3 ulp | |
| `gamma` (lgamma) | 1931 ulp near its zero | ulp is a poor measure at a zero crossing; not re-checked |
| `sqrt`, `hypot`, `atan2`, `fmod` | 1-2 ulp | fine |

**Measure before replacing, and give the harness a prototype.** Building
these on the host against glibc is what settled every one of the numbers
above, and it twice reported a function as catastrophically broken when
the fault was the harness: renaming `atan` to `n_atan` with a `#define`
placed *after* `<math.h>` leaves the call inside `atan2.c` with **no
prototype in scope**, so it returns `int`. That is the same trap as
`sizeof` and the variadic sentinel above, met from the other side -- and
it nearly cost a good `atan2` on both sides of the comparison.

### math/ — missing declarations added to math.h

30+ C99 functions were in `libap.a` (from musl) but undeclared in `math.h`.
Without declarations, kencc gives them implicit `int` return type, silently
truncating floating-point results. All added to `sys/include/ape/math.h`.

Key missing functions: `acosh`, `asinh`, `atanh`, `cbrt`, `copysign`, `exp2`,
`expm1`, `fma`, `fmax`, `fdim`, `lgamma`, `tgamma`, `nearbyint`, `rint`,
`round`, `trunc`, `remainder`, `scalbn`, `scalbln`, `nextafter`, etc.

### tgmath.h — new file

`sys/include/ape/tgmath.h` uses `_Generic` to dispatch to correct variant.
Helper macros use parameter name `fn` (not `f`) to avoid token-paste collision:
`f##f` with param `f` would paste param with param → `acosacos`, not `acosf`.
With `fn`: `fn##f` → `acosf`. ✓

### malloc/ — aligned allocation

Three files ported from musl to work with APE's `malloc`/`free` internals:
- `reallocarray.c`: overflow-checked `realloc(ptr, m*n)`
- `aligned_alloc.c`: retry loop (≤8 tries) to get naturally-aligned malloc pointer;
  falls back to unsafe over-allocate for alignment > 16 (with free() caveat)
- `memalign.c`: wrapper over `aligned_alloc`

**APE malloc constraint:** `free()` computes `bp = ptr - datoff` and checks
`bp->magic == MAGIC`. So the returned pointer MUST be exactly the value
malloc() returned. Adjusted pointers (ptr + offset) will abort in free().

### thread/ — pthread_cond_timedwait

New file `sys/src/ape/lib/ap/thread/cond_timedwait.c`.

Plan9's `rsleep()` uses `rendezvous()` which has no timeout. Implementation
uses a **timer thread**: spawns a detached thread that `nanosleep(remaining)`
then calls `pthread_cond_signal()`. Waiter calls `pthread_cond_wait()` then
checks `clock_gettime()` to determine if timeout elapsed.

`pthread.h`: replaced `#define pthread_cond_timedwait(x,y,z) pthread_cond_wait(x,y)`
with proper `extern` declaration.

**Note:** `ts` parameter to `pthread_cond_timedwait` is **absolute** CLOCK_REALTIME
time (POSIX). `aio_suspend`'s `ts` is **relative** — convert before calling timedwait.

### signal/ — sigset_t held only three signals

`ap/signal/sigset.c` gated every operation on

```c
static sigset_t stdsigs = SIGHUP|SIGINT|SIGQUIT|...|SIGUSR2;
```

which ORs the signal **numbers** together, not their bits: `1|2|3|…|13` is
15. `sigaddset`/`sigdelset`/`sigismember` all tested `BITSIG(signo)` (i.e.
`2<<signo`) against that, so only signals 0, 1 and 2 were accepted — everything
else returned `-1`/`EINVAL` and changed nothing, and `sigfillset()` produced a
set naming SIGHUP and SIGINT alone.

Silent, because almost nothing checks `sigaddset`'s return value: the caller
just got an empty mask and blocked nothing. Fixed to accept every signal in
`signal.h` (1..NSIG-1). `_psigblocked` is the only sigset the rest of libap
keeps, and it is only saved and restored (`sigprocmask`, `notetramp`) — never
tested against a signal number — so no stored set changed meaning.
Covered by `sys/lib/tests/sigset-test.c`. Found via
`posix_spawnattr_setsigdefault`, whose test put SIGTERM (11) in a set and got
an empty one back.

### process/ — execvp searches PATH

`execvp`, `execvpe` and `execlp` each carried

```
BUG: instead of looking at PATH env variable,
just try prepending /bin/ if name fails...
```

Fine while everything is in `/bin`; wrong under APExp, where the APE binaries
live in `/$objtype/bin/ape` and are reached through PATH. Every coreutils
program that ends in `execvp()` — `env`, `nohup`, `timeout`, `chroot`,
`stdbuf` — could therefore only run things in `/bin`.

New `ap/process/execpath.c` holds `_execpath()`, shared by all three: a name
containing `/` is used as given, otherwise each PATH element is tried
(empty element = cwd), and the reported errno is EACCES if some candidate
existed but could not be run, else ENOENT. `/bin` is the fallback when PATH
is unset, and is also tried last, so nothing that worked before stops.

Each candidate is `access(X_OK)`-checked before exec is attempted, because in
APE **a failed `execve()` is not free**: it has already done
`_RFORK(RFCENVG)`, rewritten `/env/_fdinfo` and `/env/_sighdlr`, and closed
every `FD_CLOEXEC` descriptor by the time the exec itself is tried. Which is
also why `posix_spawn` cannot report exec failures in the parent — its
close-on-exec report pipe is gone before exec is attempted, so an exec failure
surfaces only as the child exiting 127. POSIX leaves that unspecified;
glibc reports it, APE does not.

### termios/ — tcsetattr said "done" and did nothing

The single reason bash's tab completion has never worked under APE,
and it is this tree's most common bug shape rather than anything
exotic. `termios/tcgetattr.c`, handed a real `/dev/cons`:

	int
	tcsetattr(int fd, int optional_actions, const struct termios *t)
	{
		if(!isptty(fd)) {
			if(!isatty(fd)) { errno = ENOTTY; return -1; }
			else return 0;        /* <- and nothing else */
		}
		...

It reported success and changed nothing. `tcgetattr` was the matching
half: for a tty it returned a hardcoded
`c_lflag = ISIG|ICANON|ECHO|ECHOE|ECHOK` whatever the console was
actually doing, described in its own comment as "sensible defaults".

**So readline's sequence could not work and could not fail visibly.**
It reads the state, clears `ICANON` and `ECHO`, calls `tcsetattr`, is
told it worked — and the Plan 9 console driver carries on assembling
lines. Tab arrives as a byte inside a finished line, which is far too
late to complete anything. Every part of that is silent.

*A stub that answers "failure" is not the same as one that answers
"nothing to do"* — and neither is the same as one that answers "done".
Same family as `shutdown()`, `wm title`, `TkUnixSetMenubar`.

**Plan 9 has the switch, and libap was already using it.**
`/dev/consctl` takes `rawon` and `rawoff`, and `plan9/tty.c` had been
writing them for `getpass()` since for ever. What it does not have is
per-flag control: raw stops echo AND line assembly together, it is
namespace-wide rather than per descriptor, and **the descriptor has to
stay open** — the console reverts when the last consctl descriptor
closes.

**One owner, because two would have fought.** `tty.c` now holds the
state and both callers go through it. Two files each keeping their own
consctl descriptor would have raced: whichever closed last would drop
the console back to cooked under the other one.

- `_tty_raw(on)` is absolute and returns the **previous** state, or -1.
  Asking for the state it is already in does not touch consctl and is
  not a failure.
- `_tty_israw()` reports what **this process** has set. `/dev/consctl`
  is write-only, so there is no way to ask the console; a console left
  raw by another process reads as cooked here, and a fresh `exec`
  starts out believing cooked. Said plainly rather than papered over,
  since pretending to report the console is the failure being undone.
- The descriptor is opened `O_CLOEXEC`, so a child started by a shell
  in raw mode does not inherit a consctl it knows nothing about. The
  parent keeps its own, so the shell stays raw.

`getpass()` now **saves and restores** instead of "off then on". The
old `tty_echoon()` cooked the console unconditionally, which would
have quietly ended a caller's raw mode the first time anything asked
for a password.

`tcsetattr` reduces the request to that one bit: **raw if either
`ICANON` or `ECHO` is being cleared.** When only `ECHO` is wanted off —
a password prompt asking for cooked input with no echo — raw is the
closer of the two available answers, because echoing a password is the
worse failure. `VMIN`/`VTIME` have no equivalent and are ignored; raw
delivers each byte as it arrives, which is `VMIN=1 VTIME=0`.

**Two tests, and they ask different things.**
`sys/lib/tests/rawmode-test.c` runs on 9front and asks the real
question: set raw, then **read the state back** and check the bits
asked for are clear. Not "did tcsetattr return 0" — the broken version
returned 0 too, which is exactly how this survived. Its section 5 is
the end-to-end proof (a keystroke arriving before Enter) and needs a
human, so it sits behind `$APEXP_RAWTEST_KEYS`; sections 3 and 4
separate the fixed library from the old one with no keystrokes at all.

`sys/lib/tests/tty-xcheck.c` is a **host** program in the `*-xcheck`
family: it links `tty.c` with counting fakes for open/write/close and
asserts the contract — that a redundant request is nothing-to-do
rather than failure, that the return value is the previous state, that
a consctl which will not open leaves the state cooked rather than
half-set, and that the cooked path *closes* the descriptor. None of
those is comfortable to provoke on a live console. It needs
`-I ttystub`, two three-line headers, because the real `lib.h` has no
include guard and pulls `<ureg.h>`.

**What this opens, and what it does not.** readline emits VT100 cursor
and erase sequences, so raw mode alone is not a terminal — it wants an
emulator and a termcap entry (`sys/lib/ape/termcap` is present). The
deeper limit is unchanged: **Plan 9 has no PTYs**, so `tcsetpgrp`,
job control and a controlling terminal stay out of reach, and
`vts`'s own man page lists the same gap.

### process/ — a failed execve destroyed the caller

POSIX is unusually blunt about this: *"If the exec function returns to
the calling process image, an error has occurred; ... the process image
is unchanged."* libap's `execve` did the opposite. Before `_EXEC` was so
much as attempted it had

- run `_RFORK(RFCENVG)`, which creates an **empty** environment group
  (the `C` is *clear*; `RFENVG` is the one that copies), so the caller
  had no environment left;
- rewritten `/env/_fdinfo` and `/env/_sighdlr`;
- **closed every `FD_CLOEXEC` descriptor**, zeroing its `_fdinfo` entry.

None of that can be undone, so a caller that got control back was a
different process from the one that made the call.

**What it cost: Tcl's `exec-10.20.1` and `exec-10.21.1`.**

	exec ~non_existent_user/foo/bar
	  wanted: couldn't execute "~non_existent_user/foo/bar":
		  no such file or directory
	  got:    TclpCreateProcess: unable to write to errPipeOut

`TclpCreateProcess` forks, execs, and on failure writes the reason down
an error pipe for the parent. That pipe is close-on-exec **because its
closing is how the parent tells a successful exec from a failed one** --
EOF means the exec took. So libap had already closed it, the child's
`write` got EBADF, and `Tcl_Panic` fired. The actual error, which is the
only thing the test is asking about, was never sent.

**The fix is a preflight.** `execve` now opens the file with `OEXEC`
before touching anything, and returns `-1` with that errno if the open
fails. This is the same question Plan 9's own exec asks -- `namec(file,
Aopen, OEXEC, 0)` -- of the same namespace, so a missing file, a
directory, a file without execute permission and an unreachable path all
fail here for free. The `FD_CLOEXEC` closes also moved from the first
loop to immediately before `_EXEC`: they cannot be avoided (Plan 9 has
no close-on-exec for a descriptor not opened `OCEXEC`, and
`fcntl(F_SETFD)` cannot add it afterwards), so the only thing available
is to do them as late as possible.

**Not a guarantee, and worth saying rather than implying.** An exec can
still fail *after* a successful open -- a bad binary format, or the file
changing underneath -- and that case is exactly as destructive as the
whole function used to be. What the preflight buys is that the
overwhelmingly common failure, "no such file", is free.

**`_execpath` already did this and it was not enough**, which is the
part worth remembering. It checks each PATH candidate with
`access(X_OK)` before exec'ing it, and its comment said why. But it only
checks *when it searches*: a name containing `/` is used as given, with
no search and no check -- and `~non_existent_user/foo/bar` is such a
name. A guard placed at the call site covers the call sites it knows
about.

`sys/lib/tests/execfail-test.c` asks all of it without Tcl in the way.
**Section 5 is the control and is not optional**: "stop closing
close-on-exec descriptors" passes every other section and breaks
`FD_CLOEXEC` for every program in the tree, Tcl included -- its parent
would wait for an EOF that never came. It checks a *successful* exec
still closes them, through the same pipe-EOF mechanism Tcl uses.
`_execmark()` is the library version marker, the same idiom as
`_sock_listenmark()` and for the same reason: `pcc -o x x.c` links
against the installed library, so the test declares it `extern` and an
old libap fails to **link** rather than passing quietly.

### fcntl/, unistd/ — O_APPEND, and create() that empties a file

Tcl's `exec-19.1` appends to one file from four shells at once and
checks the size. It wants 26 and gets 24. Its own comment says what it
is for: *"Check that no bytes have got lost through mixups with
overlapping appends."*

**Plan 9 has no `O_APPEND`.** 9P's `Twrite` carries an explicit offset;
there is no write-at-the-end request for an ordinary file. libap
emulates it with `_SEEK(fd, 0, 2)` in `fcntl/open.c` once at open, and
again in `unistd/write.c` before every write. That is **two calls with a
window between them**, so two processes can both seek to N and both
write at N. `exec-19.1` puts a `sleep 1` between echoes, which makes
four shells wake on the same second boundary -- the collision is the
thing it is provoking.

**The size alone cannot say which bug it is**, which is why
`sys/lib/tests/append-test.c` exists rather than a second reading of the
test: 24 is equally consistent with the file being truncated at open
(losing the two seeded bytes) and with one two-byte `echo` being lost.
Sections 2 and 3 ask those separately, and section 3 uses 256 rounds
rather than three, because a clean run with a handful of writes means
"they never overlapped" just as readily as "they cannot overlap" -- *a
negative result with two explanations is not a result.*

Plan 9's one atomic append is `DMAPPEND`, a permanent mode bit on the **file**, for every
other program and every later open. That is not what `O_APPEND` means, and for a long time
this section ended there: "not fixed, and cannot be".

**0.8: those who append take turns** (`unistd/_append.c`). *One write cannot be made atomic, but
our own writers can wait for each other.* The lock is a file in `#s`, named after the file's
`qid.path`, created with `OEXCL|ORCLOSE`: it is the kernel's, so it is the same in every
name space, costs no 9P and goes when its owner dies. Things to know:

- Signals are held back while we have it. A handler may append to the same file, or
  `longjmp()` away.
- Who cannot get it in about a second (up to ten, by the kernel's clock) writes without, as
  everybody did before. So does a file that is not a file server's (`#M`), and one with
  `DMAPPEND`, whose server does it.
- **It holds off nobody else**: rc's `>>`, a native program, another machine on the same
  file server.
- Cost under emulation: 0.26 ms an append, a plain write 0.006.
- `pwrite()` ignores `O_APPEND` now, as POSIX says; it moved the descriptor's position.

**The test then found a second bug, one time in ten on a busy machine**: a whole writer's lines
were gone. `open()` with `O_CREAT` looked whether the file was there and if not called
`create()`, and *create() of a file that exists empties it*. So the one who came second
destroyed what the first had written, and with `O_EXCL` both had the file: 16 of 150 rounds
of `opencreat-test`. Every lock file and `mkstemp()` rest on that. `OEXCL` now, and look
again if it fails. **An existence check followed by create() is always this bug here.**

**And a third, from bash**: with the lock no byte of four `echo ... >>f` loops was lost, and
150 of 400 lines were still in pieces. `__stdio_write` wrote the buffer and then what did not
go into it, *two write()s where musl has one writev()*, so every line of a line-buffered FILE
was its text and, separately, its newline. One write now if it fits: 0 of 400, and half the
system calls.

`append-test` on 386 with the library before: 476 to 680 of 2050 bytes lost, 110 to 167 of 256
lines damaged, in three runs of three; after: 0 in 10. amd64: 0 in 60, six at a time. Bell Labs'
kernel, 386: 0 failures, `opencreat-test` too. *A clean build of amd64 and 386 with all three
fixes: C 105 of 105 on both, C++ 12 of 12, the programs' tests 0.* Tcl's `exec-19.1`, which failed two times in three, passes.

### fcntl/ — record locks refused everything, and NetHack read it as "held"

`F_GETLK`/`F_SETLK`/`F_SETLKW` answered `EINVAL` unconditionally under a
`BUG: advisory locking not implemented` comment. NetHack 5.0's
`lock_file()` on `$VARDIR/perm` retries `F_SETLK` ten times on ANY
failure and then reports "Some other process has an unnatural grip" --
on a file nobody held, and `chmod 777` cannot help because the call
never looks at the file. *The stub-answers-FAILURE family*: a caller
cannot tell "no locks on this platform" from "somebody holds it".

**Now accepted and not enforced.** Plan 9 has no byte-range locks and
9P no lock message; `DMEXCL` is a different contract (refuses a second
OPEN, set on the file, mandatory for everyone). So SETLK/SETLKW return
0 and GETLK reports `F_UNLCK`, after the POSIX checks that need no lock
table (`l_type`, `l_whence`, `EBADF` for a lock the access mode does
not allow). **The cost**: two processes relying on the lock for mutual
exclusion get none. `APEXP_FCNTLLOCK=strict` restores `EINVAL`, the
`APEXP_STATVFS` idiom.

**A second fault in the same arm**: the third argument was fetched as
`int` for every command, and for these three it is a `struct flock *`,
so amd64 kept the low 32 bits of the address. Harmless only while
nothing read it.

Instruments: `sys/lib/tests/fcntllock-test.c` (two runs, `_fcntllockmark`;
15/15 on glibc with `-DHOSTCHECK`), and a host harness that extracts
`fcntllock()` from the real file by marker -- 0 failures, and **8** with
the strict branch forced on, which is the old behaviour.

### process/ — posix_spawn honours file actions

`sys/src/ape/lib/ap/process/posix_spawn.c` was fork+exec with every file
action and attribute discarded — `posix_spawn_file_actions_adddup2()` and
friends returned 0 and did nothing, so the child just inherited the parent's
descriptors. Undetectable by the caller: gnulib's `spawn-pipe.c` wires its
pipe to the child purely through `adddup2`, and would have got a child on the
wrong fds with no error anywhere.

Now: actions are recorded in a growable array hung off
`posix_spawn_file_actions_t.__actions`, replayed in the child between fork
and exec, with `SETSID`/`SETPGROUP`/`SETSIGDEF`/`SETSIGMASK` applied first.
Setup failures come back to the caller as the return value through a
close-on-exec report pipe. `RESETIDS` and the scheduling flags are stored and
returned faithfully but ignored — Plan 9 has no POSIX scheduler.

The old file declared its own `typedef void posix_spawnattr_t;` rather than
including `<spawn.h>`; it worked only because every use was through a
pointer. Covered by `sys/lib/tests/posix-spawn-test.c`.

Missing before, and the reason gnulib's own spawn replacement got pulled in:
`posix_spawnattr_setsigdefault`/`getsigdefault`, `setpgroup`/`getpgroup`,
`setschedparam`/`setschedpolicy` and their getters were declared in
`spawn.h` but undefined in libap. **Do not build gnulib's `spawn*.c` into the
shared archive** — gnulib's `posix_spawnattr_t` has glibc's `_sd`/`_ss`
members and does not compile against APE's `<spawn.h>`.

`execute.c` and `spawn-pipe.c` *are* built, and are the reason libap's
implementation has to be real rather than a stub: bison and m4 both link the
shared `libgnu.a` rather than a `lib/` of their own (`libbison.a` is two
objects, `main` and `yyerror`), and they reach `create_pipe_bidi` and
`execute`, which wire up a child entirely through file actions.

### aio/ — async I/O on pthreads

`sys/src/ape/lib/ap/aio/aio.c` — complete rewrite from Copilot-generated stub.

Bugs fixed vs original:
- `aio_suspend` deadlocked (waited on local cond never signalled by worker)
- `pthread_cond_timedwait` timeout was ignored (now properly used)
- `aio_fsync` was a NOP (now calls real `fsync(2)`)
- `aio_cancel` was missing (now implemented)
- Worker thread not detached (now created PTHREAD_CREATE_DETACHED)
- Missing `#include <pthread.h>`

`aio_suspend` relative→absolute conversion:
```c
clock_gettime(CLOCK_REALTIME, &deadline);
deadline.tv_sec  += ts->tv_sec;
deadline.tv_nsec += ts->tv_nsec;
if(deadline.tv_nsec >= 1000000000L) { deadline.tv_sec++; deadline.tv_nsec -= 1000000000L; }
```

#### Gay's strtod, round two: four bugs, three of them in the shared kit

`string/strtod-gay.c` is a correctly-rounded `strtod` on the Bigint kit
in `stdio/_fconv.c`. **Still not in any mkfile.** Section 1 of
`strtod-xcheck` -- the seven strings Tcl's `expr` tests use, including
DBL_MAX, the value one ulp past it, and an 18-digit case -- is now
**7 of 7 exact**, where the shipping file gets 0 of 7. Section 2, the
200000 round-trips, is not clean and the reason is no longer arithmetic.

**Three of the four bugs were not in the new file at all, and all three
are one assumption**: Gay's code needs a 32-bit word and spells it
`long`, which is true under kencc and false under every LP64 compiler
-- so the kit was correct on Plan 9 *by accident* and wrong on the
build host the cross-check has to run on.

- **`typedef unsigned int ULong`** for the Bigint word. `Pack_32`,
  `n = k >> 5`, `k &= 0x1f` and `Storeinc`'s two `unsigned short`
  halves all assume it.
- **`typedef int Long`** for the borrow arithmetic in `_diff` and
  `quorem`. They write `borrow = y >> 16` and need an *arithmetic*
  shift of a negative 32-bit value; the subtraction happens in
  `unsigned int` and wraps, and a 32-bit `long` reinterprets that as
  the intended negative number while a 64-bit one converts it to a
  large positive and the shift yields `0xffff`. **Off by 0x10001 per
  word** -- which is exactly what a dumped `bd`/`bb` pair showed, and
  what made the 18-digit case 128 ulp out.
- **`Bcopy` copied `wds*sizeof(long)`** of an array whose element is
  `ULong`: twice as much as it should, off the end of the allocation.
- and **`fconv.h` had no include guard**, which only shows when
  something includes it twice.

`_dtoa.c` shares `quorem` and `Bcopy`, so it carried the same latent
hazards; none of this changes a byte of behaviour under kencc.

**The two bugs that were mine** are in the file's own header: the
correction loop's `j`, and Gay's sign-scan idiom, whose fall-through
switch inside `for(s = s00;;s++)` advances past the sign and then lets
the loop advance again, losing the first digit -- every negative number
came back at 0.44 of its size.

**What remains is two separate problems and they have been separated by
experiment rather than by reading.** Disabling the freelist -- `_Balloc`
always mallocs, `_Bfree` returns at once -- over the same 200000 inputs:

```
wrong  169725 -> 3656
spin       40 -> 2334
```

So **~98% of the errors are a Bigint lifetime bug**: something is freed
while still referenced, or freed twice, and the freelist hands it back.
The symptom in the failing cases is a *single corrupted nibble* on
inputs the parser gets exactly right when called on its own -- which is
what sent the search to state rather than to arithmetic in the first
place. The residue, 3656, is all near the bottom of the range
(2.1e-293 and neighbours) and mostly spins: the denormal arm does not
converge. Neither is the rounding logic.

**The freelist experiment is also the acceptance test for the fix**:
with the lifetime bug repaired, the counts with the freelist ON must
meet the counts with it OFF.

#### strtod finished: 0 of 199887 wrong, and the last two bugs were both `long`

`string/strtod.c` **is now Gay's parser** and the old one is gone.
`strtod-xcheck` against glibc, all four sections:

```
the seven strings Tcl's expr tests use     7 checked, 0 wrong   PASS
200000 round-trips through "%.17g"    199887 checked, 0 wrong   PASS
the powers of ten, 1e-320..1e308         629 checked, 0 wrong   PASS
values a naive parser still gets right    10 checked, 0 wrong   PASS
```

The file it replaced was wrong on **148018** of those 199887.

**The freelist was never the bug, and the experiment that said so was
still the right one.** Disabling `_Balloc`'s freelist took the failures
from 169725 to 3656, which was read as "a Bigint lifetime bug". It was
not: it was `ulp()` returning garbage, and the *damage* varied with
what the freelist handed back. **An experiment that isolates a variable
tells you the variable matters, not which way the causation runs** --
and the way to tell them apart was to keep instrumenting rather than to
act on the first reading.

Two bugs remained after that, and both were the `long` assumption again:

- **`ulp()`**. `(word0(a) & Exp_mask) - (P-1)*Exp_msk1` is
  `unsigned int` minus `int`, so it wraps; a 32-bit signed `L`
  reinterprets the wrap as the negative number that was meant, a
  64-bit one keeps `0xffe00000`, takes the `L > 0` arm and returns
  **-0x1p+1023 as the ulp of 2.1e-293**. Every value whose ulp is
  subnormal went through that, and the correction loop then chased its
  own tail: **169673 of the 169725 failures and every one of the spins
  were this single line.** `Long L;`.
- **The scale-up-by-2^53 dance** in the correction loop's underflow
  arm is guarded upstream by `#ifdef Sudden_Underflow`, which is for
  machines that *flush* to zero. IEEE has gradual underflow and takes
  the plain arm. Applying it anyway meant that for a subnormal --
  exponent field 0 -- `word0(rv) += P*Exp_msk1` makes the field exactly
  `P`, which is the very test the next line uses to decide the value
  underflowed. So every subnormal was rewritten to the smallest
  subnormal and then driven to zero. `1e-308` came out `0`. That was
  the last 52.

**Six bugs in all, and four were in the shared kit rather than in the
new file**: `ULong`, `Long` in `_diff`/`quorem`, `Bcopy`'s
`sizeof(long)`, and `_d2b` leaving `i` unset. Every one of them is the
same sentence -- *Gay's arithmetic needs a 32-bit word and says
`long'* -- and every one was correct under kencc and wrong under gcc,
which is why none had ever been seen and why the cross-check could not
run until they were fixed.

#### And _dtoa was broken too, in the shipping printf path

`_d2b`'s missing `i` is read by its **denormal** arm, `x[i-1]`, and
`_dtoa` calls `_d2b` for every conversion. `sys/lib/tests/dtoa-xcheck.c`
is the new host program that measures what mode 0 promises -- the
shortest string that reads back as the same double -- with the same
100000 values, before and after:

```
before:  99941 checked, 52 wrong   (subnormals printed as "?")
after:   99941 checked,  3 wrong   (all at 2^-1016 and below, 1 ulp)
```

**`?` is Gay's internal "cannot happen" marker**, and it was what this
system printed for a denormal. Nothing in the tree would have noticed:
there was no test that formatted one. AddressSanitizer with the
freelist disabled named the line in a single run, after the symptom --
*correct in isolation, one corrupted nibble in bulk* -- had already said
the fault was state rather than arithmetic.

**`strtof` and `strtold` are still the old algorithm**, the same
91-line file twice more, and still wrong in the same way.

#### strtof and strtold: one forwards, and one needed a real fix

**`strtold` forwards to `strtod`.** kencc has no extended precision --
`sub.c`'s `simplet()` maps `BDOUBLE|BLONG` to `types[TDOUBLE]`, so
`long double` IS `double` on every architecture here, which is the same
fact perl's `config.h` had to be corrected to admit. The file it
replaced was a third copy of the old parser, with the same bug as the
other two. On this platform forwarding is not a shortcut, it is what
the function means; and three copies of a parser is three places for
the next bug to live.

**`strtof` looked like the same one-liner and was not.** The obvious
`(float)strtod(s)` rounds twice -- decimal to 53 bits, then 53 to 24 --
and that is not the same operation as rounding once to 24. When the
correctly rounded double lands exactly on a midpoint between two
floats, the narrowing has no tie-break left and falls back on
round-half-to-even, which is right only by luck.

**The question was settled by measurement, not by argument.**
`sys/lib/tests/strtof-xcheck.c`, against glibc:

```
1. 200000 float round-trips through "%.9g"    0 wrong
2. 200000 random 17-digit decimals            0 wrong
3. the powers of ten, 1e-50..1e40             0 wrong
4. the edges of the float range               1 wrong
5. decimals BUILT to sit on a float midpoint  12709 of 39694 wrong
```

Sections 1 to 3 say ordinary use never notices. **Section 5 is the
point of the file**: for a float `f` the midpoint `M` between it and
the next float up is exactly representable as a double and its decimal
expansion is finite, so `M` and `M` with a digit appended can both be
written exactly -- and a third of those come out wrong. A sweep that
only drew random numbers would have reported this as correct.

Section 4's single failure was the same thing at the top end:
`3.4028235677973366e+38` is below the overflow boundary and must give
FLT_MAX; it gave infinity, because the boundary is itself a midpoint.

**The fix asks strtod a question it already knows the answer to.** The
correction loop holds the decimal as an exact Bigint, so
`_strtod_cmp()` returns the nearest double *and* which side of it the
decimal lay (`decimalcmp` does one more exact scaled comparison at the
end; the floating-point fast paths are skipped when the comparison is
wanted, since they never build the Bigint). If the double is a float
midpoint and the decimal was not on it, one `nextafter` in the right
direction moves it off the tie before the narrowing. If the decimal
*was* the midpoint, the tie is real and half-to-even is correct, so
nothing is done.

**The nudge is conditional on being exactly on a midpoint, and that is
not fussiness**: a double one ulp away from a midpoint would be moved
*onto* one by an unconditional nudge, turning a decided case into a
tie. `floatmidpoint()` asks by averaging the two floats that bracket
the double -- exact, and still right in the subnormal range where a
float's step is a fixed 2^-149 and the bit-pattern argument does not
hold.

After it: **all five sections 0 wrong**, and `strtod-xcheck` and
`dtoa-xcheck` are unchanged, which is the check that the plumbing added
to `strtod` cost nothing.

*(One guard worth naming: `retfree` is also reached from the overflow
and underflow exits, where the result is an infinity or a zero and
`_d2b` has nothing to take apart. The comparison is computed only for
a finite non-zero result -- and no caller needs it otherwise, since
neither an infinity nor a zero is a midpoint between floats.)*

#### The first Plan 9 build broke, and it found a lie in float_arch.h

```
.../string/../include/fconv.h:55 not a function
.../string/../include/fconv.h:55 syntax error, last name: one
```

Line 55 is Gay's deliberate trap -- *"Exactly one of IEEE_8087,
IEEE_MC68k, VAX, or IBM should be defined."* -- a sentence that is a
syntax error unless the `#if` above it is satisfied. So none of the
four was defined while compiling `strtof.c`, and `strtod.c` next to it
compiled fine.

**The difference was include order, and the reason is a macro gate.**
`amd64/include/ape/float_arch.h` defines `IEEE_8087` only under
`#ifdef _RESEARCH_SOURCE`, and `fconv.h` defines `_RESEARCH_SOURCE`
itself immediately before pulling `<float.h>`. `strtod.c` includes
`fconv.h` first, so that works. `strtof.c` included `<stdlib.h>`,
`<math.h>`, `<float.h>` and `<errno.h>` first out of habit, `float.h`
set its own `__FLOAT` guard with `IEEE_8087` undefined, and fconv.h's
later `#include <float.h>` was a no-op. **`fconv.h` first is
load-bearing in any file that uses it**, and it says so now.

**And two lines below IEEE_8087 sat `#define Sudden_Underflow 1`.**

That tells Gay's code the machine FLUSHES denormals to zero. **It does
not.** `arch/amd64/fenv.s` loads MXCSR `0x1f80` for the default
environment -- all exceptions masked, round to nearest, and bit 15
(FTZ) and bit 6 (DAZ) both **clear**. Underflow on amd64 under APExp is
gradual.

It is not cosmetic. `_d2b` has two arms: under `Sudden_Underflow` it
reports `*bits = P - k` for everything and has no denormal case at all.
So on Plan 9, strtod's correction loop was being told that subnormal
inputs carry 53 significand bits, and `_dtoa` was printing them on the
same assumption -- while every measurement in `strtod-xcheck`,
`strtof-xcheck` and `dtoa-xcheck` was made on the build host, where no
`float_arch.h` is in sight and the macro was never defined. **The two
configurations were different, and only one of them had been
measured.** They are the same one now.

The claim is stock APE's, inherited from a Plan 9 that did flush.
**Seven other architectures still carry it and none has been checked**
-- this is a statement about one machine's floating-point environment,
so it is a probe rather than a library rule, and only the machine that
was looked at is changed.

*(Also from that build: kencc's `used and not set: bd bb bs delta`. It
is right -- `retfree` frees all four and is reachable from the overflow
and underflow exits before the loop has run. `Bfree(0)` is a no-op by
design, so they are initialised to 0.)*

#### `2^1023` is not a power of two, and every subnormal from ldexp was wrong

The `machexp` probe answered in one run, and it did not say what was
predicted. `MakeHighPrecisionDouble` had the right answer in hand:

```
APEXP MakeHighPrecisionDouble: numSigDigs=17 exponent=292 | maxDigits=308 minDigits=-324 log2FLT_RADIX=1 mantBits=53
APEXP   Pow10TimesFrExp(292) -> 0.99999999999999967 machexp=1024 | limit 1024
APEXP   SafeLdExp -> 2041.9999999999993
APEXP   after two RefineApproximation -> Infinity
```

Every constant is right, `machexp` is **1024** against a limit of 1024,
so neither overflow test fires -- and then `SafeLdExp`, which is
`ldexp`, which is `scalbn`, turns `0.99999999999999967 x 2^1024` into
**2042**.

`math/scalbn.c`:

```c
	if (n > 1023) {
		y *= 2^1023 ;
```

**`2^1023` is `2 XOR 1023` -- an integer bitwise exclusive-or, 1021.**
musl writes `0x1p1023`, a C99 hex float; someone read the `p` as
"power of" and wrote it out with a caret. It compiles without a
murmur, because both operands are integers, and multiplies by 1021.
The observed factor was 2042 = 1021 x 2, the second 2 being scalbn's
own `u.f` for the leftover exponent. `scalbnf.c` had the same thing
with 127, where `2 XOR 127` is 125.

**This is not a compiler bug.** 89 other files under `math/` use
`0x1p...` literals and are fine, so kencc's hex floats work. These two
were mistyped, not miscompiled -- and `^` on two doubles would not
compile at all, which is why the mistake could only survive where both
operands happened to be integers.

**It was never only Tcl's six tests.** Replicating the old code beside
the new -- cheaper than a rebuild, and this tree's rule for asking
whether a fix was needed -- `ldexp-test` fails **13** checks on it:

```
52 of 2098 double exponents wrong, first at e=-1074
23 of  277 float exponents wrong, first at e=-149
scalbn(1.0, -1074) = -2.2693e-13     (a NEGATIVE number, from +1.0)
scalbn(1.0, 1024)  = 2042            (should be infinity)
```

**Every subnormal that any program reached through `ldexp` or
`scalbn` was wrong, and some had the wrong sign.** The two arms are
only entered when `|n|` exceeds what one multiplication can do -- above
1023, or below -1022, which is exactly the subnormal range -- so
ordinary use never went near them.

#### And the host cross-check had already passed scalbn

That is the part worth keeping. `scalbn` was swept against glibc's over
**299876 values and reported 0 wrong** two rounds ago, in the same
program that cleared `frexp`. The sweep drew its exponent from
`rand()%200 - 100`.

**It never once entered the branch that was wrong.** *A check that
cannot fail is not a check* -- this file's own rule -- and a sweep that
cannot reach a branch has not tested it. The window looked generous
and was chosen without asking what the code does differently outside
it.

`sys/lib/tests/ldexp-test.c` is the replacement, and every section is
bounded by the format's own limits rather than by a comfortable
window: all 2098 double exponents from the smallest subnormal to the
largest power of two, all 277 float ones, both multi-step arms, and
overflow and underflow at both ends. The expected values are built
from IEEE bit patterns, never from `ldexp` itself, because a test that
asks the unit under test for its own answer cannot fail either. 0
failures on glibc, 13 on the old code.

**Prediction for the next suite run**: `expr` 5 and `expr-old-37.21`
go, so `Failed` 64 -> 58. `binary-53.25`/`53.26` -- "a double one ulp
past the float range must round to infinity" -- are the same shape and
may go with them, which would make it 56. **What would refute it**: any
of the six staying, which would mean `RefineApproximation` has a
second fault behind this one; or a count below 56, which would mean
something else in the suite was also reaching a subnormal through
`ldexp` and nobody had connected it.

#### FLT_MAX was not FLT_MAX, and the probe named it in one run

`binfloat-test` was written with four suspects listed -- `fabs`,
`ldexp(1.0,103)`, the `INFINITY` macro and the plain cast -- because a
failing test cannot tell them apart. The run:

```
  note FLT_MAX         = 3.4028234999999998e+38
  note threshold       = 3.4028235714120479e+38
  PASS  fabs, ldexp(1.0,103), INFINITY, and the plain cast
  FAIL  dvalue is above the overflow threshold TOO
  FAIL  binary format R of that double is +Inf
```

**The real FLT_MAX is 3.4028234663852886e+38.** APE's was about 3.4e30
too big, so the boundary Tcl computes -- `FLT_MAX + 2^103` -- sat
*above* the value `binary-53.25` feeds it, and `binary format R` wrote
FLT_MAX where it had to write +Inf.

**The cause is one missing letter.** C says `FLT_MAX`, `FLT_MIN` and
`FLT_EPSILON` have type **float**; `float_arch.h` wrote them with no
`F` suffix:

```c
#define FLT_MAX		3.40282347e+38
```

so each was a *double* holding the nearest double to a rounded
decimal, rather than the float it names. With the suffix, even that
short spelling rounds to the right float and `(double) FLT_MAX` is
exact. They now carry the suffix and full precision both -- the suffix
alone leaves about half a digit of margin and there is no reason to
spend it.

**Every one of the four named suspects was innocent**, including the
one this file's own comment called "not an idle suspect". Listing them
and printing all four is what turned that into one run instead of four.

**And the numbers alone could not have finished it.** A constant that
is wrong and a *header* that is the wrong file look identical from
outside -- the invariant that `/$objtype/include/ape` is searched
before `/sys/include/ape` is exactly this trap, and `deeppath-test`
has been caught by it before. So section 6 prints three things: a
`__APEXP_FLOAT_ARCH` marker saying which file was read, the
stringified macro saying what it contained, and `sizeof(FLT_MAX)`
saying whether it is a float at all. It also audits `FLT_MIN`,
`FLT_EPSILON`, `DBL_MAX`, `DBL_MIN` and `DBL_EPSILON` against bit
patterns while it is there.

*The comparisons use bit patterns rather than long decimal literals on
purpose: whether this compiler converts a 39-digit constant exactly is
a separate question, and a test that leaned on it would misreport if
the answer were no.*

**Prediction**: `binary-53.25` and `binary-53.26` go, `Failed` 56 ->
54, and `binfloat-test` reports 0 failures with the marker line saying
`THIS TREE`. **What would refute it**: the marker saying *not* this
tree, which would mean the header being read is not the one that was
edited and the whole diagnosis is about the wrong file.

### signal/ — `tar cf` dies in note delivery, and the ratrace names where

`getprogname` is CONFIRMED by the same screenshot that produced this:
`tar cf /tmp/t.tar /tmp/h` now prints

```
tar: Removing leading `/' from member names
```

where before the fix the same diagnostic came out as `: ...`. gnulib's
`error()` reaches `getprogname()`, so that one line certifies the whole
chain — `_callmain` sets `argv0`, `getprogname()` takes its basename,
and `tar:` rather than `/bin/tar:` says the basename half works too.

**And then tar dies:**

```
tar 2288: suicide: bad address in notify
```

**This is not the extraction bug.** The recorded diagnosis — *tar's
first read of the archive yields no block* — was measured on `tar tf`.
This is `tar cf`, a different code path, and a crash rather than a
wrong answer. They may share a cause and they may not; nothing measured
so far connects them, so they are two entries until something does.

#### What the trace says, and what it does not

`ratrace -c tar cf /tmp/t.tar /tmp/h` (270 lines, `tmp/rt.out` on
`main`) is completely ordinary up to its last line:

```
2292 tar Notify   2827ff 0x292f63 = 0
...
2292 tar Open     0x7fffffffefa6/"/tmp/t.tar" 0x11 = 4
2292 tar Fstat    4 ... = 72
2292 tar Open     0x42c518/"/adm/users" 0x0 = 5
2292 tar Pread    5 ... = 139
2292 tar Pwrite   2 "t" ... "a" ... "r" ... ":" ...      (the message, a byte at a time)
2292 tar Brk      0x47d0c0 = 0
2292 tar Stat     0x7ffffffdd8c0/"/tmp/h" 0x478400 115 = 68
```

and stops. **Every call succeeds, including the last.** So the fault is
in user code after `Stat` returned, not in a system call, and `ratrace`
cannot see notes — it traces syscalls, and note delivery is not one.

Two facts fall out of this that are worth keeping:

- **`suicide: bad address in notify` is a SECOND failure standing on a
  first.** The kernel only enters `notify()` because a note was already
  posted, and the only thing that posts a note to a process doing
  nothing unusual is a trap — a fault in tar. The suicide message
  *replaces* the note text we actually want (`sys: trap: fault
  read addr=0x... pc=0x...`), which is why this trace names nothing.
- **The handler registered is `0x292f63`**, from the one `Notify` call
  (`_envsetup.c:151`, `_NOTIFY(_notehandler)`). Whether that address is
  `_notehandler` at all, and whether its low bits matter to this
  kernel, are both questions `nm` answers in a second on the VM. Do not
  reason about the kernel's exact test from memory — 9front's source is
  not in this tree and was not reachable from here.

#### The two probes, in order — and the first one answered in one run

1. **`nohandle=1 tar cf /tmp/t.tar /tmp/h`.** `_envsetup` scans `/env`
   and skips `_NOTIFY(_notehandler)` entirely when it finds a variable
   named `nohandle` (the value is not read). With no handler installed
   the kernel takes the default action and **prints the note itself**.
   It did:

   ```
   tar 2459: suicide: sys: trap: fault write addr=0x7ffffeffefc8 pc=0x247ba3
   ```

2. **`acid` on a Broken process.** All three dead tars were still in
   `/proc` — `pexit` keeps the image — and `lstk()` printed one frame
   over and over:

   ```
   strerror(n=0x14)+0x19  .../external/gnulib/strerror.c:52
   strerror(n=0x14)+0x1e  .../external/gnulib/strerror.c:56
   strerror(n=0x14)+0x1e  .../external/gnulib/strerror.c:56
   ...
   ```

**`nm` for the handler address was the wrong question and is closed.**
The faulting address is `0x7ffffeffefc8`, about 16MB below the top of
the stack: tar had *run out of stack*. So `suicide: bad address in
notify` was never about the handler at all — the kernel could not push
the note frame onto an exhausted stack, which is precisely what that
message is for. **A crash whose own error message is about the crash
reporting machinery is reporting the second failure, not the first**,
and the way past it is to take the machinery out (`nohandle`) rather
than to investigate it.

#### gnulib's `strerror` called itself, and it was every GNU program

`strerror.c:52` is `msg = strerror (n);`, and it is *meant* to be the
system's. gnulib arranges that with one macro in its **generated**
`string.h` — `#define strerror rpl_strerror` — so that

```c
char *
strerror (int n)
#undef strerror
{
  ...
  msg = strerror (n);
```

defines `rpl_strerror`, and the `#undef` between the declarator and the
body makes the inner call reach the real one. **The whole mechanism is
that macro.**

**Nothing generates those headers here.** `sys/src/external/gnulib`
holds `string.in.h` and no `string.h`, so `<string.h>` was APE's, the
macro did not exist, the function defined the plain `strerror`, and
line 52 was a call to itself. No warning: it is a legal recursive call.

`n=0x14` is **20, ENOENT** in APE's `errno.h`. tar reached an ENOENT,
called `error (0, errno, ...)`, and `error.c:203` reached `strerror`.

**It was never tar's, and it was never one program.** `strerror.$O` was
in `libgnu.a`, which is on the link line of every GNU package in this
tree — tar, sed, awk, grep, m4, gettext, diff, patch, bison — and
`error (0, errno, ...)` is gnulib's standard way for all of them to
report a failed system call. **Every one of them died on its first
one**, and died with a stack fault rather than a message, which is why
it read as a different bug each time it was met.

#### Why no link error said so

`sys/src/ape/cmd/gnulib/README` rule 1 has always been *never add a
module that libap already provides*, and libap provides `strerror`
(`string/strerror.c`, complete, and with an `EPLAN9` arm that returns
Plan 9's own `errstr` — so dropping gnulib's **improves** diagnostics
rather than costing anything). The reason that rule did not fire is
worth keeping: **libap's is an archive member the linker never had a
reason to pull.** gnulib's definition satisfied the symbol first, so
`ar` saw no duplicate and the link was clean. *A module libap already
provides is a problem whether or not the linker says so.*

The fix is one line out of OFILES. `strerror-override.$O` stays: it is
now unreferenced, but it is the companion of `strerror_r.c`, which is
how gnulib's `strerror_r` would be supplied if a package ever wants it.

#### The sweep, because one instance of a mechanism is never the question

The idiom is a definition of NAME immediately followed by `#undef NAME`.
Across `sys/src/external/gnulib` it appears in **34 places in 24
files**; **exactly one of them, `strerror.c`, was in OFILES.** The
command is in the README's rule 6 so the check can be repeated when
OFILES grows — which is the point, since the next module added could
be `fcntl`, `readdir`, `access` or `raise` and would fail the same
silent way.

#### `strerror-test.c`, and why the usual build command would have passed

`sys/lib/tests/strerror-test.c` reproduces it, and it **must be linked
against `libgnu.a`**:

```
pcc -o strerror-test strerror-test.c $home/APExp/$objtype/lib/ape/libgnu.a
```

A test built the ordinary way links `libap.a` alone and would have
passed against the broken tree, proving nothing — *reproduce the call
the failing code makes, not the outcome it wants*. Section 1 either
returns or kills the process, so there is no failing answer it can
print; every section therefore flushes a marker **before** the call, and
the last line on the screen names the call that did not come back. It
passes on glibc, which says the test is right rather than that the tree
is.

#### What this does not explain

**`tar tf` is still open and is still a separate bug.** That one
returns a wrong answer (`This does not look like a tar archive`, first
read yields no block) rather than crashing, and its messages come out
of `error (0, 0, ...)` — errnum zero, so `strerror` is never reached.
Consistent with this finding, unified by nothing. Do not assume.

**Prediction**: after `mk distclean; mk install` — a full one, because
`libgnu.a` changing has to reach every GNU binary already linked
against it — `tar cf /tmp/t.tar /tmp/h` completes silently apart from
the "Removing leading /" note, and `strerror-test` reports 0 failures.
**Refuted if** `tar cf` still faults. **And the useful third outcome**:
if `tar cf` works but `tar tf` on the archive it just wrote still says
`does not look like a tar archive`, the read bug is confirmed
independent of this one — which is the question the last two rounds
could not reach because tar never finished writing an archive.

### The strerror fix is CONFIRMED, and the tar read bug is now proven separate

Both halves of the prediction came back, and so did the third outcome
that was the point of writing it down.

```
$ tar cf /tmp/t.tar /tmp/h
tar: Removing leading `/' from member names
$ tar tf /tmp/t.tar
tmp/h
tar: Skipping to next header
tar: Exiting with failure status due to previous errors
```

- **`tar cf` completes.** No fault, no `suicide`. gnulib's
  self-recursive `strerror` was the whole of that crash.
- **`strerror-test` reports 0 failures**, linked against `libgnu.a`,
  every section — including section 1, whose only possible failure was
  to kill the process.
- **And `tar tf` on the archive tar just wrote fails.** That is the
  third outcome: the read bug is **CONFIRMED independent** of
  `strerror`, which the last two rounds could not establish because tar
  never finished writing an archive to try.

#### What the new symptom says, and what it retires

**It is not the same failure as the original archive.** That one said
`This does not look like a tar archive` and `A lone zero block at 580`.
This one **lists `tmp/h` correctly** and then fails. So:

- the first header parsed, **and its checksum verified** — tar does not
  print a member name it has not accepted;
- `list.c:294` prints `Skipping to next header` **only when the
  previous status was `HEADER_STILL_OK`**, so the failure is on the
  *second* `read_header`: a block that is neither a valid header nor
  all zeros.

**So the recorded conclusion "tar's FIRST read of the archive yields no
block" is about that archive, and does not generalise.** Here the first
read plainly yields a block. Whether the two failures share a cause is
open; nothing measured connects them, and assuming it would put the
next round on the wrong file.

For a one-file archive there is nothing between the member and the
end-of-archive zero blocks, so exactly one of two things is true and
they need completely different fixes:

- **(a) the archive is malformed** — tar's WRITE path is broken and the
  read is correctly refusing garbage;
- **(b) the archive is fine** — tar's READ path is broken, most likely
  in how far it advances past the member's data. Landing one block
  short would make it read the file's own contents as a header, which
  is exactly this symptom.

#### `tarhdr-probe.c`, and the reference output to compare against

`sys/lib/tests/tarhdr-probe.c` prints what is in a tar file block by
block — every header field as raw bytes, the size and checksum decoded,
the computed checksum beside the stored one, where the data blocks are,
and where the zero blocks start. **It asserts nothing**; it is a probe,
and anything it could assert would be an assertion about GNU tar's
format rather than about this tree.

It decodes the octal fields with its own three-line loop rather than
tar's `from_header()`, deliberately: *a probe that reuses the code under
suspicion cannot clear it.*

Checked on the host against an archive made by a working tar, which is
what says whether the probe or the tree is wrong. That run is the
reference:

```
size   10240 bytes = 20 blocks of 512, remainder 0
block 0: member 1, ustar header
  name       [h\0\0...]
  size       [00000000006\0]
  chksum     [007724\0 ]
  magic      [ustar ]
  decoded size   = 6
  decoded chksum = 4052, computed = 4052  -- MATCH
  1 data block, so the next header belongs at block 2
    block 1 (the member's data):
      first 16 bytes: 68 65 6c 6c 6f 0a 00 00 ...
blocks 2..19: ALL ZERO (18 blocks)
```

Anything the 9front run says that this does not is the bug.

### readline wraps at 80 columns under rio, and the mechanism is already there

Turning `READLINE` on made bash redraw the input line, and a long
command now wraps in the wrong place. **libap already answers
`TIOCGWINSZ`** (`misc/ioctl.c`) and answers it the right way: `80x24`
by default, overridden by **`$COLUMNS`** and **`$LINES`**. Nothing under
rio sets either, so readline gets 80 while the window is whatever it
is.

```
export COLUMNS=136        # or whatever the window really is
```

fixes it, and it stays fixed: bash's `checkwinsize` re-asks through the
same ioctl, which reads the variable bash exported, so the two agree
rather than fighting.

**There is no better answer available under rio, and that is a fact
about rio rather than a gap here.** rio is graphical: a window is a
pixel rectangle (`/dev/wctl`), the font is proportional in general, and
there is no character grid to ask about and no `SIGWINCH` when the
window is resized. Computing columns would mean libc opening a font
file and measuring glyphs, which is not a libc's job and would still be
a guess for a proportional font.

**It joins arrow keys and colour on the list of things `vts` would
buy**, and it is the strongest of the three as an argument for it: vts
keeps a real character grid (`cells.c`), so it knows the answer exactly
and can set `$COLUMNS` per session. Same shape as the earlier finding
that the blocker for completion was never vts — this one genuinely is.

#### Would vts fix the columns and the wrapping? Partly, and they are two fixes

Asked directly, and worth answering from the source rather than the
shape of the question, because the two halves come apart.

**COLUMNS: yes, and exactly -- but vts has to be made to say it, and
its grid is a constant today.**

vts has what rio has not: a real character grid. `cells.h` carries
`rows`/`cols` and a `rows x cols` cell array, so there IS an exact
number to report. What is missing is two things, both small and
neither automatic:

- **The number is hardcoded.** `srv.c:488` and `srv.c:594` both call
  `session_init(s, name, 24, 80)`. So today vts would report a
  *correct* 80 rather than a *guessed* 80 -- no visible change.
  `cellbuf_resize()` exists (`cells.h:77`) and nothing calls it from a
  window-size path, so making the grid follow the rio window it draws
  into is the real work.
- **Nothing carries it to the shell.** The spawn in `session.c` is
  `rfork(RFPROC|RFFDG|RFNOTEG|RFENVG)` -- and `RFENVG` **copies** the
  environment, so the child gets a private one -- followed by
  `putenv("vts", ...)` and `putenv("prompt", ...)`. Two more `putenv`
  calls for `COLUMNS` and `LINES` is the whole of it at that end,
  because **libap's `TIOCGWINSZ` already reads exactly those two
  names**. That half is done.

**Resize still is not automatic, and cannot be made so in libap.** Plan
9 has no `SIGWINCH`. But vts owns both ends -- it knows when its grid
changed and it knows the shell's pid -- so it can post a note itself,
which is precisely what rio cannot do for us. *The difference is not
that vts can measure and rio cannot; it is that vts can TELL.*

**WRAPPING: that is `$TERM`, a different fix, and the bigger half.**

Correct width alone would not have fixed what was on the screen. The
line was garbled rather than merely wrapped in the wrong column, and
the reason is the terminal description:

```
dumb|dumb terminal:\
	:am:co#80:li#24:
```

That is the whole entry in `sys/lib/ape/termcap`. **No `ce`** (clear to
end of line), **no `up`**, **no `cm`** -- so readline has almost
nothing to redraw a changed line with and falls back to reprinting.
`terminal.c:584` also makes `dumb` one of three names that force
`_rl_term_isansi = 0`. And note `co#80` is hardcoded *in the termcap
entry*, a second place the 80 comes from.

**vts is what makes a real `$TERM` honest**, and that is the point
rather than which VT level it claims: the engine is **libvterm**,
upstream's full state machine, and `sys/lib/ape/termcap` already ships
`vt100|vt100-am` and `xterm` entries. Naming either one is then a
statement that is true, which is the only reason to make it -- *a
capability declared and not present is the same bug as one present and
not declared, from the other side.*

**Neither reaches bash until the fd question is fixed, and that comes
first.** `session.c:124` dups a **pipe** onto the shell's fd 0, so
`isatty(0)` is false and bash never starts readline at all; and the
spawn is a hardcoded `execl("/bin/rc", ...)`. So the order is:

1. bash under vts, on a `cons` bound to `/dev/cons` rather than a pipe;
2. a per-session `consctl`, so raw mode is per window;
3. `$TERM=vt100` (or `xterm`) -- this is the one that fixes the redraw;
4. vts's grid driven by its real window size, `cellbuf_resize()` wired
   to it;
5. `putenv("COLUMNS"/"LINES")` at spawn, and a note on resize.

Steps 1 and 2 are already on the list for tab completion. 3 to 5 are
what this question adds, and 3 is the one that changes what the screen
looks like.

#### The archive is MALFORMED: it is tar's WRITE path, and the data sits 8 bytes late

`tarhdr-probe` on `/tmp/t.tar` -- the archive tar itself had just
written -- settles (a) against (b) in one run:

```
size   10240 bytes = 20 blocks of 512, remainder 0
block 0: member 1, ustar header
  size       [00000000006\0]      decoded size   = 6
  chksum     [011250\0 ]          decoded chksum = 4776, computed = 4776  -- MATCH
  magic      [ustar ]
  1 data block, so the next header belongs at block 2
    block 1 (the member's data):
      first 16 bytes: 00 00 00 00 00 00 00 00 68 65 6c 6c 6f 0a 00 00
      as text:      "........hello..."
block 2: NOT a ustar header and NOT zero
      first 32 bytes: 00 ... 00 b6 01 00 00 cd 98 b4 6a 00 ...
block 3: NOT a ustar header and NOT zero
      first 32 bytes: 00 ... 00 b5 65 47 00 ...
blocks 4..19: ALL ZERO (16 blocks)
```

Against the host reference for the same one-file archive, where block 1
begins `68 65 6c 6c 6f 0a` at **offset 0** and blocks 2..19 are all
zero. Three things follow, and the first two are firm:

- **The header block is perfect** -- name, size, magic, typeflag, and
  the checksum recomputes. So tar's reader was right to accept it, and
  right to refuse what came next.
- **"hello\n" is 8 bytes into block 1.** The archive is malformed;
  tar's *write* path is the bug, and the reader is behaving correctly.
  This closes the (a)/(b) split.
- **Blocks 2 and 3 are not zero, and the bytes are not random.**
  `b6 01 00 00` is 0x1b6 = **0666**, and `cd 98 b4 6a` read
  little-endian is a plausible 2026 `time_t`. Those are the fields of a
  `struct stat`, not heap litter -- and on Plan 9 a fresh allocation
  comes from newly sbrk'd pages, which are **zero**, so every non-zero
  byte in there was *written* by something. That is a second question
  and it is recorded, not folded into the first.

#### The offset of the data IS a measurement, and it named a suspect

`create.c`'s `dump_regular_file()`:

```c
  blk = start_header (st);        /* record_start */
  finish_header (st, blk, ...);   /* set_next_block_after -> record_start + 1 */
  ...
  blk = find_next_block ();       /* record_start + 1 */
  count = blocking_read (fd, blk->buffer, bufsize);
```

so the file offset of the member's data is exactly
`1 * sizeof(union block)`. It came out **520**.

Every member of that union is an array of `char`, and gcc makes the
whole thing 512, so 520 would mean kencc pads one of them -- shifting
every block after the first, and a compiler question rather than a tar
one. **`sys/lib/tests/tarblock-probe.c` asks it directly**, printing
each member's size beside the host's answer.

**It must be built with tar's own flags** -- the command is in the file
-- because tar.h is reached through tar's include path and its
`config.h`, and a different `-I` order measures a different header.

**What each answer means, written down before the run:**

- **not 512: CONFIRMED.** The member printed as oversized is the one to
  look at, every archive this tar has written is malformed the same
  way, and it would explain the second symptom too, since the zero-fill
  in `dump_regular_file` and `write_eot` counts in `BLOCKSIZE` while
  the pointers step in `sizeof(union block)`.
- **512: REFUTED, and worth as much.** The union is innocent, the shift
  is in the copy loop or in what `read()` does with the buffer it is
  handed, and the next probe belongs there. *Do not go on believing the
  union.*

The host run of `tarblock-probe` is 0 disagreements and prints
`REFUTED` for gcc, which is what says the probe is right rather than
that the tree is.

## A descriptor arrived POISONED from an exec, and it was every APE program

**`select: -> -1, _startbuf fd=0 errno=13` after `_startbuf: EIO,
FD_BUFFEREDX fd=0 flags=42`.** One instrumented run, after three rounds
on vts and on bash, neither of which had anything to do with it.

`0x2A` is `FD_ISOPEN | FD_BUFFEREDX | FD_ISTTY`. bash's fd 0 was marked
**poisoned before bash had buffered anything**, and `read()` and
`select()` both answer EIO for that flag without going near the
descriptor.

**The chain, and none of it is exotic:**

- `apexp-sh` gives you an interactive bash. readline's `rl_getc()`
  calls `select()` on fd 0 for every keystroke, and libap's `select()`
  buffers anything it is asked to watch -- `_startbuf` forks a copy
  process and sets **`FD_BUFFERED`**.
- bash forks. **`fork()`'s child runs `_detachbuf()`**, which turns
  every `FD_BUFFERED` into **`FD_BUFFEREDX`** -- correctly, for that
  child: the shared segment is detached and the copy process belongs to
  the parent.
- the child execs. **`execve` writes the flags word VERBATIM into
  `/env/_fdinfo`** (`process/execve.c`), and the new image's
  `sfdinit()` applies it **verbatim**.

So any program started by an APE parent that had ever `select()`ed on a
descriptor inherited that descriptor **unreadable, permanently**.

**It only became reachable when `READLINE` was turned on in bash's
`config.h`**, because until then nothing in this tree ever asked
`select()` about a terminal. *A fix that makes a process reach code it
never reached before can expose anything on that path* -- the rule was
already written down from the `tcsetattr` round, and this is its next
instance.

**The fix is one line of masking and it goes in the CONSUMER.**
`sfdinit()` already scrubs `FD_ISTTY` and `FD_REGCHECKED|FD_ISREG` for
exactly this reason, with comments about per-process staleness; the
buffering flags are the third member of the same family and were the
one left in. They are not facts about a descriptor at all -- they say
*this process image has a copy process reading it into a shared
segment*, and `_EXEC` replaces the image. `fi->buf` is cleared with
them, being a pointer into a segment that no longer exists.

Deliberately **not** masked in `execve`'s writer: a child cannot trust
those bits whoever wrote them, including a `$_fdinfo` left by an older
libap, so the place that must not believe them is the place that reads
them.

`sys/lib/tests/bufexec-test.c` is the regression test -- pipe on fd 0,
`select()` to force buffering, then fork and exec itself and check that
the child's `select()` and `read()` reach the descriptor instead of
refusing. It calls `_fdinfomark()`, so it **will not link** against a
libap predating the fix; measuring the stale library by accident is
impossible. Fourth use of that idiom after `_sock_listenmark`,
`_execmark` and `_ttymark`.

### CONFIRMED on the rebuilt library, and the run measured the open problem too

```
bufexec-test
_fdinfomark = 1  (libap with the exec scrub)
PASS: fd 0 was usable when this test started
--- child, fd 0 inherited across exec ---
PASS: select() on an exec-inherited fd does not fail -- select returned 0, errno 0
PASS: read() on an exec-inherited fd does not fail with EIO -- read returned -1, errno 3
0 failures
```

`_fdinfomark = 1` says the INSTALLED library is the fixed one, and the
link would have failed rather than the test passing otherwise. Both
calls reach the descriptor instead of refusing: **the scrub is
measured.**

**And `errno 3` is `EWOULDBLOCK`** (`sys/include/ape/errno.h:15`), where
the same child on glibc reads all six seeded bytes. So the bytes were
not there -- which is the parent/copy-process competition below, in its
first sighting.

**But one non-blocking read at one instant cannot tell that from "they
had not arrived yet"**, so the test now carries a bounded PROBE that
waits and prints which. It asserts nothing, so it cannot go flaky.
**gcc caught the first version of that probe being worthless**: run
unconditionally, it found nothing on glibc *because the earlier read
had already taken all six*, and announced the loss -- a refutation
where there was a confirmation. It now runs only when the first read
came back empty. *A check whose negative result has two explanations is
not a check*, and checking a new test on the host first is what said
so, again.

### What it does NOT fix, recorded rather than assumed away

The test asserts the descriptor is **usable**, not that the bytes are
all there, and the difference is a real open problem: **the parent's
copy process is still alive and still reading the same open file.** On
an interactive shell that means bash's fd-0 copy process is sitting in
`_READ` on the terminal while a child runs, and the two compete for
keystrokes. `_detachbuf` in the forked child detaches the segment; it
does not stop the parent's reader.

That is inherent in `select()` being a copy process rather than a system
call, and it wants its own round. Asserting delivery in the test would
have been asserting something the design does not provide -- the
"invent semantics to make a test pass" shape.

### And an unchecked fork on the way

`_startbuf` did not test `_RFORK(RFFDG|RFPROC|RFNOWAIT)`. A failure
stored `-1` as the copy process's pid and the parent went straight to
`_RENDEZVOUS(&b->copypid, 0)` -- waiting for a process that was never
created, inside `read()` or `select()`, printing nothing. Fixed; found
while instrumenting, not measured.

### The other thing the reading turned up

`ioctl(FIONREAD)` stored `*(long*)arg` where the argument is an `int *`
on BSD, on Linux and in every caller here -- readline passes
`&chars_avail`, an `int` local -- so on amd64 it wrote **eight** bytes
and smashed the four beyond, whatever the compiler had put next in the
caller's frame. The store succeeds and nothing complains. Fixed;
recorded as found, not measured. Its ANSWER is still an approximation:
`st_size` is the bytes available only for a file that has a size, so for
a terminal, pipe or socket it says 0 always. Plan 9's `stat` on a pipe
does report what is queued, so a real answer exists for that case and
wants its own round.

## bash as /bin/sh dies out of memory, and select() is the lead

Recorded from a full rebuild with bash in place of dash as `/bin/sh`,
**not measured**:

```
sh 28439: warning: process exceeds 100 file descriptors
sh 28439: warning: process exceeds 200 file descriptors
sh 28439: Killed: Insufficient physical memory
mk: .../amd64/bin/ape/bison -y -d ... : exit status=rc 28429: sh 28439:
    Killed: Insufficient physical memory
```

**The descriptor warnings are the part worth keeping.** A shell running
build recipes has no business holding 200 descriptors, and the kernel
said so twice before the kill. That is a leak with a shape, not a
program that merely wanted more memory.

`plan9/_buf.c` is where to look, and there are two candidates. Both are
consequences of `select()` being a **copy process** here rather than a
system call, so both got newly reachable when `READLINE` was turned on
in bash's `config.h` -- nothing in this tree had asked `select()` about
much before that.

- **`_startbuf` leaves the descriptor open on purpose**: *"leave fd open
  in parent so system doesn't reuse it"*. Every descriptor a process
  ever selects on therefore stays open for the life of the process
  unless `close()` runs `_closebuf` on it, **and forks a copy process
  that stays alive too**. A shell that selects on a pipe per command
  accumulates one of each per command.
- **The shared segment is big.** `Muxseg` is
  `Lock + 3 ints + 2 fd_set + Muxbuf bufs[OPEN_MAX]`, `OPEN_MAX` is
  **256**, and each `Muxbuf` carries `data[PERFDMAX]` = `2*8192` =
  **16 KB**. So the segment `_SEGATTACH`es **about 4.2 MB**, per process
  that ever calls `select()`. *That is address space rather than
  resident memory* -- Plan 9 pages it in on demand, and `INITBUFS = 4`
  says only a few slots are expected to be touched -- so this is the
  weaker of the two and is written down to be excluded rather than
  assumed. It becomes the answer only if something touches many slots.

**The cheap test already exists and needs no new code.** `$APEXP_DEBUG`
prints one line per newly buffered descriptor:

```
select: buffered now fd=N flags=...
```

so running the failing build with `APEXP_DEBUG=1` and counting those
lines says directly whether the buffer count climbs with the descriptor
count. If it does, the leak is the first candidate and the fix is about
when `_closebuf` runs. If it does not, `select()` is exonerated and the
next question is bash's own descriptor handling.

*Back on dash for now. The goal is one shell rather than two, so this
is on the way rather than optional -- but it is a round of its own.*

## The copy process is a keystroke thief, and it has a workaround now

The competition recorded above stopped being theoretical. Under `vts`,
typing `echo $SHELL` reached the session as `hoLL`: vts's own trace
showed five `cons write (from viewer)` bytes, all five HANDED to the
shell and echoed one for one, and **the other six never arrived at
all**.

**The chain**: `apexp-sh` ends in `exec bash -l`; that bash is
interactive, so readline calls `select()` on fd 0; so libap forks a
copy process that reads the rio window's `/dev/cons` **continuously,
for as long as bash lives, whether or not bash wants the data**. While
`vtwin` runs in that window, vtwin's keyboard proc and that copy
process are both blocked reading the same console, and the kernel
wakes exactly one per keystroke.

*Not polling but reading* is the whole of it: `select()` here converts
"a descriptor this process may read later" into "a descriptor this
process is reading right now, always".

**It also outlives the image that made it.** `_killmuxsid` is an
**atexit** handler and `execve` never calls it, so `exec` does not
clear it; and `fork`'s child only `_detachbuf()`s its own view, since
the processes belong to the parent.

**Workaround, not a fix**: `./apexp-sh -r` gives the same environment
with **rc** as the launching shell. rc does not use `select()`, so
there is no copy process and no competition; `$SHELL` stays `bash`, so
a vts session still runs bash. It doubles as the control -- *if typing
works under `-r` and not under bash, the diagnosis is confirmed with
one variable changed.*

**The real fix is its own round** and is not small: either the copy
process reads only on demand, or a process gives up its copy processes
when it is not going to read (there is no `SIGTTIN` here to lean on),
or `execve` tears them down -- which would help a child but not this
case, where the thief is the living parent.

### CONFIRMED, and the partition is exact

`echo $SHELL` typed into vtwin. vts's log shows it received
`e c h $ S L`. Then `kill vtwin | rc`, and the launching bash's prompt
read:

```
$ o HEL
bash: o: command not found
```

**`o ␣ H E L`.** Six bytes plus five is eleven, no byte duplicated and
none lost: **the two readers PARTITION the input.** That is the
signature of two processes blocked in a read on the same file and
nothing else produces it -- a rendering fault would not conserve
bytes, and a dropped write would not deliver them somewhere else.

`ps` names them:

```
1778 Rendez bash    1779 Pread bash     apexp-sh's bash + its copy process
1867 Rendez bash    1868 Pread bash     a leftover pair
1919 Await  bash    1946 Pread bash     another leftover copy process
1964 Rendez bash    1965 Pread bash     the SESSION's shell + its own
```

**`Rendez` is a parent waiting in `_readbuf`; `Pread` is a copy process
inside `_READ` on the console.** Four of them, and only the 1964/1965
pair is legitimate. **Two pairs are leftovers from earlier runs** --
the same accumulation the `bash`-as-`/bin/sh` memory failure pointed
at, seen from the other side.

### The fix, designed here and NOT written in a hurry

`ap/plan9/_buf.c` is the most delicate file in libap and its history
is a list of races. So the design, with the hazards named, and the
code in its own round:

**Read ON DEMAND for a terminal, and only for a terminal.** Add a
`want` flag to `Muxbuf`. `_copyproc` waits for it before each `_READ`
instead of looping straight back; `_readbuf` and `select()` set it
when they actually want data, and it is **cleared on delivery**. One
outstanding read per request rather than a permanent one.

- *It fixes this case exactly*: bash's last read takes the newline,
  `want` clears, the copy process sleeps -- and it is asleep for the
  whole time bash sits in `wait()` while vtwin owns the console.
- *It is gated on `FD_ISTTY`* so pipes and sockets keep the greedy
  path. Tcl's suite drives those hard and there is no reason to
  re-measure it; a human types slowly, so a rendezvous per keystroke
  costs nothing.
- **The residue, stated rather than hidden**: a zero-timeout poll
  leaves one read outstanding, so a program that polls and then walks
  away can still take one keystroke. That is a bounded thief instead
  of an unbounded one, and going further means teaching `select()` to
  withdraw a request.
- **The hazard is deadlock**, and it is the reason this is not a
  five-minute change: the parent already rendezvouses on `datawait`
  for the copy process to fill the buffer, and adding a rendezvous the
  other way makes two, on the same pair of processes. Every arm has to
  be ordered so that "parent wants, copy is asleep" and "copy has
  data, parent is asleep" cannot both be believed at once.

**`execve` killing the copy processes is a separate, smaller fix** and
worth doing on its own terms -- after `_EXEC` the new image cannot
reach them -- but it does **not** cure this: the thief here is a
living parent that never exec'd.

### The fix, written

`Muxbuf` gains three fields, **appended after `data[]`** so every
existing offset is unchanged (`ondemand`, `want`, `readwait`);
`sizeof(Muxbuf)` still moves, so **`mk distclean` before `mk install`**.
`_bufmark()` is the version marker, so a test cannot link against the
old library and report a pass.

**The rule**: for `FD_ISTTY` buffers only, `_copyproc` sleeps at the
top of its loop unless `want` is set, and clears `want` the moment it
delivers. One outstanding read per request instead of one for ever.
Pipes and sockets keep the greedy path untouched -- Tcl's suite drives
those hard and there is no reason to re-measure them; a human types
slowly, so a rendezvous per keystroke costs nothing.

**`want` is STATE, not an event, and that is what makes the handshake
safe.** It is written and tested under `mux->lock`, so a request
arriving while the copy process is between its unlock and its
rendezvous is *seen* rather than lost -- the copy process simply does
not go to sleep. There is no window to miss.

**The deadlock this design could produce is "both asleep", and every
asking site prevents it the same way:** set `want` under the lock,
clear `readwait` under the same lock (so two callers cannot both try
to pair with one sleeper), release the lock, wake, and only then wait.
Three sites ask:

- `_readbuf`, in its empty-buffer branch, before setting `datawait`;
- `select()`, for every watched descriptor as it buffers them --
  **before `waitfresh`**, which would otherwise spin its 10ms against
  a copy process that is deliberately asleep and answer "not ready"
  for ever;
- `wantdata()` itself returns early when `b->n > 0 || b->eof`, so
  asking when the answer is already in hand cannot cause a read.

**An interrupted rendezvous falls through to the read** -- the old
greedy behaviour, which is the safe direction for a note arriving at
the wrong moment.

`_startbuf` resets all three on a recycled slot, for the reason the
`roomwait`/`datawait` note beside it already gives: a slot inheriting
`readwait` has a sleeper that died with the previous descriptor.

**The regression test is the partition itself**, and it is exact: type
`echo $SHELL` into vtwin, quit with `kill vtwin | rc`, and look at the
launching bash's prompt. **Eleven bytes must reach the session and the
prompt must be empty.** Anything in that prompt is a byte the copy
process took. That is a better test than any assertion I could write,
because it conserves bytes -- a partial fix shows up as a shorter
theft rather than as a pass.

### CONFIRMED on the first run

`echo $SHELL` typed into vtwin, with the launching shell an ordinary
interactive **bash** -- the thief itself, deliberately, rather than
`apexp-sh -r`:

```
cons write (from viewer) 1 [e]   tty read: HANDED 1 [e]   tty write 1 [e]
                         1 [c]                    1 [c]                1 [c]
                         1 [h] [o] [ ] [$] [S] [H] [E] [L] [L] [<0a>]
tty write 4 [bash]
```

**Eleven for eleven**, and `kill vtwin | rc` left the outer bash's
prompt **empty**. Nothing was taken.

*The test conserves bytes, which is what makes it worth more than an
assertion*: a fix that only narrowed the race would have shown up as a
shorter theft in that prompt, not as a pass. There was no theft.

No deadlock, no hang, and the session is responsive -- so the
"both asleep" arm the design was most exposed to did not fire, on the
path that exercises it hardest (a read per keystroke, each one finding
the buffer empty and waking a sleeping copy process).

**What is NOT shown by this run**: the pipe and socket paths, which
keep the greedy behaviour and are untouched by the `FD_ISTTY` gate.
Tcl's suite is where those live, and it has not been re-run since.
That is the honest gap, and it is a cheap one to close the next time
the suite runs.

## malloc/ — the heap watchdog, and what the bash Brk storm is not

`$APEXP_MALLOCMAX`, in megabytes, off unless set. It exists because
of the bash-as-`/bin/sh` failure, and the reason it is a *library*
change rather than a bash one is worth stating first.

### The log localised the storm to one burst, and excluded every I/O mechanism

`ratrace /bin/bash run-all >[2] /tmp/rt.log` gave 3458016 lines.
Numbering the non-`Brk` ones — `grep -n -v ' Brk ' /tmp/rt.log |
tail -40` — put the whole storm in one place:

```
   1581:5875 bash Stat 265107 ... "/proc/5875/wait" ... = 71
3458015:5875 bash Noted 2d10a7 1 = 0
3458016:bash 5875: suicide: sys: trap: fault read addr=0x0 pc=0x0
```

`3458015 - 1581 = 3456434`, against 3456769 `Brk` lines in the whole
run. **99.99% of the storm is a single uninterrupted burst**, so it is
one event and not something accumulating over the suite. That alone
retires the "leak with a shape" framing that six rounds used.

The prediction was written before the grep: the gap would open after
the `Pread` of fd 255 and close at the `Noted`, and a gap sitting
*before* the `Await` would put `wait4`'s WNOHANG path back in frame.
Line 1580 is that `Pread`, 1573 is the `Await`, and the gap opens
after both. Confirmed; refutation did not fire.

**The stronger fact is what the gap does NOT contain: any system call
at all.** That is an exclusion rather than a description —

| a loop that... | would show | appears? |
|---|---|---|
| spins on a read | `Pread` | no |
| spins waiting for a child | `Await`, `Stat` | no |
| retries a create | `Open`, `Create` | no |

so the loop is pure computation. It allocates and never frees, and
makes no syscall but the allocator's own.

**`read_comsub` is refuted by that same fact**, which matters because
it was the obvious next suspect: `subst.c:6680` calls `zread` on every
buffer refill and grows `istring` with `RESIZE_MALLOCED_BUFFER`
(doubling `realloc`). A loop there shows `Pread` lines and a handful
of large allocations. Neither is present. **Five mechanisms have now
been argued from source in this hunt — a descriptor leak, `_buf.c`'s
copy processes, `wait4`'s `_dirstat`, `pc=0x0`, `read_comsub` — and
the log has refuted all five.**

### malloc and free were CHECKED, not assumed innocent

- `free()` (`malloc/free.c:31`) sets `magic = 0` and pushes the block
  straight onto `btab[bp->size]`, so the free list does refill. There
  is no path by which a freed small block fails to come back.
- The size class is measured, not guessed: `sizeof(Bucket)` is 24, so
  `BLKSZ(4) = (24+16+15) & ~15 = 48`, and `n = (CUTOFF-4)+2 = 10`
  gives `48 * 10 = 480` — exactly the step the trace shows the break
  taking. Two `Brk` per `_malloc_brk` (`sbrk(0)` then `sbrk(gap+n)`),
  so ~1.73M calls, ten objects each: **about 17 million live
  allocations of ≤ 16 bytes.**
- The batching loop links all nine spare blocks correctly (`nbp`
  walks blocks 1..9, block 0 is returned and gets its `size`/`magic`
  after the unlock).

So the allocator is doing what it is told. The objects are genuinely
live and it is a bash loop. The trace places it after `run-all`'s line
21 — line 1563 shows the `$( )` child writing `"30465"` to fd 1, which
is `$RANDOM + $BASHPID`, so **the child ran and succeeded**; whatever
loops is in the parent, after the reap.

### Why six rounds found nothing: `Insufficient physical memory` is a KILL

This is the part worth keeping regardless of what the bash bug turns
out to be. The kernel *destroys* the process — there is no stack to
take, nothing for `acid` to attach to, no core. Every round of this
hunt was an examination of a corpse the kernel had already disposed
of, and the only evidence obtainable was a 272 MB trace of the one
syscall the loop happened to make.

**So the instrument's job is to fail earlier and more politely than
the kernel does.** With `APEXP_MALLOCMAX=64` a runaway breaks after
64 MB instead of ~800, the process is *Broken* rather than gone, and

```
acid <pid>
stk()
```

names the calling function. That is exactly how gnulib's
self-recursive `strerror` and `_buf.c:544` were both settled after
source reading had failed on them.

### The implementation, and the three things it has to get right

1. **It counts BOTH sbrk sites.** `_malloc_growtop` does `sbrk(0)`
   then `sbrk(want-have)` — the same two-`Brk` signature as
   `_malloc_brk` — so a trace cannot tell them apart, and a watchdog
   watching only one could report a flat heap while the break ran
   away. Same family as *a measurement of the wrong process is not a
   null result, it is a false one*.
2. **Nothing on the path can re-enter malloc.** `getenv` is a plain
   scan of `environ` (`ap/env/getenv.c` — no allocation, checked
   rather than assumed), and the message is built with a hand-rolled
   `wd_num` and written with `write(2, ...)`, which is
   `plan9/_apdbg.c`'s idiom for this exact reason. The `\r\n` is
   there for `_apdbg`'s reason too: since `tcsetattr` started
   working, fd 2 is often a raw terminal.
3. **`wd_fail` unlocks the arena before `abort()`.** `_malloc_brk` is
   called with `__malloc_arena` held; `abort()` runs the signal
   machinery, which may allocate, and doing that under our own lock
   would deadlock — giving a *hang* where a *break* was wanted. The
   process is dying either way, so releasing it first costs nothing.

Off unless set: one load and one branch per sbrk, next to two system
calls. Verified on the host by extracting the block into a standalone
program — clean under `-Wall -Wextra`, fires on the 65th MB with a
64 MB limit, and `wd_calls = 0` after 3000 calls with the variable
unset.

### `sys/lib/tests/bash-comsub-test.sh`, the cheap half

The watchdog needs a rebuild; the bisect does not. Ten sections of
`run-all`'s lines 17–27, each writing a durable marker to
`/tmp/comsub.log` **before** the statement it is about to run, so the
last line in the log names the statement that did not return. Ordered
simplest first, because *every case expected to return must come
before every case expected to hang*.

It forks nothing except in the sections that are about forking —
`echo` is a builtin and `>>` a redirection. That is deliberate: the
same instrument-perturbs-subject mistake was made by `fdwatch` (six
forks per sample against a subject that lived under a second), by
`bash-fdloop-test`'s `expr` counter, and by the same file's `wc -l`
inside `$( )` *in a test about what forking costs*. Three times in
one investigation.

All ten sections return on glibc in 13 ms, which is what makes a
stall on 9front attributable.

### The watchdog's first version broke every APE program, and the reason generalises

It read `$APEXP_MALLOCMAX` lazily on the first `sbrk`. I checked the
question that seemed to matter — *does `getenv` allocate?* — and it
does not; `ap/env/getenv.c` is a plain scan of `environ`.

**That was the wrong question.** `environ` is created BY a malloc:

```c
/* plan9/_envsetup.c:140 */
environ = pp = malloc((1+cnt)*sizeof(char *));
```

So on the **first allocation of every APE program** `environ` is still
null, and getenv has no null check — `char **p = environ; while (*p !=
NULL)` faults at address 0, before `main`. Every APE binary relinked
against that libap died on startup:

```
bash 2487: suicide: sys: trap: fault read addr=0x0 pc=0x263312
```

*It is not a re-entrancy bug. It is a **circular dependency**: the
allocator asked for state that the allocation was being made to
create.* The general form is worth carrying past this instance:

> **"Does it allocate?" is only half of "is it safe to call from the
> allocator". The other half is "does it depend on anything that was
> allocated?" — and for a libc global, the answer is usually yes.**

`_malloc_watchinit()` is now called from **`_apemain`, immediately
after `_envsetup()`** and before `main`. That is the same "one path
every APE program takes" argument that put `argv0` in `callmain.c`.
The allocator now calls nothing at all and only tests a static;
allocations before that point go unwatched, which is the safe
direction to be wrong in. A defensive `environ == 0` test stays in
`_malloc_watchinit` anyway, because the cost is one branch once.

Verified on the host across all three paths before shipping: the
null-`environ` call returns harmlessly, `wd_calls` is **0** after 3000
notes before init (so an unwatched program pays nothing), and with
`APEXP_MALLOCMAX=64` it still fires on the 65th MB.

**This is the fifth time in this one investigation that the instrument
was the visible fault** — fdwatch's sampling period exceeding its
subject's lifetime, fdwatch's `-n` taking the copy process,
`bash-fdloop-test`'s `expr` control that forked, the same file's
`fdcount` forking inside a test about forking, and now this. The tally
is not an accident: every one was an instrument sharing state or
resources with the thing it measured.

**Operational note that cost the user a reboot attempt: a Broken
process KEEPS ITS MEMORY.** `acid` needs the process alive, so the
watchdog deliberately leaves it Broken — but a few aborted 64 MB runs
will exhaust a small VM by themselves. Kill each one after taking the
stack.

### What the one run that did happen says about bash: `ifs_value` is not a pointer

Whatever its provenance, the `acid` stack is specific:

```
bash 1764: suicide: sys: trap: fault read addr=0x2e pc=0x2310ad
list_string(separators=0x428891, quoted=..., string=0x486eb0)  subst.c:3133
expand_word_internal(...)                                      subst.c:12072
  ifs_chars=0x2e
call_expand_word_internal          subst.c:4285
expand_string_assignment           subst.c:4377
expand_string_to_string_internal   subst.c:3855
expand_assignment_string_to_string subst.c:3881
assign_in_env                      variables.c:3598
do_assignment_statements           subst.c:13156
expand_word_list_internal          subst.c:13261
expand_words                       subst.c:12571
execute_simple_command             execute_cmd.c:4617
```

- `subst.c:12072` is `list = list_string (istring, "", quoted);`, so
  `separators` is the string literal `""` — and `0x428891` is a
  plausible text address, so that argument is fine.
- `subst.c:3133` is `for (xflags = 0, s = ifs_value; s && *s; s++)`.

So the faulting dereference is **`*ifs_value`, with `ifs_value` holding
`0x2e`** — the byte `'.'` sitting in a `char *`. The caller's own
`ifs_chars=0x2e` agrees, and `setifs` (subst.c:12309) sets
`ifs_value = (v && value_cell (v)) ? value_cell (v) : " \t\n"`, neither
arm of which can yield 46. Declarations are consistent — `extern char
*ifs_value` at `subst.h:353`, `char *ifs_value` at `subst.c:161` — so
this is runtime corruption rather than the kencc prototype/width family.

**Why it is worth chasing: one corruption would explain both symptoms.**
With `ifs_value` garbage, `list_string` either faults on it (this run)
or, when the garbage happens to address readable bytes, splits its
input into an enormous number of words — and each word is a retained
`WORD_DESC` plus a `WORD_LIST` node, both small, both live until the
list is freed. **That is precisely the storm's signature: ~17 million
live objects of ≤ 16 bytes, no syscall anywhere in the loop.** It is
also the same code path the line numbers had already localised the
storm to: assignment expansion, immediately after line 21's `$( )`.

**Provenance is unsettled and must be settled before anything is built
on it.** The broken libap faults at 0x0 before `main`, yet 1764 reached
`reader_loop` — so 1764 was most likely a bash predating that install,
which would make the stack clean evidence about bash rather than about
the patch. *That is an inference from two observations, not a
measurement.* Re-run it on the fixed tree; if the same stack returns,
it is bash's.

### abort() allocates on Plan 9, so the watchdog re-fired inside its own abort

With the `_apemain` fix in place bash starts again, and the first real
run of the watchdog produced an `acid` stack that was nothing but its
own recursion:

```
wd_fail()             malloc.c
_malloc_brk(n=0x1e0)  malloc.c
malloc()              malloc.c
open(flags=0x1, path=...)  fcntl/open.c:76
note(fmt=..., msg=...)     signal/kill.c:16
kill(sig=0x5, pid=...)     signal/kill.c:58
abort()                    stdlib/abort.c:8
wd_fail()                  <- round again
```

`abort()` raises SIGABRT; libap's `kill()` posts a note; `note()`
opens `/proc/<pid>/note`; and `open()` calls `malloc`. The allocator
is therefore re-entered *from inside its own abort*, still over the
limit, and fires again — thousands of times, printing the message
thousands of times and burying the one stack the instrument exists to
expose.

**The galling part is that the comment two lines above already said
it.** `wd_fail` unlocks the arena before aborting, and the reason
written there is "abort() runs the signal machinery, which may
allocate". Having established that, I guarded against the *deadlock*
and not against the *recursion*. Knowing a fact is not the same as
following it to its second consequence.

The fix is one statement, first in the function:

```c
	wd_max = 0;	/* disarm before aborting; abort() allocates */
```

Every later `wd_note()` then returns 0, the abort path allocates
freely, and the message prints once. Verified on the host against a
deliberately allocating `abort()`: one entry, one message, no
recursion.

**A free confirmation in the same stack**: `_malloc_brk(n=0x1e0)` —
0x1e0 is **480**, exactly the step derived from the ratrace break
addresses, and `BLKSZ(4) * ((CUTOFF-4)+2) = 48 * 10 = 480`. The size
class was inferred from a log; here it is read directly off a live
frame.

### The bisect answered by producing no log at all

`/bin/bash bash-comsub-test.sh` gave the two fd warnings, died
`Insufficient physical memory`, and then:

```
cat: /tmp/comsub.log: No such file or directory
```

The log's first line comes from `mark "bash-comsub-test: pid $$"`,
which is the script's first statement. **The file does not exist, so
bash never ran one line of the script.**

That is a real measurement and it retires the bisect's own premise:
the storm is **not** in `run-all`'s lines 17–27, and none of the ten
sections is the trigger. It sits in bash's startup, or in its very
first statement. Two things already on record agree:

- the histogram's `2 Rfork, 1 Exec` — the process died before the
  suite could run anything;
- the fd warnings printing *before* the script's first line, which was
  attributed to `move_to_high_fd` at startup.

**And it hands over a discriminator that was not asked for:
interactive bash works.** The prompt all of these commands were typed
at is bash, and it is healthy; it is non-interactive `bash <script>`
that dies. So the next reduction is not a script at all:

```
APEXP_MALLOCMAX=32 /bin/bash -c 'echo hi'
```

If that storms, the reproducer has gone from an 83-file test suite to
a single command with no file, no fork and no expansion worth the
name — and the stack taken off it is the smallest this bug can
produce. If it does *not* storm, the difference between it and a
script file is the next thing to bisect, and that is a much smaller
space than bash.

### `bash -c` is clean, and that leaves a very small space

```
$ APEXP_MALLOCMAX=32 /bin/bash -c 'echo hi'
hi
```

No storm, and — the part that was not asked for — **no fd warnings
either**. The `exceeds 100 file descriptors` / `exceeds 200` pair that
has accompanied every failing run did not appear. So the warnings and
the storm arrive together and vanish together.

That does not make them one story; they can still be two effects of a
single cause, which is what `move_to_high_fd()` on the script
descriptor would produce. But "present together, absent together" is a
real constraint where before there was only "printed together", and
the earlier note in this file explicitly refused to treat them as one
thing on the strength of co-printing alone. It can now be treated as a
live hypothesis rather than a conflation.

**The remaining space is the difference between `-c` and a script
file.** `rc/bin/bash-scriptladder` walks it:

| | how bash is started | what it isolates |
|---|---|---|
| 1 | `-c 'echo hi'` | control, known clean |
| 2 | an **empty** file | script-file setup with no parsing at all |
| 3 | a one-line file | same content as 1, through a named file |
| 4 | `< one-line file` | reads a script, but no filename |

- **2 storms** → parsing and execution are innocent; it is opening and
  setting up a script file, which is where fd 255 and
  `move_to_high_fd()` live. That is about as small as a target gets.
- **2 ok, 3 storms** → parsing or executing from a file.
- **3 storms, 4 ok** → the *named file* specifically, not reading a
  script as such.
- **3 and 4 both** → reading a script at all, however supplied.
- **nothing storms** → it needs something `bash-comsub-test.sh` has
  and these do not, and the thing to bisect next is that file's
  header, not its sections.

**It is an rc script on purpose.** The subject dies, and a harness
written in the dying shell dies with it — which is exactly how
`bash-comsub-test.sh` came back with an empty answer. rc survives every
case, so one run yields all four verdicts; each case prints a
`returned` line after it, and a missing one names the case that
stormed. Straight-line, no loop (rc has no `break`), no `^`, and the
only `=` are leading assignments, which rc permits — it is `key=value`
as an *argument* that is a parse error.

**No watchdog in the ladder, deliberately.** Classification only needs
`hi` versus a death message. Setting `APEXP_MALLOCMAX` would leave a
Broken process holding 32 MB *per failing case*, and four of those
would flatten the VM before the ladder finished. Re-run only the
smallest storming case with the watchdog, take `stk()`, then
`echo kill > /proc/<pid>/ctl`.

### The ladder ran, nothing stormed, and the fd warnings are now separated

```
1  bash -c 'echo hi'      hi         no warnings   returned
2  an EMPTY script file   (nothing)  WARNINGS      returned
3  a one-line file        hi         WARNINGS      returned
4  the same on stdin      hi         no warnings   returned
```

Two results, and the second is a correction of my own claim from the
round before.

**The storm is not the script file.** Not parsing, not a named file,
not reading a script at all. Every way in came back.

**And the fd warnings are separated from the storm — which refutes
"present together, absent together".** After `bash -c` returned with
neither, I wrote that the warnings and the storm arrive together and
vanish together, and allowed that as a real constraint where
co-printing had not been. Case 2 breaks it as cleanly as anything
could: an **empty** script file — no parsing, no commands, nothing to
execute — raises `exceeds 100 file descriptors` and `exceeds 200`, and
then **exits successfully**.

So:

- they are `move_to_high_fd()` on the script descriptor, which is what
  they were predicted to be two rounds ago;
- they are produced by the **named file** and by nothing else here
  (stdin and `-c` are both silent);
- **they are harmless.** A run that warns has told you nothing about
  whether it will die.

*The progression is worth keeping as a shape: conflated → linked on
weaker evidence than it looked → separated by one measurement, each
step taking one round.* The middle step is the dangerous one, because
"absent together" felt like data and was a sample of one.

### What every clean case has in common: none of them forks

`echo` is a bash builtin. Cases 1, 3 and 4 run it inside the shell;
case 2 runs nothing at all. Four clean results, zero forks.

Every case that *has* stormed forks:

| | the fork in it |
|---|---|
| `run-all` | line 21, `SUFFIX=$( ${THIS_SH} -c ... )` |
| `bash-comsub-test.sh` | its third statement, `rm -f $LOG` |
| `bash-fdloop-test.sh` | 400 iterations of fork/exec/wait |

and the ratrace histogram over the whole dying run was `2 Rfork,
1 Exec`, with the storm beginning immediately after the one child was
reaped.

`rc/bin/bash-forkladder` asks it, in the same rc harness:

| | |
|---|---|
| 1 | `-c '/bin/echo hi'` — one fork + exec + wait, no file |
| 2 | `-c 'v=$(/bin/echo hi); echo $v'` — fork + pipe + read + reap |
| 3 | a file containing an external echo |
| 4 | a file containing a substitution — run-all's line 21 |
| 5 | `bash-comsub-test.sh`'s first four statements, verbatim in shape |

Reading it: **1 storms** → one fork is enough and the reproducer is a
single command with no file; **1 ok, 2 storms** → it is command
substitution rather than forking, so the pipe, the read of the child's
output, or the reap; **3 or 4 only** → the file and the fork are both
needed, which points at fd 255 interacting with the fork; **only 5** →
bisect its four statements (assignment, external command, function
*definition*, call).

**Case 5 is what keeps the ladder honest.** If even it returns and
writes its log, then the failure has stopped reproducing since
`bash-comsub-test.sh` last died, and everything reasoned above is
about a bug that is no longer present — which is worth discovering in
the same run rather than after another round of reduction.

All five return on glibc, and case 5 writes its log there.

### The fork hypothesis is refuted, and case 5 alone storms

```
1  -c with an EXTERNAL echo        hi            returned
2  -c with a COMMAND SUBSTITUTION  hi            returned
3  a FILE with an external echo    hi            returned
4  a FILE with a substitution      hi            returned
5  bash-comsub-test.sh's opening   KILLED, no log
```

I predicted forking was the discriminator, on the grounds that none of
the four clean cases in `bash-scriptladder` forked while everything
that had ever stormed did — and wrote the refutation condition down.
**It fired.** Cases 1 to 4 fork, exec, build a pipe, read a child's
output and reap it, from `-c` and from a named file, and every one
returned.

That is four mechanisms cleared in one run, which is what a ladder is
for. And case 5 still dying is the other half of the result: the bug
has not evaporated under the rebuilds, so everything reduced so far is
still about a live failure.

### What case 5 has that case 4 has not

```sh
LOG=/tmp/bfl5.log
rm -f $LOG
mark() {
	echo "$*" >> $LOG
}
mark reached-the-first-mark
```

Five candidates: an external command taking a **variable-expanded**
argument (case 1 used a literal); a function **definition**; a
function **call**; a `>>` redirection **inside a function**; and
**`"$*"`**.

**`$*` is the suspect, and not by taste: it is the only construct in
case 5 that reads IFS.** It joins the positional parameters with IFS's
first character, through `string_list_dollar_star` (`subst.c:2900`):

```c
  if (ifs_firstc_len == 1)
    { sep[0] = ifs_firstc[0]; sep[1] = '\0'; }
  else
    { memcpy (sep, ifs_firstc, ifs_firstc_len); sep[ifs_firstc_len] = '\0'; }
  ret = string_list_internal (list, sep);
```

Nothing in cases 1 to 4 touches IFS at all.

**And that is where the one stack this hunt has produced already
pointed.** Two rounds ago the watchdog caught a bash mid-flight and
`acid` gave `fault read addr=0x2e` at `subst.c:3133`, which is
`s = ifs_value; s && *s` — **`ifs_value` holding `0x2e`, a `'.'` in a
`char *`.**

*Two independent lines arriving at IFS from opposite directions: a
stack that faulted on `ifs_value`, and a ladder whose only storming
case is the only one that reads it.* The convergence is worth more
than either on its own, and it also makes the unsettled provenance of
that stack much less load-bearing — it no longer has to be trusted
alone.

### `rc/bin/bash-ifsladder`

Case 5 split into its parts, IFS last:

| | | |
|---|---|---|
| 1 | `${#IFS}` | **direct probe**, pure builtin; a healthy bash says **3** |
| 2 | `rm -f $X` | external command with a *variable* argument |
| 3 | `f() { :; }` | function definition, never called |
| 4 | `f(){ echo hi;}; f` | defined and called |
| 5 | `f(){ echo hi >> $L;}; f` | `>>` inside a function |
| 6 | `set -- a b c; echo "$@"` | joins *without* IFS |
| 7 | `set -- a b c; echo "$*"` | **joins WITH IFS** |
| 8 | case 5 unchanged | the control |

Case 1 is the cheapest thing in the whole investigation: if it answers
anything but 3, IFS is already corrupt before a single command runs
and `setifs` (`subst.c:12303`) is where to look, with no reduction
needed at all.

**`$@` is asked beside `$*` deliberately.** They differ in exactly the
property under suspicion — `$*` joins with IFS's first character, `$@`
does not join — so both dying means IFS reading generally while `$*`
alone dying isolates the join. Asking only one would leave a negative
result with two explanations, which this tree has a named rule about.

All eight return on glibc and case 1 answers 3.

### IFS is refuted, and the one stack turns out to show a victim

```
1  ${#IFS}                      3        returned
2  external with a VARIABLE arg hi       returned
3  function DEFINITION          hi       returned
4  function defined AND CALLED  hi       returned
5  >> inside a function         hi       returned
6  "$@" at top level            a b c    returned
7  "$*" at top level            a b c    returned   <- reads IFS
8  the same thing in a FILE     KILLED, no log
```

`${#IFS}` is **3**, and `"$*"` joins to `a b c`. So IFS is intact and
the one construct in case 8 that reads it works perfectly through
`-c`. That was the suspect, it had two independent lines pointing at
it, and it is wrong.

**The more valuable half is what this does to the `acid` stack.** The
watchdog's catch was:

```
fault read addr=0x2e
list_string(...) subst.c:3133   -- s = ifs_value; s && *s
```

`ifs_value` holding `0x2e`, a `'.'` in a `char *`. If reading IFS is
healthy in isolation — and case 7 says it is — then **memory was
already corrupt by the time that frame executed.** *The stack shows a
victim, not a culprit.* Something had written a character into a
pointer in BSS; `list_string` was simply the next code to read it.

Two consequences worth keeping:

- **Chasing `setifs` would have been chasing the wrong end.** The
  value was not computed wrongly, it was overwritten.
- **The convergence I trusted was two lines pointing at the same
  casualty.** A stack that faults on X and a ladder whose only
  storming case reads X look like corroboration, and are not, when X
  is downstream of the real event. *Corroboration requires the two
  lines to be independent of each other, not merely to arrive at the
  same symbol.*

It also means the earlier provenance question is moot: whichever
binary produced that stack, it was showing damage rather than cause.

### The untested difference: a command that spans lines in a file

Every `-c` case passes. Every file case so far passed too — an empty
file, a one-line file, a file with a command substitution. So it is
not "a file" as such.

**But every file tested held one-line commands, and case 8's function
definition spans three:**

```sh
mark() {
	echo "$*" >> $LOG
}
```

A multi-line compound command is the first thing in this whole
investigation that makes bash's *parser* ask its input for more while
a command is still open — `shell_getc` refilling `shell_input_line`
from fd 255 with a partial command held. Through `-c` the text is
already in memory and that path is never entered. It is the one
structural difference left and it has not been asked once.

`rc/bin/bash-fileladder`, all from files:

| | |
|---|---|
| 1 | a **one-line** function, called |
| 2 | the same function over **three lines** ← the new variable |
| 3 | multi-line, body `echo "$*"` |
| 4 | multi-line, body `echo hi >> $L` |
| 5 | a multi-line **`if/then/fi`** — compound, but not a function |
| 6 | case 8 unchanged, as the control |

**Case 5 is what makes this a bisect rather than a guess.** If a
multi-line `if` storms, functions are cleared entirely and the subject
is the parser's refill; if it does not and case 2 does, the opposite.
Asking only the function form would leave that undecided — the same
reason `$@` was asked beside `$*`, and the same reason that pairing
paid off here by showing `$*` innocent rather than merely unproven.

Indentation is a tab everywhere, as case 8's was, so it is not a
hidden variable between cases. All six return on glibc.

### It is a command that spans a newline in a script file

```
1  a ONE-LINE function in a file       hi      returned
2  the same function over THREE lines  KILLED
3  multi-line + "$*"                   KILLED
4  multi-line + >>                     KILLED
5  a multi-line if/then/fi             KILLED   <- NOT a function
6  case 8 unchanged                    KILLED
```

**Case 5 is what carries it.** A compound command that is not a
function, dying exactly like the rest — so functions are cleared
entirely, and with them `$*`, `>>`, the variable-expanded argument and
the external command. Every one of those was a live suspect an hour
ago and all four went in a single run, which is what the case was put
there for.

The discriminator is the one thing cases 2–6 share and case 1 does
not: **a newline inside a command.** That is the first construct in
this whole investigation that makes bash's input layer deliver more
text *while a command is still open*. `-c` holds the program in memory
and never enters that path; a file containing only one-line commands
never needs it either — which is exactly why every earlier file case
passed and why the storm looked, for two rounds, like it had nothing
to do with files.

**Seven mechanisms have now been refuted by measurement** — a
descriptor leak, `_buf.c`'s copy processes, `wait4`'s `_dirstat`,
`pc=0x0`, `read_comsub`, forking, and IFS — at one run each. Every one
of them was argued from source first.

### The last question that changes which file to read

"Spans a newline" has two quite different implementations behind it:

- **the LEXER wants another line** — a backslash continuation or an
  unterminated quote. `shell_getc` (`parse.y:2475`) refills
  `shell_input_line` and the *grammar* never sees an incomplete
  command at all.
- **the PARSER wants another line** — an open compound command (`if`,
  `{`, a function body, a dangling `|`). The grammar is mid-rule and
  the newline arrives as a token.

They are different code and a fix would be in different files, so
`rc/bin/bash-lineladder` spends one run on it before any reading:

| | | |
|---|---|---|
| 1 | `echo hi \` + `there` | lexer only |
| 2 | `echo "a` + `b"` | lexer only |
| 3 | `{` / `echo hi` / `}` | parser, simplest compound |
| 4 | `echo hi \|` + `cat` | parser, no compound at all |
| 5 | `if/then/fi` | the known-storming control |

**1 or 2 storming** puts it in the lexer's refill — `shell_getc` and
`input.c` — and shrinks the reproducer to two lines. **Only 3, 4 and
5** puts it in the parser holding an incomplete command. **All of
them** is the broadest statement: any second line while anything is
open.

All five return on glibc.

### And then the stack

This is what the watchdog was built for, and it is finally cheap
because the subject is four lines rather than an 83-file suite:

```
APEXP_MALLOCMAX=32 /bin/bash /tmp/bli-5.sh
ps | grep bash                  # find the Broken one
acid <pid>                      # stk()
echo kill > /proc/<pid>/ctl     # a Broken process KEEPS its memory
```

The ladder itself is deliberately unarmed: five armed cases would
leave five Broken processes holding 32 MB each.

### Not any newline: a newline token inside an open COMPOUND command

```
1  backslash continuation   (lexer)   hi there   returned
2  a quote across a newline (lexer)   a / b      returned
3  a { ... } group          (parser)  KILLED
4  a pipeline broken after| (parser)  hi         returned
5  if/then/fi               (parser)  KILLED
```

**Case 4 carries it.** `echo hi |` followed by `cat` spans a newline,
the parser genuinely wants another line to finish the command, and it
**returns**. So "bash's input layer delivering more text while a
command is open" — last round's conclusion — is cleared too, along
with the lexer's refill (cases 1 and 2).

What survives is narrow: **`{ }` and `if/fi`**. The difference from
the three clean cases is what happens to the newline itself:

| | the newline is |
|---|---|
| 1 backslash | removed by the lexer |
| 2 quote | absorbed into the string |
| 4 after `\|` | skipped — bash eats newlines after `\|` |
| 3, 5 | **a token the grammar sees**, inside an open compound |

And a one-line compound is fine: `bash-fileladder`'s case 1 was
`f() { echo hi; }` — a `{ }` group on one line — and it returned.

**Eight mechanisms refuted by measurement**, one run each: descriptor
leak, copy processes, `wait4`, `pc=0x0`, `read_comsub`, forking, IFS,
and now both the lexer refill and the parser's "wants another line".
The reproducer is three lines.

Left open, and cheap once the stack is in hand: whether it is the
**reserved word** or the **compound command**. A multi-line subshell
`( ... )` splits them — compound, but no reserved word.

### The watchdog could never have left a Broken process

The limit fired exactly as designed:

```
libap: APEXP_MALLOCMAX exceeded: 33554656 bytes from the break in
72507 sbrk calls; aborting so a stack can be taken
```

and then the process was **gone**. `ps | grep bash` showed only the
interactive shell and its copy process; `acid 13576` answered
`can't open /proc/13576/text: file does not exist`.

Plan 9 note semantics account for it exactly, and the code is three
lines:

- `abort()` is `kill(getpid(), SIGABRT)` (`stdlib/abort.c:8`);
- that posts a note whose string is an ordinary word;
- libap does not handle it, so `signal/signal.c:102` reaches
  `_NOTED(1)` — NDFLT;
- **the kernel's default for a plain note is to EXIT.** Only a note
  beginning `sys:` — a real trap — makes a process *break* and stay
  for a debugger.

So the instrument promised a Broken process that its own mechanism
could not produce. The earlier `fault read addr=0x2e` stack existed
only because that was a genuine `sys: trap:` note.

**`wd_fail` now sleeps instead.** It disarms, prints the message with
the pid twice — once to attach, once to kill — and naps for up to
fifteen minutes before `_EXITS`.

Faulting on purpose (`*(int*)0 = 0`) would also break the process, and
was the obvious alternative. Sleeping is better for a reason worth
keeping: **it removes note semantics from the instrument altogether.**
A deliberate fault still depends on NDFLT behaving as expected and on
whatever SIGSEGV handler the subject happens to have installed —
exactly the class of assumption that just cost a round. `acid`
attaches to a *live* process perfectly well; that is how `_buf.c:544`
was found in this tree. And `ps` shows the subject sitting in `Sleep`
instead of having to be caught in flight.

The fifteen-minute bound is so a forgotten run releases its memory by
itself. The `_SLEEP` and `_EXITS` prototypes are copied character for
character out of `ap/include/sys9.h` rather than recalled, because
kencc widens an argument at the call site only when a prototype is
visible — a remembered signature is a corrupted argument.

*Seventh time the instrument has been the visible fault.*

### The stack, at last: the LEXER hands the parser endless WORDs

The sleeping watchdog did its job — `ps` showed `33540K Sleep bash`,
`acid <pid>` attached to a live process, and `stk()` gave:

```
_SLEEP(a0=0x3e8)+0xe                  ap/syscall/_SLEEP.s:6
wd_fail()+0x19e                       ap/malloc/malloc.c:195
_malloc_brk(n=0x1e0)+0x65             ap/malloc/malloc.c:261
malloc()+0xe7                         ap/malloc/malloc.c:361
xmalloc(bytes=0x10)+0xe               external/bash/xmalloc.c:104
make_word_list(word=0x247a760, wlink=0x247a730)+0x55   make_cmd.c:156
make_simple_command(command=0x489370, line=0x2, element=0x247a760)+0x4a
                                      make_cmd.c:488
yyparse()+0x1c13                      y.tab.c:2629
parse_command()+0x5d                  eval.c:369
read_command()+0x92                   eval.c:414
reader_loop()+0xe9                    eval.c:147
main(argc=0x2, ...)                   shell.c:836
```

**`y.tab.c:2629` is inside case 62:**

```c
  case 62: /* simple_command: simple_command simple_command_element */
      (yyval.command) = make_simple_command ((yyvsp[0].element),
                                             (yyvsp[-1].command), line_number);
```

— the rule that appends *another word* to an existing simple command.
Case 61 is the same call with `(COMMAND *)NULL` for the command, and
the frame shows `command=0x489370`, **non-null**, so the sample is
unambiguously case 62.

**Therefore `yylex` is returning an endless stream of WORD tokens.**
The parser is behaving correctly: given word after word it keeps
extending one simple command, allocating a `WORD_LIST` node each time.
`xmalloc(bytes=0x10)` is 16 bytes — `sizeof(WORD_LIST)`, two pointers
— which is exactly the `<= 16 byte` size class derived from the
`sbrk` deltas in the ratrace log.

**Those two routes are genuinely independent**, which the last
"convergence" was not: one is arithmetic over break steps in a dead
process, the other an argument in a live frame. Nothing downstream
links them.

**Calibration.** Three rounds ago, reasoning from the `ifs_value`
fault, I wrote that the storm would be *"millions of words — and
every word is a retained `WORD_DESC` plus `WORD_LIST` node, small and
never freed"*. The **object** was right and the **producer** was
wrong: `list_string` versus the parser. *Predicting the artefact
correctly is not predicting the code that makes it*, and the two
should be scored separately.

**So the subject is now the lexer**, and it has to explain a very
specific shape: endless WORDs when a compound command spans a
newline in a file, and clean termination for a backslash
continuation, a quote across a newline, a dangling `|`, and every
one-line command. `shell_getc` (`parse.y:2475`) and the buffered
reader in `input.c` are the two places left, and the lexer's line
state is all `size_t` (`shell_input_line_index`, `_len`, `_size`) with
`shell_input_line_terminator` an `int`.

### The watchdog says when it is armed, and a wasted round is why

A run went out as:

```
$ APEX__MALLOCMAX=8 /bin/bash /tmp/bli-3.sh
bash 15495: warning: process exceeds 100 file descriptors
bash 15495: warning: process exceeds 200 file descriptors
bash 15495: Killed: Insufficient physical memory
```

**Two underscores and no `P`.** The variable is `APEXP_MALLOCMAX`, so
the watchdog was never armed, bash ran to full exhaustion and was
killed exactly as it had been for weeks, and `acid 15495` found no
such process.

**The point is not the typo, it is that the output was
indistinguishable from a watchdog that armed and never reached its
limit.** Both give the same three lines and the same absent process.
Nothing on screen could separate "not armed" from "armed, nothing
happened".

The instrument's silence when *unset* is correct and has to stay —
every APE program calls `_malloc_watchinit`, and an unarmed watchdog
must cost nothing and print nothing. So the repair is one line on the
other branch:

```
libap: heap watchdog ARMED at 8 MB
```

No line means not armed. Verified on the host against both spellings:
the misspelling prints nothing and reaches the end normally; the
correct one prints the armed line and then the limit message.

*Same family as every other lesson in this investigation — an
instrument has to say whether it is running, or its null result has
two explanations.* That rule has now been paid for by the sampling
period, the copy process, the `expr` control, the forking `fdcount`,
`getenv` before `environ`, `abort()` re-entering the allocator,
`abort()` not leaving a Broken process, and now a variable name.

### ctype/ — `isblank('\t')` answered FALSE, and that was the whole bash bug

The second watchdog sample named it outright:

```
xmalloc(bytes=0x1)                   bash/xmalloc.c:104
read_token_word(character=0x9)       parse.y:5775
read_token() / yylex() / yyparse() / ...
```

`0x9` is TAB. `parse.y:5775` is `the_word->word = xmalloc (1 + token_index)`,
and `bytes=0x1` means **`token_index == 0` — the word is empty.**

**The chain, every link measured:**

1. `ap/ctype/ctype.c` gave TAB `_ISspace|_IScntrl` and **no
   `_ISblank`**. (The offsets in that file are *octal*: the row marked
   `10` starts at 8, so entry 11 is 9.) C99 7.4.1.3: isblank is true
   for exactly space and horizontal tab in the C locale.
2. bash's `syntax.c` is **generated** by its own `mksyntax`, whose
   `addblanks()` is literally

   ```c
   /* ... the default blank characters will be space and tab. */
   if (isblank (uc)) lsyntax[uc] |= CBLANK;
   ```

   so the table here got TAB `CSHBRK` with no `CBLANK` —
   **contradicting its own generator's stated intent**, which is what
   proves it was generated against a libc whose `isblank` was wrong.
3. bash reads the two bits through *different* macros:
   `shellblank(c)` is `CBLANK`, `shellbreak(c)` is `CSHBRK`. So a tab
   was **not whitespace to skip** but **was a word delimiter**.
4. `read_token`'s blank-skip therefore passed the tab straight to
   `read_token_word`, which saw a break character at position 0,
   ungot it, and returned a zero-length WORD. The parser appended the
   empty word (grammar case 62) and asked for another token. For
   ever, at one 16-byte `WORD_LIST` per turn — ~17 million of them,
   then `Killed: Insufficient physical memory`.

**Every ladder result falls out of this.** One-line commands, the
backslash continuation, the quote across a newline and the dangling
`|` have no tab in them. `{ }`, `if/fi` and the function bodies were
all written tab-indented. "A compound command spanning a newline" was
never the discriminator — **tab indentation was**, and it happened to
live only inside compound bodies in every file I wrote.

**And I made it invisible on purpose.** `bash-fileladder`'s own header
says:

> *Indentation is a TAB everywhere, as case 8's was, so it is not a
> hidden variable between the cases.*

That is sound reasoning about confounds and it blinded the whole
bisect. **Holding a variable constant removes it as a confound and
removes any chance of detecting it.** Three ladders, fifteen cases,
and the cause was the thing I had standardised across all of them so
it could not interfere. *The things you control for are exactly the
things a bisect can never name — so when a bisect narrows to a
property shared by every failing case, list what you held fixed and
check that list too.*

### The fix is four places, and the library alone was not enough

1. **`ap/ctype/ctype.c`** — entry 9 gains `_ISblank`. The root cause.
2. **`sys/include/ape/ctype.h` and `ap/ctype/isprint.c`** — `isprint`
   had to change *with* it. Its mask was
   `(_ISpunct|_ISupper|_ISlower|_ISdigit|_ISblank)`, using `_ISblank`
   as a stand-in for "space" — correct only while space was the sole
   character carrying that bit. Giving tab its standard `_ISblank`
   would have made `isprint('\t')` true. It is a **function** now
   rather than a macro, because `isgraph(c) || c == ' '` cannot be a
   macro without evaluating `c` twice and breaking `isprint(*p++)`.
   *A one-bit fix in a shared table is never local: grep every mask
   that reads the bit.*
3. **`sys/src/external/bash/syntax.c`** — corrected by hand, with a
   comment saying why a "DO NOT EDIT" file was edited. It is checked
   in and the mkfile **compiles** it rather than regenerating it, so
   the wrong answer was frozen there at generation time and the
   library fix alone would not have reached bash.

### `ctype-xcheck.c`, and why it sweeps everything

A test asking only `isblank('\t')` would pass the moment the flag went
in and say nothing about the other 255 entries or eleven
classifications — and the table is hand-written, so one wrong entry is
exactly as likely as another. The cross-check links libap's own
`_ctype[]` into a glibc program and compares **256 × 12 = 3072**
answers.

- Fixed table: **0 of 3072 wrong.**
- Old table replicated beside it: **exactly 1** — `TAB isblank
  glibc=1 libap=0`.

That second run is the control (*a check that cannot fail is not a
check*) and it does double duty: one disagreement and no others means
the fix works **and** nothing else in the table was ever wrong.

Two practical notes it records for itself: it needs **two compiles**,
because `ctype.c` wants APExp's `<ctype.h>` for the `_IS*` values
while the checker wants glibc's headers and the same `-I` would drag
in APExp's `<stdio.h>` (which includes a per-architecture
`stdarg_arch.h` that does not exist on the host); and its section 0
prints the derived classes of `'A'`, `'0'`, SPC and TAB, because the
`_IS*` constants are *copied* from the header and a miscopy would make
every comparison meaningless while still looking like a real test.

### The sweep for other frozen answers

**`mksyntax` is the only build-time generator in `external/` that asks
`isblank`, and `syntax.c` the only file it produces.** Everything else
that mentions `isblank` is a runtime caller and simply gets the right
answer now.

*The general hazard is worth keeping even though this instance is
closed*: a build-time generator bakes the building libc's answers into
a checked-in file, so a libc bug becomes a permanent data error in
another program, and fixing the libc does not fix it.

### CONFIRMED on the VM: the storm is gone

After `mk install` with the four changes, `cd sys/src/external/bash/tests
&& /bin/bash run-all` **gets past the crash** and runs real tests. The
screen shows actual suite output — `comsub-posix.tests` reporting
`recho: command not found` at three lines, `comsub-posix6.sub` syntax
errors, `argv[1] = <abcde>`, `ok 2`, `inside outside`, `ok 3` — all of
it normal test chatter from a shell that is working.

The only changes between the failing run and this one were
`_ctype[9]` gaining `_ISblank`, `isprint` becoming a function, and one
entry in bash's `syntax.c`. So the chain from a missing table flag to
an out-of-memory kill in another program is measured end to end, not
argued.

*It took eleven refuted mechanisms and eight instrument faults to get
from "bash leaks file descriptors" to one bit in a 256-entry array.*

### Now it freezes at `run-comsub2`, which is a different failure

`run-all`'s loop is `echo $x ; sh $x ; rm -f ${BASH_TSTOUT}`, so the
name printing and nothing following means `sh run-comsub2` has not
returned. That file is two lines:

```sh
${THIS_SH} ./comsub2.tests > ${BASH_TSTOUT} 2>&1
diff ${BASH_TSTOUT} comsub2.right && rm -f ${BASH_TSTOUT}
```

and `comsub2.tests` is bash 5.3's **`${ command; }` nofork command
substitution** — a feature that captures a command's output without
forking, so it is new surface for this port rather than something
that has been exercised all along.

**Three processes could be holding it**: the `sh` running the script,
the `bash` running the tests, or `diff`. Two rules in this tree apply
before any reading:

- *Read the `ps` STATES before taking a stack.* `Pread`/`Rendez`/`Sleep`
  is blocked; `Ready` with CPU time climbing is spinning.
- *Blocked and spinning are different bugs.* Constant light CPU is a
  wait; a pinned core is a loop. They need entirely different next
  steps, and `ps` separates them in one command.

So: `ps | grep -e bash -e diff -e ' sh'`, read the state and the CPU
column, and only then decide whether `acid` wants a stack or the
question is which call is blocked.

## stdio/ — printf did not know `%td`, `%jd` or `%hhd`, and said nothing

Found through bash's own test suite, in the one place where the damage
was arithmetically decodable.

`stdio/vfprintf.c` cracks a conversion with two lookup tables, `lflag`
for the leading flags and `tflag` for the length modifiers. `tflag` had
`h` (SHORT), `l` (LONG), `L` (LDBL) and `z` (LONG, promoted to VLONG at
run time when pointers are 64-bit). It did **not** have:

- **`t`** — `ptrdiff_t`, C99 7.19.6.1
- **`j`** — `intmax_t`
- **`hh`** — `char`; a second `h` just set SHORT again, so no
  truncation happened at all

### The failure mode is the whole finding

An unrecognised conversion falls out of the `while(tfl = tflag[...])`
loop with `s` still pointing at the modifier letter, and reaches

```c
if(ocvt[*s]) nprint += (*ocvt[*s++])(f, &args, flags, width, precision);
else if(*s){
	_putc_impl(*s++, f);
	nprint++;
}
```

so it prints the letter and moves on **without consuming an argument**.
`printf("%td", n)` therefore did not print a wrong number. It printed
the literal text `td`, and left `n` in the `va_list` — so **every
conversion after it in the same format string took the wrong
argument**. A `%s` after a `%td` reads a string from an integer.

*A conversion that prints garbage is a bug in one value. A conversion
that eats no argument is a bug in every value after it.*

### How it surfaced: every diff on the system was corrupt

GNU diffutils prints every line number through its own macro:

```c
src/system.h:115   #define pI "t"
src/util.c:1223    fprintf (outfile, "%"pI"d%c%"pI"d", trans_a, sepchar, trans_b);
```

so `print_number_range` is `"%td%c%td"`. Every position line in every
diff this system has ever produced came out as garbage. In bash's suite
log, `1,2d0` reads

```
t d \x01 t d d t d
```

— `td` for each of the three numbers, the literal `d` surviving as the
change letter, and the `%c` separator receiving `trans_a` (1) instead
of `','`, so it printed `chr(1)`.

**The corruption was arithmetically checkable, and that is the only
reason it could be read at all.** Three hunks decode exactly:

| in the log | `%c` byte | so `trans_a` was | and the hunk starts at |
|---|---|---|---|
| `td^Atddtd` | 0x01 | 1 | line 1 |
| `td(tdctd,td` | 0x28 / 0x2C | 40 / 44 | lines 40 and 44 |
| `tdM-9tdctdM-;td` | 0xB9 / 0xBB | 185 / 187 | lines 185 and 187 |

Each one matches the first `<` line of its own hunk. *A wrong value
that can be decoded back to the right one names the mechanism, not just
the fault.*

### Size

`grep` over `sys/src/external` for literal uses:

```
1439  %z*     <- already worked
 156  %td      196  %t*  total
  97  %jd      167  %j*  total
  36  %hhx      46  %hh* total
```

So roughly **370 broken conversion sites** across coreutils, gnulib,
diffutils, patch, bison, tar, flex, pcre2, grep and sed.

**Two things kept it hidden.** First, `z` — by far the commonest — was
the one modifier someone had already added, so `size_t` printing never
misled anyone. Second, **the `PRI*` macros dodge it entirely**:
`sys/include/ape/inttypes.h` spells `PRIdMAX` as `"lld"` and `PRIdPTR`
as `"lld"`, not `"jd"`/`"td"`, so only a literal `%j`/`%t`/`%hh` in
source was affected.

### And the library already knew

**`stdio/vfscanf.c` has handled all three since it was written** — its
switch carries `case 'j'`, `case 'z'` and `case 't'`, with the right
pointer types. The library understood these modifiers on the *input*
side and not on the output side. Third time in this tree the library
contained a working version of the thing it could not do, after
`mktemp` ignoring `__randname` in its own directory and `getcwd` beside
`get_current_dir_name`.

### The fix

`tflag['j'] = VLONG` statically (`intmax_t` is `long long` on every
target here); `tflag['t'] = LONG` statically and promoted beside `z` in
the same `sizeof(void*) == sizeof(long long)` test, because kencc's
`long` is 32-bit on amd64 while `ptrdiff_t` is 64; and a `CHAR` flag
with an `hh` rule mirroring the existing `ll` rule, read in `ocvt_n`
and both arms of `ocvt_fixed`.

`vfwprintf.c` needs no change — it narrows the format and calls
`vfprintf`.

`_printfmark()` is the version marker, so `printfmod-test` will not
link against a libap predating this.

### Measured, not argued

`sys/lib/tests/printfmod-test.c`: six sections, 0 failures on glibc.
**Section 4 is the one that matters** — it puts a second conversion
after the first and asks what *that* one printed, because an
implementation that got the number right and the argument wrong passes
every other section. Section 6 is the regression control: `%zu` already
worked, so a fix that rebuilt the table wrongly would show up there and
nowhere else.

**CONFIRMED ON THE VM**: `_printfmark = 1`, all six sections PASS,
**0 failures**. The marker is what makes that readable -- the test
could not have LINKED against the libap that had the bug, so a stale
library would have given a link error rather than a pass. Fifth time
that idiom has paid, after `_sock_listenmark`, `_execmark`, `_ttymark`
and `_getcwdmark`.

And the tables and the cracking loop were lifted verbatim into a host
program and **run**, old beside new: **5 failures before, 0 after**,
with `%zu`, `%hd`, `%lld`, `%ld`, `%Lf` and plain `%d` identical both
ways. The old run reports `conv='t'` — the conversion character *being*
the modifier letter, which is exactly the `td` on screen.

### What it does NOT explain

**No test result changes.** `diff`'s exit status and its `<`/`>` lines
were always right; only the position headers were garbage, and the
suite compares by whether the diff is empty. This is a real and broad
library bug that the suite *found*; it is not why any test fails.

It is also **not** `date`'s crash — `gnulib/strftime.c` and `time_rz.c`
use none of these modifiers (the one grep hit there is a comment).

## malloc/ — the watchdog made `malloc` unreplaceable, and f2c found it

A `mk distclean` and full rebuild, the first since the heap watchdog
went in:

```
pcc -c ... external/f2c/src/malloc.c
6l -o 6.out main.6 init.6 ... malloc.6
malloc: /amd64/lib/ape/libap.a(_malloc_watchinit): redefinition: malloc
(2416)  TEXT   malloc+0(SB),$72
mk: 6l -o ... : exit status=6l 7334524: error
```

### The mechanism, and it is a dependency direction

`plan9/callmain.c`'s `_apemain` calls `_malloc_watchinit()` once, after
`_envsetup()` and before `main`. That function lived in
`malloc/malloc.c` — **which also defines `malloc`, `free`'s arena, and
`wd_fail`.** A reference from `_apemain` is a reference in *every* APE
binary, so the linker pulled `malloc.$O` out of `libap.a` for every
program in the tree.

**f2c supplies its own allocator.** `external/f2c/src/malloc.c` is
upstream's optional replacement; upstream's `makefile.u` ships it OFF —

```
MALLOC =
# To use the malloc whose source accompanies the f2c source, add malloc.o
# ... some other systems do not tolerate replacement of the system's malloc.
```

— and `mkfile.plan9`, which APExp's mkfile follows, turns it on. That
had been fine for years, because **nothing in libap had ever referenced
a symbol only `malloc.$O` defines**, so the linker took f2c's `malloc`
and never looked at libap's object at all.

*The watchdog silently removed the ability of any APE program to supply
its own allocator.* Eleventh time in this campaign an instrument has
been the visible fault, and the first whose damage was to the BUILD
rather than to a measurement.

### Why it arrived rounds late

**`mk install` rebuilds `libap.a` without relinking programs already
built against it.** That rule is already in `CLAUDE.md` as "a libap fix
can sit unused for rounds" — and it has a second edge nobody had
written down: *so can a libap BREAKAGE.* Only a full `distclean` relink
could surface this, and by then the change that caused it was many
rounds back with nothing nearby to blame.

### The fix

`malloc/mallocwatch.c` now owns `_malloc_wdmax`, `_malloc_watchinit()`
and the two hand-rolled formatting helpers; `malloc.c` keeps `wd_got`,
`wd_calls`, `wd_note()` and `wd_fail()` and declares the shared three
`extern`. The arrows now read

```
callmain.$O    -> mallocwatch.$O          (and no further)
malloc.$O      -> mallocwatch.$O          (reads _malloc_wdmax)
mallocwatch.$O -> getenv, write           (never malloc)
```

**A program with its own allocator still runs `_malloc_watchinit()`** —
it sets a variable nothing in that program reads, which is exactly what
"the watchdog is off here" should look like, rather than a link error.
`mallocwatch.c` must never call `malloc`, directly or otherwise, or the
cycle returns; `getenv` is a plain scan of `environ` and `write` is a
system call, which is the whole of what it uses.

**f2c's own malloc is left ON, deliberately.** Turning it off would
also make the error go away, and would be the wrong fix: it would hide
the regression instead of repairing it, and would leave the tree in a
state where *no* program may replace the allocator. The split restores
a property; disabling f2c's module would only dodge one instance of
losing it.

### The sweep

Three files in `external/` define `malloc` at column 0:

| file | built? |
|---|---|
| `f2c/src/malloc.c` | **yes**, via `mkfile`'s OFILES |
| `bash/lib/malloc/malloc.c` | no — `USING_BASH_MALLOC` is `#undef` and it is not in OFILES |
| `libzip/regress/malloc.c` | no — `regress/` is not built |

And the other direction is exhaustive by inspection: `_apemain`
references exactly **two** symbols, `_envsetup` and
`_malloc_watchinit`. `_envsetup.c` defines nothing a program would
replace, so f2c was the only casualty and there is no second one
waiting.


---

## A descriptor arriving poisoned from an exec

*Moved verbatim out of `CLAUDE.md` when that file
was split for 0.6.  Only the one-line consequence stayed behind there;
this is the whole record, including the wrong turns.*

**A DESCRIPTOR ARRIVED POISONED FROM AN EXEC, and it was every APE
program, not bash and not vts.** bash under vts printed its prompt and
exited 0 with no read of fd 0 ever reaching the server. One
instrumented run: `_startbuf: EIO, FD_BUFFEREDX fd=0 flags=42`, then
`select: -> -1`. readline's `rl_getc()` guards its `read()` with
`if (result >= 0)` on what `select()` returned, so a negative answer
means the read never happens and readline calls it EOF.
**The chain is ordinary**: readline `select()`s on fd 0, so libap
buffers it (`FD_BUFFERED`); `fork()`'s child runs `_detachbuf`, which
turns that into `FD_BUFFEREDX`, "poisoned"; and `execve` wrote the
flags word **verbatim** into `/env/_fdinfo`, where the new image's
`sfdinit` applied it **verbatim**. So any program started by an APE
parent that had ever select()ed on a descriptor inherited it
unreadable. **It only became reachable when `READLINE` was turned on**
-- nothing here had ever asked select() about a terminal before. *A fix
that makes a process reach code it never reached before can expose
anything on that path*, twice now.
Fixed in the CONSUMER (`sfdinit`), beside the existing `FD_ISTTY` and
`FD_ISREG` scrubs, because a child cannot trust those bits whoever
wrote them. `bufexec-test.c` is the regression test and calls
`_fdinfomark()`, so it **will not link** against a libap predating the
fix. **CONFIRMED on the rebuilt library**: `_fdinfomark = 1`, both
calls reach the descriptor, 0 failures.
**Not fixed, and the same run gave it its first measurement**: the
child's read answered `errno 3` = **EWOULDBLOCK** where glibc's reads
all six seeded bytes, so the parent's copy process -- still alive and
reading the same open file -- had them. Parent and child compete;
inherent in select() being a copy process, and its own round. The test
now carries a bounded PROBE (asserting nothing) that waits and says
whether the bytes ever arrive, because one non-blocking read cannot
tell "taken" from "not yet here". **gcc caught the first version of
that probe being worthless** -- run unconditionally it found nothing on
glibc *because the earlier read had already taken the six*, and
announced a loss that had not happened.
**Four rounds of diagnosis and vts was innocent from the first**, which
is the part worth keeping: `chatty9p` said no read ever arrived;
`fd2path` said the descriptor was right; **`SHELL=/bin/rc` gave a
prompt that stayed** and put the fault on the APE side in one command;
then `$APEXP_DEBUG` named the flag. *Three of the four were controls
rather than measurements of the thing itself, and each was cheaper than
the reading it replaced.*
**Two more found on the way, both recorded as found-not-measured**:
`_startbuf` never checked its `_RFORK`, so a failed fork left the
parent waiting for ever on a rendezvous with a process that did not
exist; and `ioctl(FIONREAD)` stored `*(long*)arg` where every caller
passes an `int *`, writing eight bytes and smashing four of the
caller's frame.


---

## `st_rdev` was 0 for every file, and it made `cmp` silent

```
  bash-5.3$ cmp bacon.bac.c src/bacon.bac.c
  bash-5.3$ ls -l bacon.bac.c
  -rw-r--r-- 1 glenda glenda 529640 Sun 22 19:10 bacon.bac.c
  bash-5.3$ ls -l src/bacon.bac.c
  -rw-rw-r-- 1 glenda glenda 531079 Sun  4 03:05 src/bacon.bac.c

  term% cmp bacon.bac.c src/bacon.bac.c
  bacon.bac.c src/bacon.bac.c differ: char 17
```

**Two files of different sizes that differ at byte 17, and APE's `cmp`
said nothing.** Plan 9's own `cmp`, one window over, answered. *A
comparison program that cannot report a difference is the purest form of
a check that cannot fail* -- and this tree runs `cmp` in its own
recorded instructions, so every one of those had been silently passing.

### The chain, and every link was read rather than guessed

1. `_dirtostat` set **`s->st_rdev = 0;`** for every file, unconditionally.
2. gnulib's `same_file` (`diffutils/src/system.c:26`) is dev+ino, and
   then a SECOND arm: *"Two character special files describe the same
   device if st_rdev is the same ... They have the same contents, so
   treat them as the same."* **With st_rdev a constant, that arm says
   yes to every pair of char specials.**
3. `cmp.c:336` asks whether its own stdout is `/dev/null`, so it can
   skip the work of describing a difference nobody will read:
   `fstat(STDOUT) && S_ISCHR(outstat) && stat("/dev/null") &&
   same_file(&outstat, &nullstat)` -> `comparison_type = type_no_stdout`.
4. Under a terminal stdout is `/dev/cons`. `_dirtostat` gives it
   `S_IFCHR` (`FD_ISTTY`, or `d->type != 'M'`), and `/dev/null` is a
   char special by the same line. Both rdev 0, so step 2 returns true.
5. **cmp concluded it was writing to the bit bucket and compared the two
   files in total silence.**

*The exit status was still right, which is what made it survive: nothing
in the failure is visible unless someone reads `$?` or runs the native
`cmp` beside it.*

**`diff` has a second victim at `diff.c:1300`**: inside a recursive
diff, `if (file[0].stat.st_rdev == file[1].stat.st_rdev) return
EXIT_SUCCESS;` for two non-regular files -- so `diff -r` would call
every pair of device files identical without reading either.

### The value is not invented

Plan 9 has no device numbers, and *"do not invent semantics"* is the
rule that stops this becoming a fabrication. But st_rdev's actual
contract -- **shared by every name that reaches one device, different
for any two distinct ones** -- is exactly what a qid is: a bind gives
two paths one qid, and `/dev/cons` and `/dev/null` have different ones.
So `st_rdev = d->qid.path` for the char and block cases, 0 otherwise,
since POSIX leaves it unspecified for everything else. On this system
two char specials are the same device **if and only if they are the same
file**, and that is a true sentence about Plan 9 rather than a
convenient one.

**`rdev-test.c` is the instrument**, and it transcribes `same_file()`
verbatim rather than describing it -- *the whole question is what THAT
function answers, and a paraphrase would be a different test*. 0
failures on gcc; the old behaviour replicated beside it gives **exactly
1**, section 1, with section 0's dev+ino control still passing, which is
what says the instrument isolates the right arm. `_rdevmark()` is the
version marker, the eighth use of the idiom and the one it matters most
for, since the bug it guards against is one whose entire symptom is that
nothing is printed.

## And section 0 measured a second bug: `ino_t` is 16 bits

`sys/include/ape/sys/types.h:16-17`:

```c
	typedef	unsigned short	ino_t;
	typedef	unsigned short	dev_t;
```

**One definition each, and `struct stat` uses them for `st_dev`,
`st_ino` and `st_rdev`.** A Plan 9 qid path is 64 bits and
`_dirtostat` assigns `s->st_ino = d->qid.path`, so **st_ino is that
path truncated to sixteen bits** and two unrelated files are "the same
file" to every POSIX program once a server holds more than 65536 of
them.

***THE APExp TREE IS 64799 FILES.*** 64723 tracked, 64799 on disk,
against a 65536 pigeonhole -- so this is not a theoretical bound being
quoted at a hypothetical filesystem. *The repository is 1.1% short of
guaranteeing a collision inside itself*, and any file server holding it
plus anything else is already past.

**What reads dev+ino**: `same_file` in diffutils (so `cmp` and `diff`
refuse to compare a file with itself -- and would wrongly refuse a
collided pair), `find`'s loop detection, `du`'s hard-link accounting,
`fts`, `tar`'s hard links, and **this library's own
`_sock_listenpid.c`**, which was keyed on dev/ino precisely because a
descriptor NUMBER is retired by `dup2()` -- and whose recorded failure
was a stale entry SIGKILLing the wrong process.

**RECORDED, NOT FIXED, and the reason is the cost rather than doubt
about the finding.** Widening either typedef moves every field after it
in `struct stat`, which is an ABI change: every binary in the tree has
to be relinked, so it needs a `mk distclean` and it needs to go in a
release where that is already mandatory. It is one line of
`sys/include/ape/sys/types.h` plus that rebuild. **Section 0 of
`rdev-test` prints both widths and both inodes**, so a run says which
world it is in instead of leaving it to be assumed.

### Widened, and what followed it

**`ino_t` and `dev_t` are `unsigned long long` now**, and `struct stat`
goes **88 bytes to 104** -- every field after `st_ino` moves, so this is
an ABI change and wants the `mk distclean` that 0.6 already required
for `-J`.

***WIDENING A TYPEDEF ONLY REACHES THE COPIES DECLARED WITH IT***, which
is the half that would have been missed:

- **`include/priv.h`'s `Rock` held `unsigned long dev, inode`** -- 32
  bits on kencc -- so it truncated a qid independently of whatever
  `<sys/types.h>` said, and would have gone on truncating afterwards.
  `dev_t`/`ino_t` now. `_sock_listenpid.c` was already written with the
  typedefs and needed nothing.
- **`plan9/acidlib`'s `stat` aggregate was ALREADY STALE, and by a long
  way**: `sizeofstat = 28`, no `st_rdev` at all, a 32-bit `st_size` at
  12 and three 32-bit times -- a `struct stat` from several ABIs ago.
  *`acid` has been printing the wrong fields of every struct stat it was
  asked about, quietly, for as long as anyone has been asking*, and a
  debugger's own struct description is exactly the place nobody checks.
  **The replacement is not hand-computed**: `pcc -c -a` emits acid for
  every struct a translation unit lays out -- it is what `mkone`'s
  `%.acid` rule runs -- and `tmp/abi-bf-after.acid` is a committed dump
  from the VM, so the offsets and the format letters came from the
  COMPILER and were only adjusted for the two widened typedefs. (`'W'`
  64-bit unsigned, `'V'` 64-bit signed, `'D'` 32-bit signed, `'u'`/`'d'`
  16-bit -- read off that dump rather than recalled. `size_t iov_len` is
  `'W'`, which is what pins it.)
  **The three times are spelled as their `tv_sec`** rather than as a
  `timespec`, because this acidlib defines no such aggregate and a
  reference to one it has not got would break the file for every APE
  program.
  ***AND THE EXPLANATION IS NOT IN THE FILE, DELIBERATELY.*** No acid
  file anywhere in this tree carries a comment, `cc/acid.c` never emits
  one, and `acid` itself is not vendored here, so there is no way to
  check the syntax short of running it. *A comment whose syntax is
  unverified, in a file read by every debugging session, is the
  `<termios.h>` glob again* -- the explanation lives here instead.

### Two things the widening FIXES rather than costs

- **`<sys/sysmacros.h>`** is musl's and its `major`/`minor`/`makedev`
  already assume a 64-bit `dev_t` -- `(x)>>31>>1`, `<<32` -- so they
  have been nonsense for a 16-bit one since the day they were imported,
  and become correct without being touched.
- **perl's hand-maintained `config.h` already declared the truth**:
  `ST_DEV_SIZE 8`, `ST_INO_SIZE 8`, both `_SIGN 1`. *A third
  hand-maintained capability file disagreeing with the library, and the
  first one where the file was right* -- bash's got the same class wrong
  in both directions. **The mismatch was harmless rather than silently
  wrong**, and saying which matters: those symbols steer perl's choice
  of representation for the value, not the offset it reads from, so perl
  got the correct two bytes and merely over-provisioned for them. What
  perl did share with everything else was the collisions.

**The sweep for the opposite hazard came back clean**: a widened field
printed through a narrow conversion. Four hits in the whole tree, none
of them built -- `readline/examples/rlfe`, `bash/examples/loadables`,
and two `(int)sizeof` probes inside perl's `Configure`, which APExp does
not run.


---

## poll(): three POSIX rules, and two of them can spin a caller

**Found while reading why `xz` hangs, and they are wrong whether or not
they are xz's hang.**

1. **THE RETURN VALUE IS A COUNT OF ENTRIES, NOT OF BITS.** POSIX:
   *"poll() shall return the number of pollfd structures that have
   selected events (nonzero revents)"*. This returned `select()`'s
   value, which counts BITS ACROSS THREE `fd_set`s -- so one descriptor
   ready for both reading and writing counted **twice**, and poll could
   report a number larger than the number of entries it had marked.
2. **A NEGATIVE fd WAS SKIPPED WHEN BUILDING THE SETS AND NOT WHEN
   READING THEM.** The first loop has `if(p->fd < 0) continue;`; the
   second went straight to `FD_ISSET(p->fd, &rfds)` -- out of bounds,
   and whatever it found became a `revents` the caller believed. *The
   asymmetry between two loops over the same array is the whole bug.*
3. **POLLNVAL did not exist**, so one closed descriptor failed the whole
   call with EBADF where POSIX marks that entry and answers the others.

### Why 1 and 2 are spins rather than wrong answers

`xz/file_io.c`'s `io_wait()` is, in full, `while(true){ ret =
poll(pfd,2,timeout); if(user_abort) ...; if(ret==-1) ...; if(ret==0)
return TIMEOUT; if(pfd[0].revents) return MORE; }` -- **nothing in the
fall-through path**: no sleep, no progress. Any poll that returns a
positive number without setting `pfd[0].revents` turns it into a
busy-wait, which is exactly the reported *high load and frozen*. Both
defects produce that shape, and xz passes `user_abort_pipe[0]` as
`pfd[1]`, which is **-1 whenever that pipe was not created**.

***THIS IS NOT CLAIMED AS xz's BUG.*** The rules are wrong on their own
evidence; whether xz stops hanging is a separate measurement and the
only one that settles it. **And `lz4` hangs too while using neither
`poll` nor `select` nor `O_NONBLOCK`** -- one grep, and it says the two
failures share no mechanism at this level, so there are at least two
faults and this is at most one of them. *Reading them as one story would
have cost a round.*

**`poll-test.c`**: 15 checks, 0 on gcc; the replaced code beside it
reports **4**, and section 1 is the one that matters -- `poll returns 1,
not 2` answers **2**, a positive return with a single entry marked.
**Section 1 had to be rewritten to be reachable at all**: it used a
PIPE, whose read end is readable and not writable, so the bit-count
defect could not arise and the check could not fail. A regular file
opened read-write is ready for both, which is what exposes it.
*Defect 2 is deliberately absent from that control*: `FD_ISSET(-1, ...)`
is undefined behaviour, so replicating it on the host risks a crash
rather than a failure, and the test says so instead of pretending.

### What is still open on the archivers

- **`xz` hangs COMPRESSING seven bytes.** The downloaded sample is
  exonerated -- a file holding the word `sample` cannot be a corrupt
  archive -- so the fault is ours either way.
- **`lz4` froze decoding and left an EMPTY output.** Its earlier
  `Decoding file sample.txt` was not a pass: *it says the program
  started, not that the bytes came out right*, which is why that line
  was recorded as "not yet a pass" rather than as success.
- **Neither has been confirmed fixed, and `pcc -9` is NOT available as
  an A/B here**: rebuilding one package under the old layout rule
  against a `-J` libap is the silent ABI split this tree has a rule
  about, so that cannot separate "`-J` broke it" from "it never worked".
- **The instrument is `ratrace`**, and `ps` STATE first: *constant light
  CPU is a wait, a pinned core is a loop*. A spin either shows one
  syscall repeating -- which names it outright -- or shows none, which
  says it is a compute loop and sends the next step to `acid` and
  `stk()`. Both have paid here before.

### And `select()` did not report a regular file readable

**`poll-test` section 1 on the rebuilt tree: 1 failure.** A regular file
opened read-write, asked for `POLLIN|POLLOUT`, answered **`POLLOUT`
alone** -- `poll` returned 1, so `revents` was nonzero but not both.

The write side is right by accident: `select()`'s comment is literally
*"check wfds; for now, we'll say they are all ready"*. The read side is
not. **`select()` buffers every requested read descriptor through a copy
process, a regular file included**, and the readiness loop then answers
from `b->n` and `b->eof` -- both zero until that copy process's first
read COMPLETES. So the bit was CLEARED and the file reported not
readable, for as long as that took.

**POSIX says a regular file is always ready to read, without
qualification** -- at end of file too, where the read returning 0 is
itself the answer. It cannot block, so there is nothing for a copy
process to wait for, and buffering one was worse than pointless.
`_isregular()` is shared out of `read.c` rather than written twice,
because this is the same rule read() already follows for the same
reason: *O_NONBLOCK does nothing to a regular file, and neither does
watching one.* An exceptional condition is likewise impossible on one,
so `efds` is cleared rather than reported.

**It is a live candidate for xz's hang and is NOT claimed as it.** xz
sets `O_NONBLOCK` on a redirected stdin -- a regular file -- and polls
it for `POLLIN`; a select that answers "not readable" sends `io_wait`
round a loop whose fall-through has no sleep in it. *That is a
prediction with an outcome attached*: if the hang survives this, the
select answer was not the cause and the next step is `ratrace` on the
spinning process, which separates a repeating syscall from a compute
loop in one run.

**The test says which bit now.** It printed only `0 want 1`, and
deducing *which* of POLLIN and POLLOUT was missing cost a round trip to
the other machine. It prints both bits and the return value before
asserting on them -- *a failure should name itself*.

**NOT COMPILED ANYWHERE**: `_buf.c` is Plan 9's, so the first build of
this is the VM's, the same weaker position every `cc/` change ships
from.

#### THE PREDICTION FIRED, AND SO DID A SECOND ONE NOBODY HAD WRITTEN DOWN

Both halves of the paragraph above came back, and they came back
opposite ways.

**xz still hangs**, so the refutation condition fired exactly as
written: *the select answer was not xz's cause.* The new datum is the
shape of the load -- `l` lower than before but **`s` pinned at the
maximum** -- and this file's own rule separates those two: a pinned
*system* figure is a SYSCALL LOOP, not a compute loop. So the next step
is the one already named, `ratrace` on the spinning process, and the
`acid`/`stk()` branch is now the unlikely one.

**And the fix broke wish.** The same rebuild that put `poll-test` at 0
put Tk's suite at a **white window frozen on `bell.test`**, the first
file of 97. The two are one thing:

- `PollP9Events` (`tk/plan9/tkPlan9Event.c:237`) does a **zero-timeout
  `select`** on `/dev/mouse` and `/dev/cons` and then, on `FD_ISSET`,
  calls `tkp9_readmouse` -- which is a plain blocking `read` of 49
  bytes (`tkPlan9DrawImpl.c:711`).
- The new arm reports a regular file readable **without arranging for
  anything to read it**, which is sound only if the file genuinely
  cannot block.
- `_isregular` does not say that. It says `S_ISREG`, and **on Plan 9
  `S_IFREG` is `_dirtostat`'s FALLBACK rather than a fact**: with no
  device-type bit to read it takes `Dir.type` -- directory, then `|`
  and `s`, then *anything that is not `M`* is a character special, and
  everything remaining, meaning **every file reached through a 9P
  mount**, is called regular. rio serves `/dev/cons`, `/dev/mouse`,
  `/dev/winname` and `/dev/snarf` from its own file server.

So wish asked whether the mouse had moved, was told yes, and read it.
*A white window is what a first poll that never returns looks like* --
the event loop blocked before anything was drawn.

**THE PREDICATE WAS THE BUG, NOT THE RULE.** POSIX's statement about
regular files is still right and `poll-test` still asserts it. What was
wrong is that two different questions were answered by one function
because they happened to have the same name on Unix:

| question | who asks | answer on Plan 9 |
|---|---|---|
| does `O_NONBLOCK` apply here? | `read()` | `S_ISREG` is exactly right |
| can this file block? | `select()` | `S_ISREG` is far too broad |

`_selregular` in `unistd/read.c` is the strict form, and **the
discriminator is LENGTH, chosen because the fallback is safe rather
than because it is pretty.** A Plan 9 device file reports length 0; a
file whose readiness anyone cares about does not. An empty regular file
loses the fast arm and takes the old buffered path -- *whose bug is a
RACE and not a wrong answer*, since its copy process reaches end of
file at once. The cost of being wrong in that direction is latency.
It re-stats rather than caching, because a file grows, and the price is
one `fstat` against a function whose other arm **forks a process**.

**`devreg-probe.c` is the instrument and it has no host form**, since
the subject is rio. It prints, for an ordinary file, an empty one,
rio's four and three kernel devices: the `S_IS*` kind, the length, and
what a zero-timeout `select` says. **Section 0 is the control and
section 2 is the question**, and the header writes down what would
refute it: `/dev/mouse` reported `chr`, or reported `REG` and *not
ready*, means the freeze is something else and this whole section is
wrong. *A mechanism argued from source alone runs about one in eight
here, and this one has not been measured yet.*

**The honest statement of the release position**: the narrowing is
believed to restore wish and is unproven; the `poll()` entry-count,
negative-fd and `POLLNVAL` fixes beside it are independent of all of
this and were confirmed on the VM at 0 failures.

## thread/: xz's hang was pthread_create, and it was three bugs

**Two acid stacks named in one run what two rounds of reading poll(),
select() and O_NONBLOCK had not.** The instrument was `ps` first, as
this file's own rule says -- *constant light CPU is a wait, a pinned
core is a loop* -- and the `ps` line was the unusual half:

```
glenda  79206  0:18  0:34  364K  Ready    xz
glenda  79207  0:00  0:00  364K  Rendez   xz
```

**Two processes, and the SYSTEM figure is the larger one.** Then
`acid`:

```
79207:  _RENDEZVOUS <- pthread_create+0x63 <- mythread_create
                   <- initialize_new_thread <- get_thread
                   <- stream_encode_in <- lzma_code <- main
79206:  _PREAD <- _NSEC <- nsec <- clock_gettime
               <- pthread_cond_timedwait+0x40 <- mythread_cond_timedwait
               <- wait_for_work <- stream_encode_mt <- main
```

***xz IS MULTITHREADED*** (`liblzma/common/stream_encoder_mt.c`), which
is the fact the whole investigation had been missing. Nothing about
poll or O_NONBLOCK was ever relevant.

### The three bugs

**1. The child's rendezvous had no partner.** `pthread_create` ended:

```c
	case 0:
		_RENDEZVOUS(tag, (void *) 0);
		p = f(arg);
		pthread_exit(p);
	}
	return 0;
```

-- and `grep -n _RENDEZVOUS thread/*.c` finds **that one call and no
other**. The parent fell straight through to `return 0` and never
answered. So **every thread this function ever created blocked before
reaching its start routine, while its creator was told the call had
succeeded.** That is 79207: xz's first worker, parked in the handshake
at 0:00 of CPU, while xz waited for work nobody was going to do.

*The handshake is not decoration, and that is how its missing half is
identified rather than guessed.* `pthread_exit` does
`_pthreadget(pthread_self())` and **asserts** the result is non-null;
`pthread_join` looks the thread up the same way. So the parent must put
the child's pid in the `Thread` record before the child runs any of its
own code, and `_pthreadsetpid` already existed for exactly that **with
no callers anywhere**. A function nobody calls, next to a rendezvous
nobody answers, is one unfinished edit.

**2. `*t` was never written.** The out parameter was unused, so every
caller handed whatever was on its stack to `pthread_join`.

**3. `attr != NULL` returned EINVAL, and libap itself always passes
one.** `thread/cond_timedwait.c:107` does `pthread_attr_init`,
`pthread_attr_setdetachstate(PTHREAD_CREATE_DETACHED)` and then
`pthread_create(&tid, &attr, ...)` -- rejected out of hand. So
**`pthread_cond_timedwait` returned EAGAIN without ever waiting, on
every call, for its whole existence.** `wait_for_work` is a loop; an
instant return makes it a busy one; each turn costs a `clock_gettime`,
which on Plan 9 is a `_PREAD`. **A spin made of syscalls -- which is
exactly why `s` was pinned and `l` was not.** The two figures were the
diagnosis and they were read correctly a round before the cause was
found.

***AND `pthread_ext.c` SAID SO IN A COMMENT.*** "pthread_create() in
APExp currently returns EINVAL if attr != NULL. These stubs allow code
that initialises and destroys attributes to compile and link." That was
accurate when written, and then a second libap file was written against
the stubs. *A stub that lets a program LINK is not a stub that lets it
RUN*, and the distance between the two was measured here in a pinned
system load. It is the capability-present-and-not-declared family
wearing its other face: **declared and not present.**

### What is fixed and what is not

The parent now calls `_pthreadsetpid`, writes `*t`, and answers the
rendezvous; the attr is accepted. **Every attribute remains a no-op and
`detachstate` in particular is NOT honoured** -- a detached thread
still leaves a `Waitmsg` for somebody to collect. *Rejecting the attr
never made detachstate work, it only made the call fail*, so this
trades a loud wrong answer for a quiet incomplete one, and the
incompleteness is in the release notes rather than implied.

`RFMEM` shares data and bss, which is where `privileges[]` lives, so
both ends see the same record and the same tag. **The stack is not
shared** -- `dupseg()` gives `SG_STACK` a new segment whatever RFMEM
says -- so the parent returning through the frame does not disturb the
child sitting in it. That is also why 79207's stack showed its
creator's frames.

### THE CLAIM THAT lz4 AND xz SHARE NO MECHANISM IS WITHDRAWN

CLAUDE.md carried, in capitals, *"ONE GREP SAYS THEY SHARE NO
MECHANISM: lz4 uses neither poll nor select nor O_NONBLOCK"*. That grep
was true and it answered the wrong question -- it ruled out three named
mechanisms and was read as ruling out all of them. **`lz4` has
`programs/threadpool.c`, `cmd/lz4/mkfile` compiles everything with
`-DLZ4IO_MULTITHREAD`, and `threadpool.$O` is in the link.** So both
archivers go through `pthread_create`, and a worker that never reaches
its start routine is precisely "froze and left an EMPTY output".

**A prediction with its refutation attached, written before the run:**
if lz4 still hangs after this rebuild, they are two bugs after all and
this paragraph is wrong. `zstd` is in the same position untested
(`lib/common/pool.c`).

*The rule this cost a round to restate: a grep that finds nothing has
ruled out what you grepped for and nothing else.*

## unistd/fsync.c: the stub that answered FAILURE, and deleted files

With the pthread fixes in, `xz -c <sample.txt >/tmp/t.xz` stopped
hanging and produced 72 bytes. `unxz /tmp/t.xz` then decompressed it
and printed

```
unxz: /tmp/t: Synchronizing the file failed: Invalid argument
```

**and deleted the output.** libap's `fsync` was, in full:

```c
int
fsync(int)
{
	errno = EINVAL;
	return -1;
}
```

**This is the stub-answers-failure family**, which CLAUDE.md already
calls the single commonest bug in this tree -- `XLoadFont`, `wm title`,
`testembed`, `TkUnixSetMenubar`, `shutdown`, and now this. *A stub that
says "I failed" is not a stub that says "there was nothing to do."*

### Why it deleted the file rather than merely complaining

`io_sync_dest` (`xz/src/xz/file_io.c:484`) calls `fsync(pair->dest_fd)`
and returns true on any nonzero; `file_io.c:1207` turns that into
`success = false`; `io_close_dest(pair, false)` then REMOVES the
destination. `opt_synchronous` is `true` by default
(`xz/src/xz/args.c:24`), so **this was every `xz` and `unxz` on a named
file, every time.** The bytes were correct, written, and thrown away on
the way out.

*The message named the sync and the user lost the file*, which is about
as far apart as a symptom and a cause get -- and it is why this one was
worth the paragraph: nothing in "Synchronizing the file failed" says
"your output is gone".

### The right answer was already in libap, in a place that disagreed

`plan9/__p9_syscall.c:594`:

```c
	case SYS_fsync:	/* [STUB] Plan9 writes are synchronous; no-op is correct */
		(void)a1;
		return 0;
```

**Two files in the same library held opposite answers to the same
question, and the one programs actually call was the wrong one.** Plan
9 has no `fsync` because a write to a file server has already been
acknowledged by the server when `write` returns; there is no local
cache for the call to flush. *Nothing to do is not the same as cannot
be done.*

### What it answers now

0 for an open descriptor, EBADF for one that is not -- the fd check
copied from `read.c` rather than reinvented, because **a function that
cannot fail is its own kind of lie** and a test that only asked section
0 would pass against an `fsync` that returned 0 to everything.
POSIX permits EINVAL only for a file that does not *support*
synchronising; on this system every file supports it by already having
done it.

`fdatasync` was deliberately NOT added. Nothing in `external/` calls
it -- the only hits are gnulib's own `unistd.in.h`, gated on
`HAVE_FDATASYNC` -- and a new name in a public APE header has the whole
tree as its blast radius, for no measured need.

`fsync-test` is 0 on gcc and **1 on the replaced line**.

### fenv/ — the whole API is a stub, on every architecture

**No longer so: `fenv/fenv.c` is real on amd64 since 0.7 and on 386 since 0.8.**

Found by the 386 cross build, in the only way it could have been: by
the one architecture whose translated `fenv.s` would not even assemble.

**`grep -c '^TEXT'` over all six `arch/*/fenv.s` is 0.** `sys/src/ape/cmd/as`
rendered musl's `.globl name` and `.type name,@function` as COMMENTS and
emitted `name:` — and `8a/a.y`'s

```
|	LNAME ':'
	{
		$1->type = LLAB;
		...
	}
```

makes a bare label an **assembler-internal address**, not a symbol. Only
`TEXT`, `GLOBL` and `DATA` reach the object file.

So every one of those six objects is empty of symbols, and what answers
`feclearexcept`, `feraiseexcept`, `fetestexcept`, `fegetround`,
`__fesetround`, `fegetenv` and `fesetenv` in every APE program ever
built here is `fenv/fenv.c`:

```
/* Dummy functions for archs lacking fenv implementation */
```

which is musl's own fallback, **and it says so**. `fetestexcept()`
returns 0 to every mask, `fegetround()` returns `FE_TONEAREST`
unconditionally, `fesetround()` does nothing and reports success. In
musl the arch file is built *instead of* that one; here `fenv/mkfile`
and `arch/$objtype/mkfile` both contributed, and the member with
symbols won.

***This is the stub-answers-the-wrong-thing family and the widest
instance of it in the tree.*** The others were one call or one
subsystem; this is a whole C99 API answering plausibly on eleven
targets, and nothing anywhere diagnosed it, because a stub that answers
`FE_TONEAREST` is right most of the time by accident.

**What was done**: `fenv.$O` removed from all six `arch/*/mkfile`,
which unblocks the 386 build and **cannot change behaviour**, by
construction — an object defining no symbols cannot affect a link. Each
`.s` keeps a banner saying what it is, with `386`'s carrying the three
`as` bugs it exposed as well.

**What was NOT done**: real implementations. That is per-architecture
assembly with `TEXT` directives and the Plan 9 argument convention, and
`arch/386/getfcr.s` is the shape. **386's cannot come from musl's
source at all**: it reads `__hwcap` to choose between MXCSR and x87,
`__hwcap` exists nowhere in libap, and the five references in that file
are the only five in the tree. The 386 version is the x87 path, written
by hand.

**Two things this does not touch, and both were checked rather than
assumed.** The FP *environment* is still set correctly at process start
— `arch/amd64/main9.s:43` loads MXCSR `0x1f80` with FTZ and DAZ clear,
a real `TEXT` file on the startup path. **And the invariant in
`CLAUDE.md` had credited `fenv.s` for that load**, which is the wrong
file of the two and happens to be the one that does nothing; corrected.
*A note naming the wrong file is harmless until the right file turns
out to be empty.*

## A partial `munmap` destroyed the whole segment, by two routes

`p9_munmap` (`plan9/__p9_syscall.c`) looked its argument up in a table
keyed on the mapping's START address and nothing else, so neither shape
of a partial unmap was survivable:

  * a **head** trim passes the mapping's start with a short length, which
    *matched* the entry, so `_SEGDETACH` took the whole segment -- and
    the caller then went on using `addr + len` inside it;
  * a **tail** trim passes an *interior* address, which matched nothing,
    and the fallback was `_SEGDETACH(addr)` -- and Plan 9's segdetach
    takes any address IN a segment and detaches ALL of it.

Both routes to the same silent disaster, and neither a failure the
caller could see. **The idiom they break is how every POSIX program gets
an ALIGNED allocation**: map more than you need and unmap the overhang.
php's Zend allocator is built on it -- `Zend/zend_alloc.c`'s
`zend_mm_chunk_alloc_int` trims the head *and* the tail of an over-sized
mapping to land a 2MB-aligned 2MB chunk, and `zend_mm_chunk_truncate` is
a third trim on a live chunk -- which is how this was found. See
`docs/notes/php.md`.

**A Plan 9 segment is indivisible, so a trim cannot return the trimmed
pages.** What it can and must do is keep the range the caller still owns
valid, and release the segment once the caller has given all of it back.
So the entry now carries `base` -- what must eventually be detached --
separately from `addr`/`len`, what the caller still holds, and a trim
moves the second without touching the first. An interior hole would
split an entry in two, which a segment cannot express, so it releases
nothing and both sides stay live. **The cost is address space**: a
trimmed chunk holds its whole over-sized segment until it is freed,
which is why `mmaptrim-probe` section 0 matters -- if `_SEGATTACH`
already returns 2MB-aligned addresses, zend never trims and nothing is
held.

**And the unknown-address fallback is gone on purpose.** `_SEGDETACH` on
an address in no entry destroys whatever segment happens to contain it,
possibly a live one belonging to something else, to free a mapping we
are not sure we made. *Leaking is the direction a library should err
in*, and it is reachable only when the table's own `realloc` has already
failed.

Two instruments, deliberately split, because the question has two
halves: `sys/lib/tests/munmaptrim-xcheck.{c,sh}` is the bookkeeping, on
the host, against the real function text cut out by marker -- 6
sections, 0 failures, with the old rules replayed as controls (8
failures and 2) -- and `sys/lib/tests/mmaptrim-probe.c` is the platform.

### `ctime_r` was declared and implemented nowhere

Found by `apfunc-sweep.py` while answering php's `config.h` by hand:
`<time.h>:92` declares it, nothing defined it. That is the middle state
the sweep exists to find -- a `config.h` answers `HAVE_CTIME_R` from a
header probe, gets a yes, and the link fails at the end of a build, a
long way from the claim. Both halves were already reentrant, so
`time/ctime.c` now has their composition and nothing more.

*Noted in passing and NOT live*: `time/asctime_r.c:30` is
`return *__asctime_r(*tm, *buf);`, which could not compile anywhere, and
the file is commented out of `time/mkfile` -- which is why nobody has
noticed. Recorded so the next reader does not spend a round on it.

### And `asctime_r` was declared by no header, which `ctime_r` found

Adding `ctime_r` broke the libap build, and the break was not in
`ctime_r`:

```
ctime.c:80 incompatible types: "IND CHAR" and "INT" for op "RETURN"
warning: ctime.c:200 redeclaration of: asctime_r
```

Line 80 is `return asctime_r(&tm, buf);`, and **`asctime_r` was
declared by no APE header at all** -- defined at `ctime.c:200`, 120
lines further down its own file, and invisible to every caller
including the one in the same translation unit. So it was an implicit
`int` return and the `char *` came back truncated. *This tree's
oldest invariant, in a POSIX function that has been in libap all
along.*

**The warning is the tell and says the opposite of what it looks
like**: `redeclaration of: asctime_r` at the DEFINITION is kencc
objecting to the implicit declaration *it had just created at line
80*, not to anything in a header. Read that way it is a second
statement of the same fact rather than a separate complaint.

`<time.h>` declares it now. `apfunc-sweep.py`'s `external/` grep found
56 files mentioning the name and every one is gnulib's
`#undef asctime_r` / `_GL_WARN_ON_USE` pair, which a plain `extern`
does not disturb; nothing declares it as anything else.

***AND `apdecl-sweep.py` RAN CLEAN OVER IT***, which is not a fault in
the sweep but its sharpest limit made concrete: it compares a call
against a DECLARED return type, so a function no header has ever heard
of has nothing to compare against and reads as an ordinary `int` call.
Its header says so now. **The question "what does libap DEFINE that no
header DECLARES?" is the inverse sweep and does not exist yet** --
`apfunc-sweep.py` asks it only for names it is given. A scan of
`time/*.c` by hand found `asctime_r` the only real omission there, the
other 43 unmentioned names being statics or declared in
`<sys/time.h>`/`<unistd.h>`.

### And the slot ceiling was five, so mmap stopped using segments

`mmaptrim-probe` section 0 failed three of its eight 2MB mappings.
Five 2MB mappings is 10MB, which is nothing, so the limit was never
memory. Section 0b separates the two readings, with the prediction
written down before the run -- *slots give the same small count at
every size, address space gives a count falling as 1/size* -- and
9front/amd64 answers:

```
  1044480 bytes each: 64 live (hit the array's end)  (63 MB held)
  2097152 bytes each:  5 live                        (10 MB held)
 16777216 bytes each:  5 live                        (80 MB held)
```

**The same count at eight times the size, for eight times the memory.**
The limit is segment slots, and there are five. The smallest size is
the control: it is below `SEG_THRESHOLD`, so it is malloc-backed,
takes no slot, and runs to the array's end.

***THE PROSE ABOVE THE CONSTANT ALREADY SAID SO.*** `__p9_syscall.c`
opened with "Plan9 allows only ~8 segments per process (NSEG in the
kernel). Using segattach for every mmap quickly exhausts this limit"
-- and then set `SEG_THRESHOLD` to 1MB, which spends a slot on
anything a program is at all likely to allocate. *The limit was known
and the constant was chosen as though it were not.* At 1MB, php's Zend
allocator -- 2MB chunks -- would have stopped at about 10MB of heap.

***AND THE NUMBER IS CONFIRMED INDEPENDENTLY, AT 64KB.*** Section 0c
calls `_SEGATTACH` in a loop rather than going through `mmap`, and
gets **5** -- the same five, now over a 256-fold range of sizes and a
total of 320KB, which leaves no reading in which memory or address
space is the limit. It also says the ceiling did not move when
`SEG_THRESHOLD` did, which is the point of asking the kernel rather
than the library.

*That section exists because the fix disarmed the one that found the
problem.* With the threshold at 64MB all three of 0b's sizes take the
malloc arm, so it answers 64/64/64 -- correct, and worth keeping as
the regression check that `mmap` spends no slot, but **its smallest
size has stopped being a control and the run says nothing about how
many slots exist**. Read on its own it is indistinguishable from the
Linux control. A section whose cases have collapsed onto one path is
a check that can only pass.

64MB now: a program needs five simultaneous 64MB mappings to reach the
ceiling, and the detachable path is kept for the only case worth a
slot, a mapping big enough that leaving it in the data segment for the
life of the process would matter.

**That exposed a second deviation it had been hiding.** POSIX says
`mmap` answers a page-aligned address; `malloc` does not, and the
malloc arm returned the raw `malloc` pointer. That was live for
everything under the old 1MB threshold and nothing had noticed, and
raising the threshold would have made it the common case. The arm
over-allocates by a page and rounds up now -- **expressible only
because the munmap table already separates `base` from `addr`** for
partial unmaps, so the two changes pay for each other.

Sections 6, 7 and 8 of `munmaptrim-xcheck` cover the new arms, through
the real `p9_mmap_tracked` with a `_SEGATTACH` fake that answers
page-aligned memory.

***AND ONE OF ITS NEW CONTROLS DID NOT FIRE THE FIRST TIME.***
Breaking `*basep = base` to `*basep = p` -- a `free` of a pointer
`malloc` never returned -- gave **0 failures**, because sections 6 and
7 read `mmap_table[0].base` and then checked that what was released
matched it. Both sides came from the same field, so the check held
however wrong the field was. The harness wraps `malloc` now, as it
already wrapped `free`, and the same break gives 3 failures. *A check
that cannot fail is not a check*, and the way it got written is worth
naming: the assertion was phrased against the thing under test instead
of against something independent of it.

## ucontext for amd64

php's `Zend/zend_fibers.c` is unconditional -- `Fiber` is a language
class -- and wants either boost.context's GAS assembly or
`<ucontext.h>`. APExp had neither. This is the second, chosen because
it is libap's own code and reusable beyond php; the other ten
architectures can follow the same shape.

**Three files.** `arch/amd64/mcontext.s` holds `_getmcontext`,
`_setmcontext`, `_swapmcontext` and the `_ctxreturn` stub;
`arch/amd64/ucontext.c` holds the four POSIX entry points and
`_ctxfinish`; `sys/include/ape/ucontext.h` and
`amd64/include/ape/ucontext_arch.h` are the interface.

**It is `setjmp.s` with the return-value convention changed**, and
deliberately so: the two problems are the same one. Both of that file's
findings carry over unchanged --

* **eight registers, not two.** 6c has `REGEXT = D_R15`, so R15 and R14
  are reserved program-wide (`6c/reg.c:55-57`) and R13/R12 can follow
  them as caches for global variables. A switch restoring only SP and
  PC leaves the resumed code reading another context's globals.
* **the restore must not WRITE to the stack.** `ADDQ $8,SP` then `JMP`
  instead of storing the PC at `0(SP)` and `RET`ing. A context resumed
  at the top of a fresh fiber stack is exactly the case that faults.

**And AX is zeroed before the jump.** Without it a `getcontext` resumed
by `setcontext` returns whatever was in AX and its caller believes the
number -- the same reason `longjmp` sets it, found by writing the
section that checks it rather than by reasoning.

### No register survives a call here, and that is measured

The first design kept the ucontext pointer in a callee-saved register
across the context's own function. **There are no callee-saved
registers.** `hostkencc/out/bin/6c -S` on a function that computes three
values, calls through a function pointer and then uses them spills all
three to the stack and touches BX and R12-R15 not at all. So the
pointer goes on the new stack instead.

*`main9.s:7` calls R12-R15 "callee-saved REGEXT registers", and both
statements can be true* -- a register the allocator never hands out is
trivially preserved -- but nothing in this implementation now depends on
either reading, which is the point.

### The one number that spans two languages

`makecontext` writes the ucontext pointer at `base[UC_ARGMAX+1]`;
`_ctxfinish` reads it at `sp[UC_ARGMAX]`, where `sp` is what
`_ctxreturn` hands over after the RET has popped one slot. **Off by one
and the pointer read back is an argument**, so `uc_link` is garbage and
the usual consequence is `exit(0)` -- indistinguishable from a clean
finish at a shell prompt.

`_ctxreturn` therefore passes its stack pointer to C and does nothing
else: *the frame layout belongs to `makecontext`, which is C, so the
stub carries no magic number.* No offset into `ucontext_t` appears in
assembly at all.

**`UC_ARGMAX` is a cap and not a convention.** On an ABI that passes the
first six arguments in registers the stack image does not change shape
with `argc`, so the bookkeeping cell can sit at a fixed offset whatever
the count -- how glibc does it. Here only argument zero is in a register
(6c's `RARG` = BP) and the rest are contiguous from `8(FP)`, so the cell
must follow a FIXED number of argument slots. Eight, chosen rather than
derived; php passes none.

**`mc_regs[3..7]` are left exactly as they are, and that is why POSIX
makes `getcontext` a precondition of `makecontext`**: those registers
may hold 6c's caches for global variables, so the right value for a new
context is the caller's, which the required `getcontext` already put
there. Zeroing them would hand the new context a null view of every
register-cached global.

**`stack_t` is defined in `<ucontext.h>` and not in `<signal.h>`.**
POSIX puts it beside `sigaltstack`, and APExp has no `sigaltstack`: a
probe compiling `stack_t ss;` against `<signal.h>` would answer yes and
the next thing such a package does is call the function. *This tree's
commonest bug shape with the sign flipped* -- not a stub answering
success but a TYPE answering for a capability that is not there. The
`external/` grep found 39 files; every C use is a consumer behind
`HAVE_SIGALTSTACK`, and the two `config.h` hits are gnulib's
replacement slot, which a plain typedef does not disturb.

### Two instruments, and what each can and cannot say

`sys/lib/tests/ucontext-test.c` is the switch, and **it has a real
reference implementation**, which is rare here: glibc has ucontext, so
all six sections were checked against a working one before the VM saw
them. 0 failures on gcc. A failure on Plan 9 that also fails on glibc is
the test's bug.

`sys/lib/tests/makectx-xcheck.{c,sh}` is the frame arithmetic, on the
host. **It compiles the real `ucontext.c` rather than a copy** -- no
extraction, no markers to rot -- with stubs for the three assembly
primitives, which is possible only because everything structural in that
file is C. It exists because the off-by-one above fails *silently* on
the VM and costs a rebuild to find. No external oracle, so its control
is a deliberate break, run and reverted: the ucp cell off by one gives
**3** failures, `SP` not one slot below gives **1**.

***AND ITS FIRST RUN REPORTED ITS OWN STUB.*** Section 3 failed on "did
not exit", because the real `_setmcontext` jumps away and never returns
while the stub recorded and returned, falling through to `_ctxfinish`'s
`exit(0)`. The stub `longjmp`s now, which is what "does not return"
means in a host program. *The instrument reporting itself is the shape
to recognise rather than argue with* -- the assertion was right and the
fake was wrong.

### The C wrapper could not save its caller's frame

***THE FIRST VERSION HAD `getcontext`, `setcontext` AND `swapcontext`
AS C AROUND THREE REGISTER-ONLY PRIMITIVES, AND THE VM REFUTED IT.***
`ucontext-test` section 0 printed its PASS line **once** instead of
twice and reported `setcontext came back round: got 1 want 2`.

What a C `getcontext` saves is a point inside `getcontext` itself.
That is fine until the context is RESUMED after `getcontext` has
returned -- by then the wrapper's frame is dead stack, its own
return-address slot has been reused by whatever the caller did next,
and the resumed epilogue RETs to that. Here it landed after the
`setcontext` CALL, because *setcontext's* return address was sitting in
the slot: control appeared to flow straight on, with the counter still
at 1.

**The same reasoning says why `swapcontext` got away with it**, and
that half is worth keeping so the lesson is not over-general: a context
saved by `swapcontext` is resumed while its stack is parked, so nothing
has run on it and the frame is intact. Sections 1 to 4 all passed.
*`getcontext` is the one that returns and is then resumed, and it is
the only one that could have shown this.*

All three are assembly now, which is what `setjmp.s` was all along.
**The cost is one shared offset** -- `uc_sigmask` at 64 -- and
`makecontext.c` turns a change to it into a COMPILE error
(`size of array '_uc_layout_assert' is negative`) rather than a switch
that quietly restores the wrong mask. The mask is handled the way
`sigsetjmp` handles it, through `_psigblocked(SB)`, with `MOVL`
because `sigset_t` is `long` and kencc's `long` is four bytes.

### And section 5 was the test's bug, of the one kind gcc cannot catch

It read `volatile long a = 0x1111111111111111L;`. **kencc's `long` is
four bytes**, so `a` held `0x11111111` and the comparison against the
full 64-bit constant was false -- section 5 reported `got 0 want 1` for
a context switch that was working perfectly. `long long` now.

*The glibc run could not have caught it*: this is the one class of test
bug the reference implementation is blind to, because the difference IS
the reference's width. The tree's first invariant, arriving inside a
file written to check something else.

***MEASURED ON THE VM: `ucontext-test` 0 failures, all six sections.***
Section 0 prints its PASS line twice, which is the resumed path
re-entering at `getcontext`'s return and the thing the C wrapper could
not do. So the switch, the new stack, `uc_link`, all eight argument
slots, five round trips and a context's own locals are all behaving on
the machine as they do against glibc.

### Two things the first VM build of it said

**`conversion of pointer to shorter integer`, five times.** The casts
read `(unsigned long long)(unsigned long)ptr`, and **`unsigned long`
is four bytes here** -- the stack address, `_ctxreturn` and `func`
would all have been truncated. `uintptr_t` now.

*The host cross-check could not have caught it and never will*:
`unsigned long` is eight bytes under glibc, so the conversion is
lossless there. **That is the second `long`-width bug in this one port
that gcc was structurally blind to**, after `ucontext-test`'s section
5. The rule that follows is narrow and worth keeping narrow: a host
cross-check is blind to `long` by construction, so anything that moves
a POINTER through an INTEGER is read for that specifically rather than
left to the host.

**`duplicate text symbol: _ctxreturn`.** Not the code: renaming
`mcontext.s` to `ucontext.s` left `mcontext.6` in `libap.a`, because
`mksyslib`'s `clean` removes `*.[$OS]` from the directory and never
touches the archive, and `ar vu` replaces members by name. One
`ar d` on the stale member clears it. *The collision was the lucky
outcome* -- a stale object that does not collide stays linked into
every program with no diagnostic at all. The rule is in CLAUDE.md's
build-system list.

**What neither instrument covers**: nothing exercises a context switch
with signals actually blocked. And the header could not be
syntax-checked against the APE headers on the host -- they reach each
other through absolute `/sys/include/ape/...` paths that resolve only
inside `apexp-sh` -- so the gcc check symlinks the two ucontext headers
into a scratch directory instead and supplies `sigset_t` from glibc's
own `<bits/types/sigset_t.h>`.

## Four header gaps php's compile sweep found, and one duplicated truth

`php-mirror.sh --compile` (`docs/notes/php.md`) compiled php's 514
translation units on the build host; three of the eight errors were
APE headers' and the fourth came out of fixing one of them.

### `<sys/time.h>` had none of the BSD `timeval` macros

`main/network.c:406` is `timercmp(&time_now, &limit_time, <)` and
answered `syntax error, last name: limit_time` — an undefined macro,
so the `<` argument reaches the parser as an operator with nothing on
its left. *The message names the victim*, as it does whenever a missing
macro is called with something that is not an expression.

glibc, musl and every BSD carry `timerisset`, `timerclear`,
`timercmp`, `timeradd` and `timersub` in `<sys/time.h>`. All five are
there now and **every one is guarded**, which is existing practice
rather than caution: `bash/include/posixtime.h`,
`readline/posixtime.h` and `libressl/include/compat/sys/time.h` each
define their own under `#ifndef`, so an unguarded definition here
would be a `Macro redefinition` for whichever is reached first — which
is exactly how APE's own `<sys/param.h>` MIN/MAX answered php one round
earlier.

### `<syslog.h>` was missing five facilities, four of them POSIX

`ext/standard/basic_functions_arginfo.h:3677` registers the facility
names as PHP constants and answered `name not declared: LOG_MAIL`,
`name not declared: LOG_LPR`. The absent numbers were **exactly 2, 6,
7, 8 and 11** — `LOG_MAIL`, `LOG_LPR`, `LOG_NEWS`, `LOG_UUCP` and
`LOG_FTP`, the facilities with no modern use — and POSIX requires the
first four by name. The numbering is the wire protocol's (RFC 5424
Table 1), so it is not a choice; the one other definition in the tree,
`perl/os2/os2ish.h`, agrees to the digit.

*They are enum constants in this header, not `#define`s*, which means a
package that `#define`s its own would not merely redefine it but fail
to compile — the same exposure the list already had for `LOG_KERN`,
and the reason the grep before adding a name is for the BARE WORD.

### `<arpa/nameser.h>` had the `ns_` half and no compat half

php's `ext/standard/dns.c:341` is

	typedef union {
		HEADER qb1;
		uint8_t qb2[65536];
	} querybuf;

and answered `syntax error, last name: HEADER`. BIND 8 renamed the
BIND 4 names to the `ns_` forms and kept the old ones in
`<arpa/nameser_compat.h>`, which glibc, musl and the BSDs all include
unconditionally from `<arpa/nameser.h>`. APExp had the new half only.

***THE CAPABILITY BEHIND IT IS REAL, AND THAT IS WHY THE ANSWER WAS TO
ADD THE TYPE RATHER THAN SWITCH THE FEATURE OFF.*** php reaches that
block only with `HAVE_RES_SEARCH`, `HAVE_DN_EXPAND` and
`HAVE_DN_SKIPNAME` all yes, and the first question was whether those
three answers were honest — `apfunc-sweep`'s declared-only middle
state is what makes a `config.h` link-fail far from the claim, and
`res_query.c` ends in `weak_alias(res_query, res_search)`, which on
kencc is a **no-op**. They hold anyway:
`network/res_aliases.c` exists precisely because kencc has no weak
symbols and defines strong `res_search` and `dn_expand` forwarders,
and `dn_skipname.c` defines its name directly. *The file that looked
like the trap is the file that prevents it.*

`HEADER` is a bit-field struct whose layout is the wire format's, so
it is endian-conditional — four of APExp's eleven architectures are
big-endian — and it was checked rather than written and hoped for:
`sizeof` 12, `qr` setting byte 2 to 0x80, `rcode` setting byte 3 to
0x03 and `ancount` landing in bytes 6 and 7, **identical to the host's
own `<arpa/nameser.h>` under gcc and to APExp's under the host
`6c -J`**. `GETSHORT`/`GETLONG`/`PUTSHORT`/`PUTLONG` are aliases of
the `NS_GET`/`NS_PUT` macros, and the seven `NS_*FIXEDSZ`/`NS_*ADDRSZ`
constants the compat names alias were added to `<arpa/nameser.h>`
itself, so no number is defined in the compat header alone.

### And `<resolv.h>` had been defining the same constants itself

Adding the compat header turned up sixteen `Macro redefinition`s:
`<resolv.h>` carried its own `MAXDNAME`, `MAXCDNAME`, `MAXLABEL`, four
`NS_*` and the whole `T_*`/`C_*` list beside `<arpa/nameser.h>`'s —
**two definitions of each constant in two headers with nothing making
them agree**, which is the `PATH_MAX` shape from CLAUDE.md's own rules.
*Nothing could notice while no translation unit included both*, and
php's `dns.c` includes both. `<resolv.h>` includes
`<arpa/nameser.h>` now, as glibc's does, and keeps only what is the
resolver's own: the opcodes, the response codes, `RES_*`, and the
record types and classes `<arpa/nameser.h>` does not know. One
definition per name, and both include orders compile.

***AND `dn_skipname` WAS DEFINED BY libap AND DECLARED BY NO HEADER***
— the `asctime_r` shape again, with the same consequence: every caller
got an implicit `int`. It is declared in `<resolv.h>` now. *The
inverse question — what does libap define that no header declares —
still has no instrument.*

## statvfs: the platform cannot answer, so the answer is a switch

`lib/ap/stat/statvfs.c` used to be `errno = ENOSYS; return -1` for
both `statvfs` and `fstatvfs`. It now **succeeds by default** with a
synthetic figure, and `APEXP_STATVFS=strict` restores the old answer.

### Why the platform cannot answer, established twice

**9P2000 has no `Tstatfs`.** The message set is Tversion, Tauth,
Tattach, Tflush, Twalk, Topen, Tcreate, Tread, Twrite, Tclunk,
Tremove, Tstat, Twstat; `Tstat` returns a per-file `Dir` with no
filesystem-level counts. Linux's v9fs gets one only from the
`9P2000.L` dialect, which Plan 9 servers do not speak.

***AND THE FILE SERVERS DO KNOW, WHICH IS THE REASON THAT ACTUALLY
CLOSES IT.*** The protocol argument alone is weak — a library can do
things a protocol cannot. hjfs has a `df` console command reporting
free, used and total space, invoked as `echo df >>/srv/hjfs.cmd`. It
still cannot back this call, for four separate reasons:

* **the output goes to the system console**, not to the caller, so
  there is nothing to read back;
* it is a **write to a ctl file** — a side effect needing permission,
  from a function callers expect to be read-only;
* the spelling is **per-server** (hjfs's is not cwfs's), and 9P gives
  no way to ask which server backs a given path;
* hjfs's own manual says it **scans the block table** and is slow on a
  large disk, from a call programs make casually.

*That is a mechanism argument rather than a protocol one, and it is
what makes the "no" well-founded.*

### Both honest answers break something

**ENOSYS is correct and becomes ZERO.** POSIX has no way to say
"unknown", so failing is the truthful reply — and a caller that does
not check turns it into nothing. php's `disk_free_space()` returns
`false`; the Phoronix Test Suite evaluates `false < 1024`, which is
true, and reports `Lock creation failed due to lack of disk space` on
a disk with plenty. Every program that gates on free space before
writing stops working, and the message it prints blames the disk.

**Succeeding is a lie and unblocks them.** Not an unprecedented one:
filesystems that genuinely cannot report — several network and FUSE
mounts — answer this way for exactly this reason. What it costs is a
program that checks before writing something huge, which now proceeds
and learns the truth from the failing `write`. *That program was
going to fail either way; the difference is where.*

The default is the optimistic answer because that is what a porting
layer is for; `strict` is one word for anyone who would rather be told
nothing than told a number.

### Two details worth keeping

**The numbers are deliberately recognisable.** `1<<31` blocks of 4096
is 8 TiB — plausible enough that no program balks, and a round power
of two repeated across five fields, so a human reading `stat -f` or a
debugger sees at once that it is synthetic. *A plausible-looking 7.3
TiB would have hidden exactly what this most needs to advertise.* The
product is checked rather than hoped: `f_bavail * f_frsize` is
`2**31 * 2**12 = 2**43`, which fits a 64-bit `fsblkcnt_t` with twenty
bits spare and is exact in a double, so the usual
`(double)f_bavail * (double)f_frsize` in callers cannot round.

**The path is still consulted.** `statvfs` on a missing path returns
ENOENT and `fstatvfs` on a bad descriptor returns EBADF, because
reporting success for a path that is not there would be a second lie
on top of the first, and a caller distinguishing ENOENT from ENOSYS is
asking something we can answer truthfully.

`sys/lib/tests/statvfs-test.c` is **two runs**, and one alone proves
nothing — the default must report space and `strict` must answer
ENOSYS, and a run of only the first cannot tell a working switch from
a switch that is never read. Its `-DHOSTCHECK` build is the gcc
control and passes against glibc's real statvfs, which is what says
the invariants in section 1 are the test's and not the library's.
**Its version marker earns its keep more than most**: the old
library's ENOSYS is a legitimate output of the new one under `strict`,
so a stale libap would look exactly like a working `strict` run.


## network/: SOCK_NONBLOCK was `0`, and every https:// curl hung at the end

**Symptom.** `curl -sSI --max-time 15 https://registry.npmjs.org/left-pad`
printed the whole response and never returned; `--max-time` did not
fire. It also hung every qpm `info` on qjs, since `std.urlGet` waits for
curl to exit. Plain `http://` returned (`301`, exit 0).

**The stack said where.** `acid` on curl: `ossl_shutdown` -> `SSL_read`
-> `recv` -> `read` -> `_readbuf` -> `_RENDEZVOUS` -- curl 8.21's
graceful TLS shutdown, reading for the server's `close_notify` with a
2-second `poll()` budget (`DEFAULT_SHUTDOWN_TIMEOUT_MS`), blocked inside
a read that should have answered EAGAIN. The second curl process in `ps`
was `_copyproc`, forked when curl first polled the socket.

**Two readings refuted on the way, by opening the code.** `_isregular`
clearing `noblock` -- no: `_dirtostat` calls a devip (`I`) file a
character device. `_readbuf` checking `b->n` unlocked and `putnext -
getnext` locked -- no: both move together under the lock. So `noblock`
really was 0, and `O_NONBLOCK` had never been set.

**The cause.** `<sys/socket.h>` said `#define SOCK_NONBLOCK 0` (and
`SOCK_CLOEXEC 0`), "no-ops on Plan9". A DEFINED `SOCK_NONBLOCK` is a
claim of support: `cf-socket.c` asks `socket(type|SOCK_NONBLOCK)` and,
under `#ifndef SOCK_NONBLOCK`, is the only place that would otherwise
call `curlx_nonblock` -> `fcntl(F_SETFL, O_NONBLOCK)`. ORing in 0 asked
for nothing, so **every curl socket on APExp was blocking**; transfers
worked because data arrives, and only a read with nothing coming -- the
shutdown -- showed it. The stub-that-claims-a-capability family: absent,
curl would have used `fcntl` and worked.

**Fix.** Linux's values (`0x800`, `0x80000`), and `socket()` and
`socketpair()` strip them from the type before it is examined or
recorded (`SO_TYPE` still answers `SOCK_STREAM`) and apply them through
`fcntl`, via `_sock_typeflags`. A sweep of APE headers for other
`#define <FLAG> 0` found none of this shape: the rest (`O_DIRECT`,
`O_NOATIME`, `O_BINARY`, `O_NOFOLLOW` without symlinks) are hints whose
no-op is a correct implementation.

**Instrument.** `sys/lib/tests/socknonblock-test.c`: the flags, a plain
socket as the control (a library setting O_NONBLOCK everywhere passes
section 3), `SO_TYPE`, and LAST under `SIGALRM` the behaviour that hung
-- `read` on an empty `SOCK_NONBLOCK` socketpair must be -1/EAGAIN.
`socketpair` because a VM has no loopback by default. 0 failures under
`gcc -DHOSTCHECK`; `_socknbmark` makes it fail to link against a libap
without the fix. **Rebuild order matters**: the header is not a
dependency of anything, so curl's objects keep the old 0 until they are
recompiled -- libap, then `lib/curl` and `cmd/curl` with `mk clean`.
=======
## A thread does not share the creator's stack

**Found through lz4, and the diagnosis it replaced was mine.**
`archive-roundtrip` had reported `LZ4F frame decoding could not
complete: invalid frame` beside `bytes identical`, and the reading
written down at the time was that the EndMark never arrived — the
frame, not the data. **Section 6 of the same script refuted that on
its first complete run**: all three locally produced streams end

    011b840  00 00 00 00 cf d7 f7 12
    011b848

which is four zero bytes of EndMark, four bytes of content checksum,
then EOF — exactly the shape the section says it wants. *The host
reference ends `ea 08 55 0a` and that difference means nothing*: it
was a different corpus, so only the SHAPE was ever comparable, and
comparing the checksum values would have been comparing two answers to
two different questions.

### What the three sections eliminated

Sections 3, 4 and 5 vary the compressor — threaded through a pipe,
`-T1` through a pipe, file to file — and fail identically. The NOTE
fired: **the threaded and `-T1` streams are byte-identical**, so the
compressor is cleared from two directions at once. The decode path
calls `TPool_create(1, 1)` unconditionally, so `-T1` is a
compression-only switch and **the decoder pool is the one thing never
varied**.

### The mechanism, and it was in this tree's own source

`lz4io.c:2104-2106` declares `filesize`, `lastStatus` and
`storedSkips` as LOCALS of `LZ4IO_decompressLZ4F`, and the worker job
is handed all three BY ADDRESS. `pthread_create.c:85` is
`_RFORK(RFFDG|RFPROC|RFMEM)`, and its own comment eleven lines below
says it outright:

> RFMEM shares data and bss [...] The STACK is not shared — `dupseg()`
> gives `SG_STACK` a new segment whatever RFMEM says

***That comment is there as a REASSURANCE.*** It explains why the
parent returning through the child's frame does not disturb the child
sitting in it — which is true, and useful, and the cost side of the
identical fact was never written down. POSIX requires every thread to
share the whole address space; here data, bss and the heap are shared
and stacks are not, which makes **`&local` the one kind of address
that silently names a different object in the two threads**.

### One mechanism, three predictions, two already observed

- `lastStatus` keeps its initial `1` → `END_PROCESS(26, ...)`. Seen.
- `filesize` keeps its `0` → `Decompressed : 0 MiB`, which is the
  same bug one field over and had been read as part of the frame
  error. Seen, in the earlier `unlz4 sample.txt.lz4` run.
- The payload is still correct, because the worker does its own
  `fwrite` through a **shared file descriptor**. Seen.

*So the shipped sample may never have been corrupt*, and the two
"produced elsewhere" files stop being two hypotheses.

### The instrument, and why it has four sections

`sys/lib/tests/pthread-stack-test.c`. Section 3 alone cannot be read:
a failure there is equally consistent with "threads do not share
memory", "the start routine never ran" and "join did not wait", **all
three of which this tree has actually had**. Sections 1 and 2 store to
bss and to the heap and must PASS, which is what makes the stack the
finding rather than threading in general; the worker also reads its own
store back, so "the write did not happen" and "the write went
somewhere the creator cannot see" are different outputs rather than
one. Section 4 checks the creator's neighbouring locals are undamaged,
ruling out a store that landed in the right frame at the wrong offset.
0 failures on glibc; 1 on APExp, which is the known gap and not a
regression.

### What a fix would take

Every thread would have to run on a stack allocated from the shared
segment — **including the main one**, since the creator's frame is the
thing being pointed at, and `main`'s stack is the private `SG_STACK`
the kernel gives it. The machinery exists (this tree's `makecontext`
switches stacks), but it reaches `main9.s`, `longjmp`'s contract and
every debugger stack walk. Recorded in 0.6's inventory, not attempted.

**The immediate consequence is one line**: `cmd/lz4/mkfile` stops
defining `LZ4IO_MULTITHREAD`, restoring upstream's own non-Windows
default (`lz4conf.h:45`, "Requires `<pthread>` support. Can't be
reliably and portably tested at source code level"). *That default
turns out to be right for a reason upstream states as uncertainty and
this platform can state as a mechanism.*

### Confirmed, in the order the two runs had to be read

`pthread-stack-test` on the VM: sections 1 (bss) and 2 (heap) PASS,
**3c FAILS**, section 4 PASSES — **1 failure**, against 0 on glibc. So
a thread's store is visible through bss and through the heap and *not*
through the creator's frame, and the creator's neighbouring locals are
untouched, which rules out a store landing in the right frame at the
wrong offset.

Its disambiguator is the part worth keeping: it printed
`worker ran=0, read back=0`. The worker's writes to `g.ran` and
`g.saw` are subject to the same rule, `g` being a local too, so their
not coming back says **the whole frame is private** rather than one
store having gone astray. Had it printed `ran=1, read-back=42` the
finding would have been a different one — a store that happened and
landed somewhere the creator cannot see, i.e. a partially shared
mapping — and the two are one observation without that read-back.

Then `archive-roundtrip` with `LZ4IO_MULTITHREAD` undefined:
**`COMPLETE, 0 failure(s)`**. Every lz4 section is `ok` — pipe and
file, threaded and `-T1` compressors — and the file run reports
`decoded 2527731 bytes` where the threaded decoder had reported
`Decompressed : 0 MiB`. *The order mattered*: a stack that had turned
out to be shared would have made the mkfile change mean something
else entirely, so the test is read first and the package second.

So one mechanism is confirmed directly by an instrument that isolates
it and indirectly by the package that found it.

### The instrument fault of the round, and it was silence

Section 7 of `archive-roundtrip` runs the two shipped sample files, and
it printed **a heading, no body, and then the COMPLETE line** — because
it speaks only for a file it finds, and none of its candidate paths
held one. *That reads exactly like "both samples decoded"* to anyone
not holding the source. It prints `NOT FOUND` and lists every path it
searched now, and says that a path on the command line is added to both
lists.

**The samples have not been re-tested since the fix**, and
`unlz4 sample.txt.lz4` is now expected to decode: its two reported
symptoms, `invalid frame` and `Decompressed : 0 MiB`, are exactly the
pair this mechanism produces. One command retires half of that open
item.

### The lz4 sample decodes, and the xz one is now the whole item

`archive-roundtrip $home/download/sample.txt.lz4` answers **`sample
lz4: decodes`** on a file downloaded fresh from the same server. So
the lz4 sample was never corrupt and the download path was never at
fault: it was the decoder pool, which is the stack finding confirmed
from the one direction that was still open. *Two hypotheses collapse
to none.*

**Section 7 printed a false failure in both runs, and it was the
instrument's.** A path given on the command line was appended to BOTH
sample lists, so an `.lz4` argument was handed to `unxz` as well —
`File format not recognized`, reported as `sample xz: FAILS` **in a
run where no xz sample was present at all** — and an `.xz` argument
to `unlz4`, `Error 44 : Unrecognized header`. A FAILS line naming a
sample that was never tried is worse than the silence it replaced one
round earlier. Arguments are routed by SUFFIX now, and a name ending
in neither is announced and ignored.

### What `Compressed data is corrupt` rules out

`unxz sample.txt.xz` says `Compressed data is corrupt`, and **the
same `unxz` in the same run said `File format not recognized`** for
the lz4 file it was wrongly handed. The two messages are different
states: the second is a bad magic number, the first is a magic number
that parsed. So

- the download did not fetch an error page or an HTML body,
- the file is not some other format under an `.xz` name,
- and `hget` is cleared for small binaries, since the 246-byte lz4
  sample from the same host decoded byte-perfectly.

Two readings remain: the sample is genuinely bad at the source, or
there is a decode path only that stream reaches. **The build host
cannot settle it** — its egress proxy refuses `testaroo.com`, so no
reference copy can be fetched here.

`xz -lvv` is the cheapest next command: it reads the stream footer
and the index and nothing else, so it succeeds or fails independently
of the compressed blocks. Success says the tail is intact (so not a
truncated download) and prints the check type, the block count and
the declared compressed and uncompressed sizes; failure says the
damage reaches the index.

**If that does not separate them, the file is 380 bytes** and
`sha1sum` plus `od -An -tx1` is a transcribable amount — reconstructed
on the host, the hash makes the transcription self-checking, and the
host's own `xz` then answers the question outright.


**Confirmed on the VM.** `socknonblock-test` 0 failures, then -- once
`lib/curl` and `cmd/curl` were rebuilt from clean --
`curl -sSI --max-time 15 https://registry.npmjs.org/left-pad` prints the
headers and returns `exit=0`. *The first attempt still hung, with a
relinked curl*, because only libap had been rebuilt: curl decides at
COMPILE time whether to call `fcntl`, so a relink against the fixed
library could not reach it. Anything else linking `libcurl.a` -- php's
`ext/curl` -- needs its curl objects rebuilt and itself relinked too.
=======
### The xz sample is exonerated by its own checksums

`xz -lvv sample.txt.xz` answers `Compressed data is corrupt` as well,
and that is the datum that settles it — because **`xz --list` never
reads the compressed payload.** Measured on the build host rather than
assumed: take a valid 96-byte xz file, flip one bit at offset 40 (well
inside the payload), and `xz -t` answers `Compressed data is corrupt`
with status 1 while **`xz -lvv` on the same file prints its entire
detail table and exits 0**. So a damaged payload cannot produce that
message from `-l`.

And the container is intact, worked out by hand from 380 bytes of
`od -An -tx1`:

| structure | body | stored CRC32 | computed |
|---|---|---|---|
| stream header | `00 04` | `46b4d6e6` | match |
| block header | `02 00 21 01 16 00 00 00` | `a3e52f74` | match |
| index | `00 01 d7 02 d8 03 00 00` | `57088405` | match |
| stream footer | `02 00 00 00 00 04` | `fb67c4b1` | match |

Four for four, the two copies of the stream flags agree, and the
index's own arithmetic closes on the file size: one block, unpadded
343, uncompressed 472, so `12 + 344 + 12 + 12 = 380`, which is the
length. Check type 0x04 is CRC64, filter 0x21 is LZMA2, props 0x16 is
an 8 MiB dictionary — an entirely ordinary stream, not truncated and
not another format wearing an `.xz` name.

*Four independent checksums and one size identity are what turn "the
download may be bad" from a live hypothesis into a refuted one*, and
they cost one `od` and no rebuild. The transcription risk that usually
makes a hand-read dump worthless is absent here for the same reason:
a mis-read byte in any of those four fields would have broken its
checksum.

### What it points at, and the gap that hid it

One mechanism covers both symptoms. The decode path parses the stream
header, the block header and then the index and footer before and
after the payload, so a mis-parse of any of those yields
`LZMA_DATA_ERROR` from `unxz` and from `-l` alike.

**Nothing in this tree had ever run `xz -l`.** Every section of
`archive-roundtrip` compresses, decompresses and compares bytes, and
the lz4 sections do the same, so an entire subcommand went unmeasured
and `unxz` round-tripping 2.5MB said nothing about it. *A capability
nothing exercises is not a capability anything has measured.*

Section 5b closes it and **counts rather than reports**: a stream this
tree's own `xz` wrote and its own `unxz` read back byte-identically in
the section above MUST be listable. That is also the discriminator for
what remains — if `$tmp/t1.xz` and `$tmp/t0.xz` fail to list, the
listing path is broken for every file and the reproducer needs no
download at all; if they list cleanly, then something narrow and
nameable about this particular stream defeats a path that otherwise
works, with the four CRC-verified structures already ruled out.

### Section 5b passed, so the listing path works and the sample does not

`xz -lvv` lists both locally made streams — `t1.xz` and `t0.xz`, the
single-block and the `--block-size=65536` one — and `archive-roundtrip`
stays at 0 failures. **So the listing path is not broken in general**,
and the discriminator did its job: it was the cheaper of the two
outcomes to hope for, and the one that leaves the question open rather
than handing over a reproducer.

What is left is the difference nobody had named. **t1.xz and t0.xz were
written by APExp's own `xz`; the sample was written by GNU xz on
Linux**, and *every section of this script is self to self* — APExp
writes, APExp reads. Nothing in this tree has ever compared either side
against a reference implementation. That is the `xz -l` gap one level
up: **a writer and a reader that share one misunderstanding round-trip
perfectly for ever**, and no amount of round-tripping can see it.

### What the host already says, before the VM runs anything

GNU xz compressing the same fixed 78-byte input produces

    fd 37 7a 58 5a 00 00 04 e6 d6 b4 46 02 00 21 01 16 00 00 00 74 2f e5 a3 | e0 00 ...

and `sample.txt.xz` begins

    fd 37 7a 58 5a 00 00 04 e6 d6 b4 46 02 00 21 01 16 00 00 00 74 2f e5 a3 | e0 01 ...

**Identical through all 24 bytes of stream header and block header**,
diverging only where the LZMA2 payload begins. So the sample is an
utterly ordinary CRC64 / LZMA2 / 8 MiB-dict stream — the third
independent line of evidence that the file is not the problem, after
the four CRC32s and the size identity.

Section 5c is the courier: a fixed input, the tiny stream's `sha1sum`
and `od`, and the host's own answer recorded in the comment (136 bytes,
`d9be97b4fd66b8ea7c482ee047b7781c1ff70348`). **If the VM prints that
hash the writer is cleared in one line**, with nothing to transcribe;
if it differs, the hex names the field. The fixed input is what makes
the comparison exact rather than a guess, and the hash is what makes a
hand-copied dump trustworthy — a mis-read byte changes it.


## `popen()` and `system()` ran no shell at all under `apexp-sh`

`popen()` exec'd `/bin/ape/sh` and `system()` `/$cputype/bin/ape/sh` --
stock APE's pdksh. APExp has no pdksh: `cmd/bash/mkfile`'s install rule
copies bash to `$BIN/sh`, i.e. `$objtype/bin/ape/sh`, and `apexp-sh`
binds that directory over `/bin`, so APExp's shell is **`/bin/sh`**.
Under `apexp-sh`, `/bin/ape` is the HOST's `/$cputype/bin/ape`, where
9front has no `sh`; the `execl` failed, the child did `_exit(1)`, and
**every `popen()` read an empty pipe and `pclose` answered 256**.

Found through qjs: `std.urlGet` is `popen("curl -s -i -- URL")`, so qpm
reported `HTTP undefined` for a registry that curl reached fine from the
prompt. `qpm/tests/urlget-probe.js` named it in one run: `PATH "/bin"`,
`P2 bytes 0`, `P2 close 256`, and **`popen("curl --version")` reading
nothing** -- which rules out the network, TLS and curl at once. *An
empty pipe reads exactly like a command with no output*: the stub that
answers nothing, one layer down.

Fixed in `plan9/_shexec.c`, shared by both: `/bin/sh` first (what the
running namespace calls sh -- apexp-sh's bash, or psh's pdksh, bound the
same way), then the two old paths as fallbacks. The child now exits
**127** when no shell runs, as POSIX specifies, where it exited 1 -- a
value any command can return. `sys/lib/tests/popen-test.c`, 0 on gcc;
sections 2 and 3 check that the COMMAND's status comes back (3 and 5),
which a missing shell cannot fake. `_shexecmark`.

**A libap fix does not reach a binary already built**: qjs, and anything
else that calls `popen`/`system`, needs relinking after `mk install` in
`lib/ap`.

## Signals, threads and helpers: who ends what

All of this was found on 9front beside the tree, by looking for processes
that were still there after a test.

**The texts of a fault.** `signal.c` maps the text of a note to a signal by
its beginning. It had "sys: trap: bus error", "address error" and "TLB", and
9front's amd64 kernel says "sys: trap: fault read addr=0x0", "divide error",
"general protection violation" and "invalid opcode". An unknown text goes to
the default, so a handler for SIGSEGV never ran. The list is from
`/sys/src/9/pc64/trap.c`, `port/fault.c` and arm64's. The first text of each
signal is the one `kill()` posts.

**What `wait()` gets** is "prog pid: text", with a blank. `waitstatus`
looked for the first colon and compared from the blank on, so no text ever
matched; numbers did, since `strtol` skips blanks. It looks for " pid:" now.
*linux-abiemu left the "prog pid:" away, and there `SIGTERM` did match: the
two wrongs hid each other until a text with a colon of its own came along.*

**Threads.** A thread is a process, so `exit()` ended the caller alone. They
share `_finishing` and the exit status, and `_notehandler` leaves with that
status when `_finishing` is set. `_endthreads` (`exit/_exit.c`,
`thread/_pthread.c`) posts a note to all the others; the main thread is one of
them, so that the parent gets the status. The child of a `fork()` forgets the
table instead. `SIGKILL` for the main thread alone still leaves the others.

**Helpers** (the timer, the copy processes, the listeners). They were ended
by `atexit()` functions, which had three faults: a signal ran them too, and
one that arrived in `malloc` waited for `malloc`'s lock for ever; a child that
left by `exit()` ran them on its parent's processes; `_exit()` did not run
them. `_killhelpers` is called last in `_finish()`, and `_ishelper()` clears
it in the helpers themselves. A listener is `RFNOWAIT`, no child of ours.

**`kill()`** opened `/proc/n/note` with `open()`, which has 256 descriptors to
give, and said ESRCH whatever went wrong. A process holds five notes at most;
when they are all taken the write fails and the process is still alive.
`_killwait()` tries again until it is gone.

## stdio: a system call for every byte

`cpfe` spent 40% of its time in the kernel. A trace showed one-byte reads,
46860 in four seconds: `__uflow()` read a character and never filled the
buffer, so `getc()`, `fgets()` and `scanf()` were a `read(2)` for each byte,
in every APE program. It worked, so nobody saw it. Writing was half the same:
`fputs()` and `fwrite()` went straight to `write(2)`, every file was line
buffered, and `fprintf(stderr)` wrote byte by byte.

Now the buffer is used as in musl: files and pipes fully, the console and
stdout by the line. `stdout` stays line buffered when it is a file, which is
not what glibc does, so that a program that crashes has still said something.

**A stream that reads ahead has to give back what it did not use**, at
`fflush`, `fclose` and `exit()`, for a child that reads on from the same
descriptor. `__stdio_unread` does it, only for a file with a length: Plan 9
lets one seek on a connection and on the console, and the data would be lost.

**What a program can notice**: output to a file is there after `fflush` or
`fclose` and not after each newline, and a `fork()` with something in the
buffer has it twice if both `exit()`. Both are as on any other system.

Found beside it: `fread` on an unbuffered stream said end of file, and
`ungetc` failed there; `ungetc` wrote before a buffer given to `setvbuf`;
`fmemopen` streams longer than `BUFSIZ` lost their beginning, and `ftell`
was -1 on them; `puts` returned an error if *stdin* had one. `getcbuf-test`.

## Signals can be blocked

`sigprocmask` stored a number that nobody read, `sigpending` said none,
`sigsuspend` was EINVAL, `pthread_sigmask` ignored `how`, `sigwait` took its
bits from another place than `sigaddset`, and `sigaction(s, NULL, &o)` said
`SIG_DFL` whatever there was. All of it reported success. It came up because
libap needed it itself: a process killed between the `rfork` of a helper and
the rendezvous left the helper waiting for ever, spinning if it held the lock.

`signal/sigprocmask.c` has it now. Plan 9 cannot hold a note back, so
`_notehandler` puts a blocked one aside, and it is delivered when it is
unblocked: `_sigdeliver` calls the handler directly, with no note. A thread has
its own mask (`_sigstate`). `sa_mask`, `SA_RESETHAND` and `SA_NODEFER` work,
and a handler installed with `sigaction` does not interrupt itself. One
installed with `signal` still can, as before.

What cannot be had: a blocked signal still interrupts a system call, and a
fault that is blocked ends the process, as on Linux. **Nobody sends SIGCHLD.**
A program in `sigsuspend` with children gets one every 100 ms, so that a
handler that calls `waitpid(WNOHANG)` sees what there is; without it such a
program, which used to spin, would now sleep for ever.

### Three found by bash's suite

- **`gettimeofday()` owned a descriptor.** `_NSEC` opened `/dev/bintime` and
  kept it, in the first free slot -- fd 3, which is the one that scripts use.
  9front has `nsec(2)`, and `plan9/9nsec.c` calls it (`_SYSNSEC`, `_nsecmark`).
- **`putenv`/`setenv` on an `environ` that is not ours.** A program may point
  `environ` at its own array (`env -i` does); it is copied before it is grown.
- **`getenv` with `environ` NULL** faulted.

### Threads share descriptors

`pthread_create` rforked with `RFFDG`, so a thread had a copy of the table as
it was then, while `_fdinfo`, being data, was shared: a file opened later was
"open" for `read()` and not for the kernel. zstd makes its pool of readers
first and opens the file after: "Read error" for every file, and only for
files, a pipe being fd 0. Without `RFFDG` the table is the process's, as POSIX
has it. `pthread-fd-test`; `_pthreadmark()` is 4.

### `getpwuid` kept `/adm/users` open, and `fdleak-test`

The same as `/dev/bintime`, one function along: `_getpw` never closed it, so
bash, which asks who it is, had it on fd 3 or 4 for good, and `echo >&4` or
`BASH_XTRACEFD=4` found something there. It showed in the lab only when the
lab got an `/adm/users`, which every real 9front has. `fdleak-test` makes 26
kinds of call twice and compares the free descriptors: 0 now.

It found two more by not compiling and by faulting:

- `sysconf` did not know `_SC_NPROCESSORS_ONLN` or `_CONF` (lines of
  `/dev/sysstat`, else `$NPROC`), `_SC_PHYS_PAGES` or `_SC_AVPHYS_PAGES`
  (`/dev/swap`), nor its own `_SC_STREAM_MAX` and `_SC_TZNAME_MAX`.
- `<sys/time.h>` did not declare `select()`, as POSIX has it do. Without a
  prototype `select(0, 0, 0, 0, &tv)` passed 32-bit zeros, and died reading
  the other half. No diagnostic; unace has that call.

### Who called: IPv6 and `AF_INET` listeners

`announce *` on Plan 9 takes calls of both kinds. A program that listens with
`AF_INET` therefore gets IPv6 callers, and `accept` said 0.0.0.0. It says who
it was now, in a `sockaddr_in6`; the family of that connection is `AF_INET6`.
`inet_ntop` shortens (`::1`). `inet6-test`. Without a host name `getaddrinfo` gives a
loopback address of each family (but one `any`: Plan 9's `*` is both, and Tcl's
server, given two, found its own port in use), and it no longer writes the 28 bytes of a
`sockaddr_in6` into the 16 of a `sockaddr` on its stack. Tcl's IPv6 socket
tests (`socket_inet6-*`, `socket-15.1.*`) wanted all of these, and
`tclUnixSock.c` adds the IPv6 `any` that a client binds before it calls.

### The first non-blocking read

A read with `O_NONBLOCK` starts the copy process and said `EAGAIN` before that
had run, though the data was there. It waits up to 10 ms once, as `select()`
does. That was Tcl's `socket-2.11`, in the baseline for years. `nbread-test`.

## `fstat()` and long names

`_dirfstat()` asks twice: the kernel says in the first two bytes how long the
entry is, without those two bytes. The second try asked for just that length, was
two short, and got the size once more; `fstat()` returned -1 with errno as it was.
From 47 characters of file name on, with `glenda` as owner, group and muid.
`_dirstat()` had the `BIT16SZ`, as 9front's libc has in both. `longname-test`.

## A listening socket after `fork()`

`listen()` puts a pipe in the socket's place and a process of ours holds the
announcement. `close()` killed that process, so a program that listens, forks
its server and closes its own copy left the child with a dead socket:
`accept()` said -1 with no errno. On Unix the child has a socket of its own.
php's http tests found it.

`close()` and the end of the process send `SIGTERM` now. The listener then looks,
at growing intervals up to half a second, whether anybody has the other end of
its pipe, and ends when nobody does (`tick()` in `network/listen.c`). Nobody
polls until then. `close()` waits for it as before, but not for long when there
has been a `fork()`. The last section of `listenleak-test.c`; `_sock_listenmark` is 9.

## Kept exit messages and reused pids

`wait.c` keeps messages of children nobody has asked for yet. If a pid came
round again, the new child was given the old message. `fork()` drops kept
messages for its pid that are older than itself (`_waitforget`). Reasoned, not
demonstrated: the case that was measured was the emulated kernel's own.

## `malloc` and `brk`

`malloc` took what it needed from the system 480 bytes at a time, with an
`sbrk(0)` and a `brk` each; that was 70% of all system calls in php's suite. It
takes 64 KB now. php starts in 0.34 s in the emulator where it needed 0.6.
`malloc-xcheck` section 5.

## `iconv()`

It crashed for every character set but the ones libxml2 has itself: musl's code
sets the thread's locale to UTF-8 through `ploc`, and here `ploc` pointed
nowhere. It reads and writes UTF-8 without a locale now. Against glibc on the
host, byte by byte: no difference for windows-125x, KOI8-R, ISO-8859-x and GBK;
in EUC-JP, Shift_JIS, Big5 and EUC-KR the tables are musl's, which differ from
glibc's for some characters. `iconv-test.c`.

## `sqrt(-1)` was 0

php's `bug42143` asks whether `sqrt(-0.1)` is false. It was 0, and so were
`fmod(1, 0)` and `sqrt` of a negative infinity; `acosh(0.5)` was a number;
`fmod(inf, 1)` never returned; `sqrt(0.5)` was off in its last digit. `sqrt`,
`fmod`, `atan2`, `floor`, `ceil`, `hypot`, `sinh`, `tanh`, `erf`, `j0`, `j1` and
`jn` were still Plan 9's, among neighbours that had come from musl. All of them are
musl's now. `gamma()` had lost its fraction (its helpers were declared without a
type, so they returned `int`) and is `lgamma()` now; and `lgamma()` set a private
`signgam` that no program could see.

`mathlib-test.c` has glibc's answers for 48 functions and 2000 arguments.

## `inet_pton` took what is no address

Plan 9's `inet_pton` took `1:2:3`, `:1::2`, `fe80::1%0` and, for IPv4, `1.2.3`;
`inet_ntop` wrote `::ffff:10.2.0.1` as `10.2.0.1`. Both are musl's now (`inet6-test`,
sections 5 to 7), with the `const` that POSIX has. `/net` does spell a mapped
address as IPv4, so `_sock_ntop()` and `_sock_inaddr()` keep to that for dialling and
for `remote`.

## `select()` on a socket that is still connecting

A `connect()` on a non-blocking socket is a process that writes to the ctl file, and
`select()` did not know of it. It called the socket writable at once, and when the
program asked about reading too -- php and curl do -- it started a copy process that
READ a conversation that was not there yet. That is an end of file, and it stays one:
php's `file_get_contents("http://...")` came back empty once in fifteen times, 12 of
150 in `connectselect-test` with the old library, none now. A time limit on the connect
did not work either, since `getsockopt(SO_ERROR)` then waited for as long as it took.

While a connect is under way `select()` is `_sock_select()` (`network/connect.c`, set
through `_selecthook`, so that programs without sockets do not link it): the pipe that
brings the result stands in for the socket. A second `connect()` answers `EALREADY`,
`EISCONN` or the error, as POSIX has it.

## `getgroups`, `getgrent` and `getpwent`

`getgroups()` failed with EINVAL whatever it was asked, and `getgrent()` and
`getpwent()` read `/etc/group` and `/etc/passwd`, which are not there. All three read
`/adm/users` now, like `getgrnam()` and `getpwnam()` (`getgroups-test`).

## `setuid(getuid())`, `ttyname`, `isatty`

From php's `posix` tests, all in `posix-gaps-test`, section 7. The `set*id` calls
failed even for the id the process has, so a program that drops its privileges gave
up; to become somebody else is still `EPERM`. `ttyname()` gave `/fd/N` for any
descriptor; it is `/dev/cons` or `ENOTTY`. `isatty()` indexed `_fdinfo` with whatever
number it got and set no errno. `pathconf(_PC_NAME_MAX)` wants the file to exist.

## `chown(path, -1, gid)`, `fchown`, `getrusage`

`-1` is "as it is", but Plan 9 has a user -1, `adm`, so `chgrp` tried to give the file
to it. What would not change is left out of the wstat now. `fchown()` was a stub that
failed and does the same; `getrusage()` was a stub that answered 0 and has the times
of `/dev/cputime`. `posix-gaps-test`, section 8.

## `nl_langinfo` gave everybody "Sun", and `strptime` is musl's

musl keeps the strings of a category in one block and steps to the one it wants; the
step was missing here, so every item was the first of its category: `MON_1` and `AM_STR`
were "Sun", `NOEXPR` was `^[yY]` and `THOUSEP` was ".". Coreutils' `ls` and `date` take
their names from it.

`strptime()` was a small one of our own. `%Y` took every digit there was, so `%Y%m%d`
never matched `20240115`; a format it did not know was passed over in silence. It is
musl's now, and like glibc's it works out the day of the week and of the year.
`strptime-test`, which found the first of these.

## More from php's tests (`posix-gaps-test`, section 9)

- `ftruncate()` cut a file that was open for reading only: a wstat does not ask how the
  file was opened. `EINVAL` now.
- `mmap()` of no bytes gave a pointer; php took it for a file it could copy, so to copy
  an empty file failed.
- `nanosleep()` took 10^9 nanoseconds and more, and said that nothing was left when a
  signal had ended it.
- `rename("dir/", "new")` was `EINVAL` for the slash.
- `syslog()` wrote past its 128 bytes when a message was longer: `vsnprintf` returns the
  length it wanted. It has the program's name, `LOG_PID` and `LOG_PERROR` as well.

### `redefinition: chown` in coreutils' `install`

The clean build stopped there, and nothing before it could have: `fchown()` had come to
need `_chowndir`, that was in `chown.c`, and so a program that calls `fchown()` got
libap's `chown` beside its own. **Its own was a mistake**: `<unistd.h>` has `#define
lchown chown`, so gnulib's `lchown.c` defined a `chown`, and one that calls itself.
`lchown.c` is out of `cmd/gnulib`, and `_chowndir` has an object of its own. *What two
functions of libap share goes in a file without a public name.*

## The POSIX names of 0.8 (`posix-names-test`, `apdup-sweep`)

96 functions, most of them musl's or a few lines. What else came out of it:

- **An archive knows a member by its file name.** `string/strxfrm.c` and
  `locale/strxfrm.c` were both compiled and the second to be archived replaced the
  first. The survivor copied `strlen` bytes and no NUL. `strcoll` was the same pair,
  which is why `strcoll_l`, in the source for years, was not in the library; and
  `stdio/error.c` hid `plan9/error.c`, so `_perror()` was declared and absent.
- **`killpg()` answered ESRCH** and did nothing, while `kill(-pgrp)` always worked.
- `PTHREAD_RWLOCK_INITIALIZER` and `PTHREAD_MUTEX_ERRORCHECK` did not exist.
- `CLOCK_PROCESS_CPUTIME_ID` was defined and `clock_gettime()` answered EINVAL.
- `pthread_attr_t` was an `int` that held the detach state, so nothing else could be
  read back. It is a struct: **a clean build is needed**.
- A condition variable keeps its clock in `l.locked`, which nothing used, so all
  zeros is still a valid one, on CLOCK_REALTIME.
- `pselect()`: the mask and the wait are two steps here, so a signal in between
  would be slept through. With a mask no single `select()` lasts more than a second.
- `RAND_MAX` is 32767, so `rand_r()` keeps 15 bits.
- In a test, `ms*1000000L` overflows above 2 s: `long` has 32 bits.

linux-abiemu ignored `pri` in `/proc/n/ctl`; fixed there.

## Stacks that all threads can see: `thread/_stack.c`

0.8, amd64 and 386. "A thread does not share the creator's stack" above is what it was, and
still is on the other architectures.

In a program with threads `main()` runs on 16 MB above the bss, and each thread on 8 MB (386: 4)
from `malloc`, or what `pthread_attr_setstack[size]` says. Only the pages that are used cost memory.
**The kernel's stack segment is still there and is what a thread has for itself**, at one address
in all of them, since `rfork(RFMEM)` copies it: `errno`, `privalloc()`'s words. Threads are made and end
on it, because two processes cannot come out of one `rfork()` on one shared stack, and nobody can
`free()` the stack he is on. So the assembly is only `_onstack(sp, f, arg)`, and it does not ask which
registers a child gets.

What `main` has taken the address of cannot be moved later, so it must be known at the start whether
there will be threads. The linker knows: `_mainstack` is a pointer without a value in `callmain.c` and
has one in `_stack.c`, which is linked with `pthread_create`. Other programs start as they did.
At first `_offstack()` was in that file too, and make, gawk and the shell got a second stack from
`pthread_exit`, which comes with every cancellation point. `nm prog | grep _threadstack` says which
programs have it. (Not the letter beside `_mainstack`: `6l` puts small variables without a value in
the data segment too, so that is `D` everywhere.)
perl has threads because its `setitimer` is one.

No guard page: a thread that runs over the end of its stack writes in the heap.

**Signals in several threads at once killed the program**, before this too: `notetramp.c` kept the
handlers that are running in one array for all threads. Each has its own now, on the kernel's
stack, on every architecture. `pthread-stack-test` 10d.
