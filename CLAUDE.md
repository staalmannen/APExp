# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What This Is

APExp (APE with experimental patches) is an enhanced ANSI/POSIX compatibility layer for Plan9/9front. Its goal is maximal GNU/POSIX compatibility — the pragmatic opposite of Plan9's NIH philosophy — so that C programs written for UNIX can be built on Plan9 with minimal modification.

**Important:** APExp is intentionally unstable between releases. Breaking changes are expected between releases; the best option for users is to download the latest release.

## Build System

The build tool is `mk` (Plan9's native make equivalent). Mkfiles use rc shell syntax, not POSIX sh.

```sh
# Full build and install (run from repo root, on Plan9/9front)
mk install

# Clean build artifacts
mk clean

# clean, plus everything installed into $objtype/bin and $objtype/lib
mk distclean

# Nuke everything -- clean plus each library's $LIB; see the warning below
mk nuke
```

**`mk install` used to need running twice** -- syscalls were not always
integrated into libap on the first pass -- and no longer does.

**Prefer `distclean` to `nuke`, and the reason is specific rather than
general.** `nuke` is `clean` plus `rm -f ... $LIB` (`sys/src/cmd/mksyslib`,
`mklib`, `mkone`), and `$LIB` is `$APEXPROOT/$objtype/lib/ape/libap.a`.
**With `$APEXPROOT` empty that is `/$objtype/lib/ape/libap.a`** -- an
absolute path into the host's own stock APE, not into this tree. Every
mkfile here assigns `APEXPROOT` itself as a literal, so it takes a
command-line override or a bad edit to get there; the exposure is one
named file per library directory rather than a tree, so the failure is
bounded, but it is a real way to delete something outside the repo and
there is no reason to run into it. `distclean` touches only
`./$arch/bin` and `./$arch/lib`, looping over the **literal** `$_ARCHS`
list, so no expansion can produce an absolute path.

**And it EMPTIES those directories rather than removing them, because
`apexp-sh` binds two of them.** A Plan 9 bind captures the directory's
**channel** at bind time; `rm -rf` destroys what that channel names,
`mk install`'s `mkdir -p` then makes a new directory with a new qid,
and the shell still running goes on looking at the removed one. Every
lookup in that union component falls through to the host's own
`/$objtype/bin` -- so the next native compile runs **stock 9front's
`6c`** and dies on `syntax error, last name: bool`, `bool` being
exactly what APExp's kencc adds. *A library that built yesterday stops
building and nothing in the message is about binds.* **CONFIRMED by the cleanest
control available**: the window was killed, a fresh `apexp-sh` started,
and `mk install` run again with no other change -- and it built. Only
the namespace differed. **A fresh `apexp-sh` is the fix whenever this
shape appears**, since any `rm -rf` of a bound directory, by any means,
leaves a window whose `/bin` is quietly the host's.

**Those two trees are build output in full.** `git ls-files amd64` is
`amd64/include/ape` and nothing else, and `.gitignore` carries
`*/bin/*` and `*/lib/*` for every architecture -- which is why
`distclean` can remove them outright and `install` recreates them with
its own `mkdir -p`.

**An ABI change still needs the full removal before the rebuild**, and
`distclean` is the way to ask for it: nothing in these mkfiles lists a
system header as a dependency, so `mk` will not rebuild an object
because `<sys/select.h>` changed. See the `HFILES` note in
`docs/notes/tk-plan9.md` for what a half-rebuilt shared struct looks
like from the outside.

The install target:
1. Removes old arch-specific lib/ape files
2. Creates output directories for all 11 supported architectures
3. Runs `./mount-include` to bind APExp headers over the system headers via union mount
4. Recursively builds: `sys/src/cmd`, `sys/src/ape/9src`, `sys/src/ape/lib`, `sys/src/ape/cmd`

**APExp does NOT install to the filesystem root.** It installs into the local repo directory tree (e.g., `amd64/lib/ape/`, `amd64/bin/ape/`), then `apexp-sh` overlays these via Plan9 union mounts at runtime.

### Running APExp

```sh
# Launch a shell with APExp overlaid on the native APE environment
./apexp-sh
```

### Supported Architectures

386, 68020, amd64, arm, arm64, mips, power, power64, sparc, sparc64, spim

The current architecture defined by the variable $objtype, for example $objtype=amd64 for x86_64.

Architecture-specific code for libap.a lives under `sys/src/ape/lib/ap/arch/$objtype/`.

### Compiler Configuration

`sys/src/ape/config` defines the APE build environment:
- `CC=pcc` (Plan9 C compiler, not gcc)
- `CFLAGS=-Fw`
- Binaries install to `/$objtype/bin/ape`
- Helper scripts install to `/rc/bin/ape`

## Source Tree Architecture

```
sys/src/
├── cmd/              # Plan9 native compilers (6c/6l/6a for amd64, 8c for 386, etc.)
│   └── cc/, cpp/     # C compiler driver and preprocessor
├── ape/
│   ├── 9src/         # APE-specific utilities (cc wrapper, stty, tar)
│   ├── lib/          # Compatibility libraries
│   │   ├── ap/       # Core ANSI/POSIX C library (organized like musl src)
│   │   ├── curses/   # PDCursesMod (with wchar support)
│   │   ├── edit/     # libedit (line editing)
│   │   ├── lua/      # Lua 5.5.0 runtime
│   │   ├── pcre2/    # PCRE2 regex
│   │   ├── bz2/, z/, lzma/, xml2/  # Compression/XML libraries
│   │   └── [auth, bio, draw, l, plumb, sec]  # Core Plan9 libs
│   ├── c++/          # apps and libs needing C++ (after lib/edg + cmd/edg)
│   └── cmd/          # APE utilities
│       ├── make/     # GNU make 4.4.1
│       ├── sed/      # GNU sed 4.2.1
│       ├── grep/     # pcre2grep 10.43
│       ├── awk/      # GNU awk 5.3.0
│       ├── lex/, yacc/, m4/  # Build tools (flex, byacc, GNU m4)
│       ├── gettext/  # GNU gettext 0.22.5
│       ├── lua/      # Lua interpreter
│       ├── bash/     # Bash port
│       ├── f2c/, p2c/, objc/  # Transpilers (Fortran, Pascal, ObjC → C)
│       └── [bzip2, xz, unrar, unace, unarj, clzip]  # Archivers
sys/include/ape/      # All architecture-independent APE/POSIX headers
sys/lib/
├── ape/locale/       # Locale data
├── perl/             # perl module library (installed by cmd/perl, not by hand)
├── qpm/              # qpm + its Node layer, GENERATED from the qpm repo (see its SOURCE)
├── pascal/           # Pascal runtime
└── tests/            # Test programs (currently just stdio-test.c)
sys/man/1/, sys/man/3/  # Manual pages
$objtype/include/ape  # All architecture-dependent APE/POSIX headers
```

### libap (Core Library)

`sys/src/ape/lib/ap/` is reorganized to mirror the musl libc source layout. Key subdirectories:

- `stdio/` — migrated to musl implementation
- `thread/` — POSIX pthread implementation on Plan9
- `aio/` — async I/O
- `math/`, `complex/`, `fenv/` — C99 math
- `network/`, `select/` — network APIs
- `arch/` — per-architecture assembly/C implementations

Multiple upstream libraries are **merged into libap**: lib9, libbsd, libutf, libfmt, libv, libmp, libnet.

### Headers

`sys/include/ape/` contains APE/POSIX headers sourced from: musl libc, NetBSD (libnbcompat), OpenBSD (queue.h via sbase), GNU, and custom Plan9 shims.
`$objtype/include/ape/` contains APE/POSIX headers that are architecture-dependent

## Compiler Enhancements

The Plan9 C compilers (`sys/src/cmd/[1-9]c/`) have been patched extensively for C99/C11/C23 compatibility:

- **C99:** VLA, compound literals, hex floats (lexed since the start, but *converted* only since the `hexfloat()` fix -- see `docs/notes/kencc.md`), complex numbers, `//` comments, `_Bool`, designated initializers, `__alignof__`, `_Generic` (C11/C23), unicode escapes
- **Bitfield support** (from @jamoson's kencc patch)
- **GAS-compatible `as` front-end** to native Plan9 assemblers (vibe-coded with claude.ai)

When editing compiler sources, changes affect all architectures — the compilers share common front-end code in `sys/src/cmd/cc/` with arch-specific backends.

## Minimizing the Build

The default build is intentionally "bloated" to catch bugs early. To build a minimal subset, comment out subdirectories in the relevant mkfiles:

- `sys/src/ape/lib/mkfile` — disable libraries
- `sys/src/ape/cmd/mkfile` — disable utilities

Safe to disable: non-C language libraries, transpilers (f2c, p2c, objc), archivers.

## Testing

`sys/lib/tests/` holds standalone programs, each built and run by hand:

```
cd sys/lib/tests && pcc -o bool-test bool-test.c && ./bool-test
```

**The convention**: print `PASS`/`FAIL` per case, exit with the number of
failures, and open with a comment saying which bug the test came from and
what it cost. **Anything testing a language or library rule should be
correct on gcc too** — checking a new test against gcc first is how you
find out whether the test or the tree is wrong, and it has caught both.

**The history of every instrument below — what it came from, what it
cost, and which of them turned out to be the visible fault — is in
`docs/notes/instruments.md`.** Read that before CHANGING one; this list
is for PICKING one.

**Five kinds, and the difference matters.** A *test* asserts a rule and
exits with a failure count. A *probe* asks a question nobody has promised
an answer to: report what it prints, do not assert it. A *sweep* asks one
question of the whole tree and either gates or does not, and its own
header says which. A *model* transcribes a function that cannot be
compiled here and checks the arithmetic on the host. A *cross-check*
links the unit under test into a host program beside the reference
implementation — the cheapest instrument in this tree, and the one to
reach for whenever the thing being tested is a pure function of its
input.

**kencc** — `bool-test`, `bitfield-test`, `compound-assign-test`,
`compound-literal-test` (**1 known failure, and it is NOT the merge's**:
an array literal's frame slot is reserved as ZERO bytes, because
`dcl.c:261` leaves `t->width` 0 for a declarator with no dimension and
`compoundlit()` calls `adecl()` before `doinit()` learns the size --
`sizeof` is unaffected, which is why bison never saw it; 0.6's
inventory has the mechanism), `designated-init-test`, `charptr-test`,
`rol64-test`, `u64float-test`, **`sizeofneg-test`** (*expected to
FAIL on APExp today, and section 6 is the one MEASURED so far*: negating
`sizeof` is 32-bit here and zero-extends, so `p[-sizeof(T)]` reads
`p + 4294967288` -- ocaml's `Tag_val`, `fault read addr=0x100b77bc8`.
**Section 5 is the control** that separates "negating `sizeof` is
broken" from "`sizeof` in a subscript is broken", section 3 asserts
the workaround every caller here must use, and section 4 checks it is
still an L-VALUE, which is why a helper function is not the fix.
`hostkencc` cannot run this one -- its `long` is 64 bits.
***ITS FIRST VERSION PASSED SECTIONS 1 AND 2 FOR THE WRONG REASON***:
they read `(long)(&p[-sizeof(value)] - p)` and **`long` is 32 bits
here**, so a genuinely wrong `p + 4294967288` truncates to
`0xFFFFFFF8` and reads back as `-8` -- *the same number the right
address gives*, through the very width bug being measured. **A pointer
difference cannot measure this**: addresses are compared as
`unsigned long long` now, and the last section writes a byte and READS
IT BACK through the bare subscript, which no arithmetic can disguise.
***THE CORRECTED RUN CONFIRMS THE MECHANISM***: 1 and 2 FAIL and the
read FAULTS at `addr=0x100407910`, whose low 32 bits are the byte it
meant to read. **But it was numbered 2b and so killed sections 3-6**,
and *section 3 is the only one that measures whether the WORKAROUND
works* -- this file's own can-hang rule, violated in a comment that
stated the reason. It is section 7 now.
***AND SECTION 3 ANSWERED: THE PREDICTION WAS REFUTED BY ITS OWN
STATED CONDITION AND THE CAST IS A REAL FIX.*** 3, 4, 4b and 5 PASS,
6 FAILS, and 7 faults last by design -- so `[- (intnat) sizeof(value)]`
does widen the negation, and the identical `pc` across the ocaml
rebuild was neither a stale build nor a failed fix but a line that
does not use `Tag_val`: `acid: src(0x210d24)` named `interp.c:445`,
`pc = Code_val(accu)`, whose macro is `[0]`. **Sections 6b and 6c are
the SECOND SPELLING** -- `int32 * sizeof`, the shape a grep for unary
minus cannot match -- and 6c is that spelling's discriminator as 3 was
for `Tag_val`. *Expected on APExp: 1, 2, 6 and 6b fail; 3, 4, 4b, 5
and 6c must pass on both compilers.*), `initzero-test` (a compound literal must
zero the members its list omits — muon's crash), `longconst-test` (an
`L` is a floor on a constant's type, not a ceiling), `switchcase-test`
(a wide case LABEL is truncated, not discarded), `structalign-test`
(`-J`, conforming layout, **three runs** — gcc, then `pcc -9 -DPLAN9`
which must FAIL, then plain `pcc` which must pass), `bitinit-test` (a
static initialiser must write the bit-field GROUP's bytes, not the
container's), **`punoffset-test`** (***the worst compiler bug found
here***: `[1-9]c/reg.c`'s `mkvar` keys an optimizer variable on
(sym, name, **OFFSET**), so writing an object and reading part of it
through a cast pointer makes two UNRELATED variables and `regopt`
EXCISES the store — in either direction, with no diagnostic.
**Sections 3/6/7/8 are controls that PASS against a broken compiler**,
because an address kept in a pointer variable spells a `LEAQ`, which is
a `D_ADDR`, which `mkvar` already marked. *The bug was never "the
address was taken", it was "the address was taken and FOLDED INTO the
memory reference"* — and it cannot be written with a union, which would
test the path that already worked), **`leawide-test`** (***the third
member of the wide-constant family***: x86-64 has `MOV r64, imm64` and
NO 64-bit `CMP` immediate and NO 64-bit address DISPLACEMENT.
`6c/cgen.c:346` folds `(x<<k) + C` into `LEAQ C(base)(index*2^k)` and
refused only a SMALL `C`, never a wide one. **Sections 4 and 5 are
controls that pass against a broken compiler.**),
**`boolptr-test`** (a POINTER converted to `bool`, at the four sites
that CONVERT rather than cast — return, initialiser, assignment,
argument. C99 6.5.16.1 allows it outright; `sub.c`'s `stcompat`
refused it, **and `com.c`'s `boolnorm` was already there and sat
behind the check that refused the operand** at all four. *The cast
form worked all along*, since `tcast[TUCHAR]` carries BIND.
**Sections 1 and 2 are why it is a test and not a compile**: the
plausible wrong fix keeps the LOW BYTE, so section 2 uses
`0x0000555500000000`, non-null and zero in every byte a `char`,
`short` or `int` conversion would keep — the perl `cBOOL` bug's shape
by another route).
**`inline-test`** (`static inline` EXPANSION, David Arroyo's series
plus the four bugs php found in it -- an inlined local outside the
frame, the caller's scope left open, `p += f()` and a call in a struct
initialiser; **it cannot tell whether anything was inlined**, a stock
compiler passes it, so read `6c -S inline-test.c | grep CALL` beside
it; `docs/notes/kencc.md` has the rest).
**`promote-test`** (the integer promotions are VALUE-preserving:
`cc/sub.c`'s `tab` kept unsignedness, so `int >= unsigned char` compared
unsigned and Lua 5.5's `freereg(fs, -1)` wrapped a register count --
`too many registers` on NetHack's `nhlib.lua`; `docs/notes/kencc.md`).
**`condvoid-test`** (two front-end rules Xaw's sources found: a `void *`
conditional arm typed as the OTHER arm's `char *`, and a DECLARED
`visible`/`hidden` swallowed as a GNU attribute after `return`/`if`/an
operator, because `lex.c`'s `lasttok` never tracks punctuation -- *the
old compiler refuses the file*, so the first result is whether it compiles).
**`truefalse-test.c` is the one NATIVE test here** — `6c`/`6l`, not
`pcc` — and has to be: APE's `<stdbool.h>` `#define`s `true`/`false`, so
a TU that INCLUDES that header never reaches kencc's own C23 keywords.
***THIS LINE USED TO SAY "an APE build" AND THAT WAS TOO STRONG***: the
masking is a property of the translation unit, not of the driver, and
go's C sources do not include `<stdbool.h>` while go's bootstrap IS
`pcc` (`cmd/go/mkfile.bootstrap:44`) — so an APE build hit the keywords
on `go.h:1093`, `int true` as a PARAMETER NAME, legal in C89.
**A `-std`-style switch to turn the keywords off is NOT worth building,
and that is measured rather than assumed**: `truefalse-sweep.py` reports
**go1.4 as the only package** in 20471 vendored `.c`/`.h` files with the
shape (311 mask the names themselves; the 3 remaining hits are prose and
macro pastes), and *go1.4 is FROZEN* — the last C implementation of Go,
which is why it is the bootstrap — so its 130 renamed sites are a cost
paid once and not on every import.

**libap** — `locale-test`, `sigset-test`, `posix-spawn-test`,
`limits-test`, `format-arg-test`, `unget-pipe-test`, `isatty-test`,
`execve-env-test`, `tz-test`, `rename-test`, `listenleak-test`,
`asyncconnect-test`, `nbread-test`, `epipe-test`, `ldexp-test`,
`binfloat-test`, `rawmode-test`, `execfail-test`, `append-test`,
`strerror-test`, `sincos-test`, `explog-test`, `fparith-test`,
`float-overflow-test`, `malloc-reuse-test`, `socket-server-test`,
`dup-fdinfo-test`, `rmdir-test`, `copyfile-test`, `deeppath-test`,
`bufexec-test`, `mkstemp-test`, `printfmod-test`, `umask-test`,
`dupbuf-test`, `dotdir-test`, `getcwd-test`, `progname-test`,
`wcstombs-test` (**every `wcstombs` faulted**, the string passed where its
address belongs; xmdemo's crash, reached by Motif's TextField under UTF-8),
`select-test`, `cxaatexit-test`, `socknonblock-test` (**`SOCK_NONBLOCK`
was `0`, so curl skipped its `fcntl` and every https:// curl hung in its
TLS shutdown**; its last section is a read that BLOCKS against the old
library, so it runs under `SIGALRM`),
`statvfs-test` (**TWO RUNS, and one alone proves nothing**: the
default mode must report space and `APEXP_STATVFS=strict` must answer
ENOSYS, and *a run of only the first cannot tell a working switch
from a switch that is never read*. Its `-DHOSTCHECK` build is the gcc
control and drops the APExp-only sections, because the host's statvfs
reports a real disk and asserting 8 TiB against it would be asserting
the answer rather than the rule. **The version marker matters more
here than usual**: the OLD library's ENOSYS is a legitimate output of
the NEW one under `strict`, so a stale libap looks exactly like a
working `strict` run),
`fcntllock-test` (**TWO RUNS** like `statvfs-test`: record locks
are ACCEPTED AND NOT ENFORCED by default, `APEXP_FCNTLLOCK=strict`
restores EINVAL; they used to refuse everything, and NetHack read
that as "somebody holds `perm`"),
`fsync-test` (**a stub that answers
FAILURE is not one that answers NOTHING TO DO** — and its section 2 is
there because section 0 passes for an `fsync` that returns 0 to
everything), `pthread-test` (**the one test here
that can HANG, so the only one that arms a `SIGALRM`** — a thread must
reach its start routine and `pthread_cond_timedwait` must actually
wait; the two are different bugs and the sections are split so),
`pthread-stack-test` (**EXPECTED TO FAIL ON APExp TODAY, 1 failure,
and that is the point**: a thread's store through a pointer to the
CREATOR'S STACK is invisible, because RFMEM shares data, bss and the
heap and not the stack. *Sections 1 and 2 are bss and heap controls
that must PASS*, since a lone section-3 failure reads equally as
"threads do not share memory" or "the function never ran" — both of
which this tree has had — and the worker reads its own store BACK, so
"the write did not happen" and "the write went somewhere else" are
different outputs. 0 on glibc), `poll-test` (the count is
of pollfd ENTRIES, a negative fd is ignored, a closed one is POLLNVAL —
the two rules whose absence makes a `while(poll())` caller SPIN),
`ucontext-test` (**the one test here with a REAL REFERENCE
IMPLEMENTATION** — glibc has ucontext, so all six sections were checked
against a working one before the VM saw them, 0 failures; *a failure on
Plan 9 that also fails on gcc is the test's bug*. Section 1 asks whether
the function ran **on the stack it was given**, which a switch that
quietly used the caller's would otherwise pass; section 3 passes the
maximum arguments because the ucontext cell sits just above them and the
failure mode of an off-by-one is `exit(0)`, so it prints a marker first),
`rdev-test` (two different files must
be distinguishable — it transcribes diffutils' `same_file()` verbatim,
because the question is what THAT function answers), `stdio-test`.
**`strerror-test.c` must be linked against `libgnu.a`** or it passes
against a broken tree and proves nothing; the command is in the file.

**Version markers.** `pcc -o x x.c` relinks against the INSTALLED libap,
so a test built from a fresh pull can run days-old library code and say
nothing. `_sock_listenmark`, `_execmark`, `_ttymark`, `_getcwdmark`,
`_printfmark`, `_dupmark`, `_dotdirmark`, `_tempmark`, `_fdinfomark`,
`_umaskmark`, `_bufmark`, `_rdevmark`, `_selregmark`, `_pthreadmark`,
`_syncmark`, `_mmapmark`, `_ucmark`, `_statvfsmark`, `_socknbmark`, `_wcstombsmark` each make the test **fail to LINK** against a libap
predating its fix. The idiom has paid thirteen times; bump one when a file changes in a way a test must see — and
it matters most where the bug's whole symptom is that nothing is
printed.

**`gd-test.c` and `gd-xcheck.sh`** are the newest pair and the shape
is worth copying: **there is no reference implementation of libgd**,
so the cross-check builds the SAME vendored sources with gcc and runs
the SAME test file, making it an A/B of two compilers over one source
rather than a comparison against an oracle. *All 47 files compiled
clean under kencc on the first attempt*, which is exactly why the test
exists — every bug this exercise can still find is a RUNTIME bug.
Every assertion is exactly checkable without a golden image: rotate 90
four times is the identity whichever way gd turns it, a PNG round trip
must return its own pixels, and scaling a FLAT image must leave it
flat whatever the filter does. ***ITS FIRST TWO DRAFTS WERE BOTH THE
TEST'S BUG AND gcc FOUND BOTH***: `gdImageRotate90` is INTERNAL
(`gd_intern.h`, not installed) so the call was implicit-`int`, the
pointer truncated and the test SEGFAULTED — this tree's own
undeclared-function invariant, inside a test written to hunt that
class — and the harness builds the test `-Werror=implicit-function-
declaration` now; then section 8 asserted that ≤256 distinct colours
survive palette conversion EXACTLY, and 1024 of 1024 pixels "changed"
because gd takes colour-cube CENTROIDS, so (0,0,0) comes back (4,2,4).
*What is exact is that the mapping is a FUNCTION OF COLOUR* — equal
colours in, equal indices out — and the drift is measured and bounded
instead. **Its control breaks `gdImageGetPixel` by one column** and
gates if the `sed` matches nothing.

**Host cross-checks** (not Plan 9 tests — they run on the build host):
`tz-xcheck`, `ctype-xcheck`, `strtod-xcheck`, `strtof-xcheck`,
`dtoa-xcheck`, `tty-xcheck` (needs `-I ttystub`), `strftime-xcheck`,
`random-xcheck`, `regcoll-xcheck` (needs a staged `regex.h`),
`strtoint-xcheck` (THREE compiles — a `-D` rename collides with the
header, so it renames the SOURCE with `sed`), and `strerror-xcheck.py`,
which has to be a script because **APE's errno NUMBERS are its own**, so
only the NAMES line up.
***AND `cxxapp-host.sh` READS `Makefile.am` NOW, through
`hostkencc/amsrc.py`***: for automake the authority is not a link rule
— automake WRITES the link rule — so it is `<prog>_SOURCES` plus
`nodist_<prog>_SOURCES`, expanded RECURSIVELY (`re2c_SOURCES` is
`$(re2c_HDR) $(re2c_SRC)`, and a one-level expansion answers
`src/main.cc` and nothing else). **A source that is not in the tree is
looked for in `bootstrap/` and a name in neither is a hard error**,
because the compile loop SKIPS a file it cannot find and 60 of 67
would have read as a clean run. ***Its define scrape took every `-D`
in the file and handed `re2c` an empty `RE2C_LANG`***, which belongs
to the eleven OTHER programs that file builds — that harness's own
fault number four, through a different build system — so it reads
`AM_CXXFLAGS` and `<prog>_CXXFLAGS` only, and leaves out what sits
inside an `if`/`endif` arm. *Per ASSIGNMENT and not per variable*: the
first version marked the NAME, and `AM_CXXFLAGS` is appended to both
inside the arm and outside it, so a define the program really takes
went missing and the run reported a finding the reader had
manufactured. **Its OFILES-drift check also dropped the LAST object**
(it exited before printing the one line that does not end in a
backslash) and rewrote every object to `.cpp`, which answers
"everything differs" for a package written in `.cc`.
**`lzmacrc-xcheck.{c,sh}` GATES, and it is the cheapest thing in this
family**: it compiles the real `liblzma/check/crc{32,64}_{small,fast}.c`
with gcc — flags DERIVED from `lib/lzma/mkfile` — and asks for the
published check values, which needs no reference implementation because
a CRC is a pure function of its input and no ABI question enters the
answer. **It also gates on WHICH ARM the mkfile selects**, upstream's
`Makefile.inc` being an either/or that this tree had made a both, so
`lzma_crc32` had two definitions in one archive. *Its control replays
the pre-fix config and prints the VM's own `00 00 ff ff`*, which is
what makes the finding positive rather than an absence; 11 failures,
every assertion in the file, where the prediction said 7.
**`malloc-xcheck.{c,sh}` is the ALLOCATOR's**, and the one here that
builds its subject out of the real sources with no extraction at all —
`malloc.c`, `free.c`, `realloc.c`, `aligned_alloc.c` and
`mallocwatch.c` compiled by gcc with the public names renamed out of
glibc's way, against a fake break, under `-fms-extensions` for the
unnamed `Lock;`/`Header;` members. Five sections, **418 checks, 0
failures**; section 3 replays EDG's own pattern — 48-byte headers at
the base of 65536-byte blocks, chained, the region table `realloc`'d
while blocks are live, then the chain walked as `free_memory_region`
walks it. **Sound for the allocator's arithmetic; VOID for `sbrk`**,
whose fake here always succeeds, is always contiguous and is never
moved by anyone else — and `_malloc_growtop` rests entirely on
`sbrk(0)` telling the truth about a break something else may have
moved. ***Its control — grow-in-place with the top-of-heap test
removed — found TWO of its own checks that could not fail***: the
first control `abort`ed in section 1 and so NEVER REACHED section 3
(each section has its own process now, the can-hang rule applied to
can-abort), and with that fixed it passed everywhere, because section
1 put the growing buffer at the TOP of the heap, where growing in
place is correct, and section 3's table-growth condition never fired
once in 400 blocks. *A section measuring a malloc-only pattern while
claiming to measure a realloc one, and a clean run that looked
identical before and after.*
**`edgbaked-xcheck.sh` asks which ABI a GENERATED CORPUS is baked
for**, which is a different question from any of the above: EDG's C
back end folds `sizeof` into integer literals, so the 2.9M lines can
only be built by a compiler that lays those structs out the same way.
91 sites, named by the one shape that carries its own type
(`((T *)(alloc_fe(NULL)))`), each against the DWARF of a real
`gcc -g -c`: **83 agree, 4 arrays, 4 disagree — `+8`, `+8`, `+24`,
`+8`.** *One direction and one modulus is the finding, not the four
names* — the corpus wants `long` to be 4 bytes, which kencc is and gcc
is not. **So the host-built cpfe is sound for compile-time questions
and VOID for anything at run time**, the same bargain `hostkencc`
strikes; `docs/notes/edg.md` has the watchpoint chain that proved it,
and the thing it replaced was a confident reading that the crash was
the static-init gap. Its `array` column is a HEURISTIC, reported and
not counted, and **its control has two halves because the first alone
passes for a regex that matches everything**.
**`munmaptrim-xcheck.{c,sh}`** is the one that checks a function's
BOOKKEEPING rather than its arithmetic: the script cuts `p9_munmap` and
its table out of `__p9_syscall.c` **by marker** (never transcribed, and
it gates if a marker stops matching) and links them against a fake
`_SEGDETACH` that records what was released. *The bug it guards is not
a crash in the function but the function freeing a segment the caller
is still using*, which is invisible from inside and expensive from the
VM. No external oracle, so its control is a deliberate break and has
been run **four times**: the old start-address-only rule gives **8**
failures, the old `_SEGDETACH` fallback **2**, deleting the malloc
arm's page round-up **1**, and `*basep = p` **3**.
***AND THAT LAST ONE GAVE 0 THE FIRST TIME.*** Its sections read
`mmap_table[0].base` and then checked that what was released matched
it — both sides from the same field, so it held however wrong the
field was. The harness wraps `malloc` now, as it already wrapped
`free`. *The assertion had been phrased against the thing under test
instead of against something independent of it*, which is the shape
to look for when a break does not fire.
**`makectx-xcheck.{c,sh}`** checks `makecontext`'s FRAME on the host,
and **it compiles the real `ucontext.c` rather than a copy** — no
extraction and no markers to rot, which is possible only because
everything structural in that file is C and the assembly knows just
"eight slots". It exists because the one number spanning the two
languages (where the ucontext pointer sits in the new frame) fails
SILENTLY on the VM. No external oracle, so its control is a deliberate
break: the cell off by one gives **3** failures, `SP` not one slot below
**1**. ***Its first run reported its own STUB***: the real
`_setmcontext` never returns, the fake recorded and returned, and
section 3 duly failed — *the assertion was right and the fake was
wrong*, which is the shape to recognise rather than argue with.
**`hostkencc/clisp-mirror.sh` stages clisp's generated tree on the
host** so the host kencc can compile and inspect it -- `--flags` prints
the compile line, `--compile` builds all 31 TUs and GATES. *Its
`intparam.h` is a MODEL*: the probe is built with gcc, so
`long_bitsize` is patched 64 -> 32 afterwards, and leaving that out
makes `oint` 32 bits and wastes a round concluding the object
representation is broken.
***AND `hostkencc/ocaml-mirror.sh` IS THE THIRD, AND ITS FINDING LOOKED
EXACTLY LIKE ITS OWN STATED LIMIT***: byterun's 48 C TUs by gcc, the two
generated headers made here (the `jumptbl.h` sed DERIVED from
`cmd/ocaml/mkfile`, `version.h` computed as the rc script does,
**including the awk**, which exists so a minor of `08` is not an invalid
octal constant). Its first run was `compiled 1, errors 48`, every one
`conflicting types for 'int64_t'` -- *character for character what this
family warns about as the LP64-host/LLP64-target artifact*, and it was
`HAS_STDINT_H`: `caml/config.h:75` typedefs the C99 types `#ifndef`
it, the overlay's `s.h` answers nine `HAS_*` questions and never that
one, and APE has a conforming `<stdint.h>`. **The errors that look most
like the instrument's limit are the ones to read before dismissing.** 48
of 48 now. ***Its control reported `DID NOT FIRE` first***, because
`config.h:23` is `#include "s.h"` -- a PLAIN include -- and the staged
copy sat at `ctl/caml/s.h` where nothing looks: *a control placed where
the compiler does not search reports the finding as absent.* **Deliberately
excludes `otherlibs/unix` and `otherlibs/str`**, socket and termios glue
written against APE's headers, so a gcc compile of them measures glibc.
**`hostkencc/php-mirror.sh` is its php counterpart and `--compile`
answers `compiled 514, errors 0`** -- the whole php build, by a
host-built `6c`, in about a minute. ***UNLIKE clisp's THERE IS NOTHING
TO STAGE***, since php's generated parsers, scanners and
`zend_vm_execute.h` all ship in the tarball -- so the file is the FLAG
SET and the source list, **both DERIVED from `cmd/php/mkfile` with
sed** (`DEFS`, `INCS`, `PCRE2FLAGS`, `KECCAKFLAGS`, `OFILES`), with a
gate if a variable comes back unexpanded. It replaced eight rounds
that each cost a VM rebuild to learn about ONE compile error; its
first run returned all eight at once. **Its own two faults are the
shapes to recognise**: it matched the Keccak flags on the DIRECTORY,
which reads like the mkfile's rule and is not it
(`ext/hash/hash_sha3.c` takes them too, from `ext/hash`), and it
passed `CFLAGS` through, whose leading **`-c` means "compile only" to
`pcc` and "print `const if`" to `6c`** -- dozens of lines that read
exactly like diagnostics.
***AND `--undefined` ASKS THE LINK'S QUESTION WITHOUT A LINKER, WHICH
THIS PARAGRAPH FIRST SAID IT COULD NOT***: `6c -S` names every symbol
each unit DEFINES (`<>` marks a file-local one) and REFERENCES, so
references minus global definitions minus each unit's own statics,
over all 515, is what `6l` would complain about -- handed to
`apfunc-sweep.py` for "does libap have it". **READ, do not gate**: the
sweep sees C function definitions only, so assembly reads as
`declared` and DATA as `absent` (ten of php's 283 are one or the
other, all present). *Its positive control is one command and names
the three symbols the VM's `6l` actually named.*
***AND `hostkencc/` BUILDS ALL TEN C COMPILERS WITH gcc***, from the
shipped `sys/src/cmd/cc` and `[1-9kqv]c` plus go1.4's `lib9`/`libbio`,
already vendored at `sys/src/external/go1.4` — which **compiled with gcc
on the first attempt, 89 objects, no diagnostics.** `--probe` runs the
ten-backend construct sweep this tree otherwise does on the VM and
**reproduces the recorded answer exactly** (ten compile `regpair-min`,
eight compile `regpair-probe`, `kc` and `vc` fail at `:242`). It found
two real defects at once: `cc.h:47`'s `NVAR` (a latent out-of-bounds
write once `ulong` is not 32 bits) and three backends declaring
`swcmp(void*,void*)` against the shared definition's `const`. **LP64
host against an LLP64 target**, so sound for compiles/crashes/diagnostics
and for A/B of two builds of the same sources, UNSOUND for anything
keyed on `long` being 32 bits — `specbits-model.py` still exists for
that. ***`agree.c`, THE CODEGEN CONTROL, HAS BEEN RUN AND PAID FOR ITSELF ON
THE FIRST DIFF***: 131 lines each, and `widecase` differed
SEMANTICALLY — the host emitted `CMPQ BP,$4294967296`, **an immediate
x86-64 does not have**, because `6c/cgen.c`'s `immconst()` tested
`n->vconst == (vlong)v` with `long v`, a round trip that answers "fits
in 32 bits" only where `long` IS 32 bits. `int v` now (same number on
Plan 9), and `widecase` matches instruction for instruction. *The
second member of the family `NVAR` opened, and the one that mattered.*
**What remains is the ORDER of commutative terms** in two functions —
identical multisets, same value — from `cc/scon.c`'s `acom2`, whose
comparators tie-break on **the addresses of the array elements qsort is
permuting**, so the order is whatever the host's qsort does. *Not
fixed*: a stable tie-break would change every binary's code on Plan 9
for no correctness. **So codegen from the harness is sound with one
named exception**, and a diff showing anything beyond those two
orderings is a finding. ***And the qsort mechanism was "refuted" first
by a control that could not separate the hypotheses*** — an insertion
sort agreed with glibc because both reverse runs of ties.
**The LINKERS are deliberately not built**: `[1-9]l/pass.c` uses
`sizeof(long)` to size TARGET data. *Its first `--probe` reported all
ten passing, because kencc's `diag()` writes to STDOUT* — a check that
passed for the wrong reason, caught only by the recorded number.
***AND `hostkencc/cxxlib-host.sh` COMPILES THE WHOLE C++ LIBRARY WITH
g++***, which is possible only because of the rename: with the
implementation namespace changed to `std`, `sys/include/ape/c++` is a
REPLACEMENT standard library, so `g++ -nostdinc++` puts it in exactly
cpfe's position. The one adaptation is the FILE NAMES — cpfe finds
`<algorithm>` as `algorithm.stdh` and the plain name is a DIRECTORY —
plus the four predefined macros cpfe has and gcc has not
(`__EDG_RUNTIME_USES_NAMESPACES` above all, without which
`class exception` lands in the global namespace). ***`--portable` AND
`--headers` ARE BOTH LOAD-BEARING AND EACH WAS PROVED BY A RUN THAT
HID FAILURES***: g++ defines `__GNUC__` so a plain run takes the gcc
arm of all four selectors, and a combined TU stops at the error limit
— **combining the flags turned up ten failures the gcc-arm run had not
shown**, which is why the parser reads every word and not `$1`.
`--run` builds and executes the test. **Sound for everything that is
not cpfe itself**; it says nothing about the C output, the template
model or the ABI. It found `split_buffer.h`, which cpfe never reached.
**Its `--instantiate` CONTROL NO LONGER FIRES**, so that mode's clean
`0 of 5` says nothing; 0.6's inventory has it.
***ITS SIBLING `hostkencc/cxxapp-host.sh` ASKS THE APPLICATION'S
QUESTION*** — can the library build a real package in
`sys/src/external/c++`? It **reports rather than gates**, reads the
object list and the `-D` set from the package's OWN makefile, STUBS a
missing header and ANNOUNCES the stub, and its control is a compile
compile FLOOR plus, now, `bad == 0` and no stub — **unrar is 44 of
44**, so the control has become a regression gate on a result rather
than on a finding. The four harness faults that each gave a
result-shaped non-result are in the ports list above, and so is what
the harness was WORTH, which was not the missing name it was looking
for. **Two tests came out of it, and both found something no
compile-only check could**: `cxx-wstring-test.cpp`, the one test here
whose subject is a COINCIDENCE — six library sites pass an element
count where `memcpy` wants bytes, and `sizeof(char)` being 1 made every
one correct for the only character type anything tested — and
`cxx-striter-test.cpp`, **whose control had to be SPLIT** because the
whole file cannot compile against the pre-fix headers, so
`-DCONTROL_SECTION2_ONLY` leaves the one section that gives a wrong
ANSWER rather than a wrong diagnostic. Both carry **libstdc++ as the
reference for one flag** (`-DREFERENCE`).
***AND `cxx-pair-test.cpp` IS THE THIRD, AND ITS SECTION 8 IS WHY A
SORT TEST HAS EIGHT CASES.*** The first `sort` here kept the pivot at
`*first` and guarded both partition scans with `lhv < rhv`, which
stops the second early: **8a/8b/8c/8e failed and 8d/8f/8g/8h passed**
— the all-equal, two-element, one-element and string cases are
exactly the ones a broken partition gets right. Hoare's original now.
*Its `for_each` control had to be rewritten TWICE*: `return
t_function();` does not build for a lambda, so it "fired" by proving
a lambda has no default constructor, and `t_function(func)(*first);`
is the most vexing parse. **And its control refuses to run unless the
UNBROKEN subject builds** — the first run reported all three breaks as
`FIRED (did not build)` while the baseline was broken too.

***AND `cpp-xcheck/` IS THE CHEAPEST INSTRUMENT IN THIS TREE***:
`cpp-xcheck.sh` builds kencc's OWN `cpp` with gcc on the build host and
diffs it against `gcc -E`. **`cpp` needs eleven Plan 9 names in total**
— about sixty lines in `p9/` — so preprocessor questions do not need the
VM, which *three probes and five refuted readings were spent not knowing*.
`hideset-cases.c` holds the cases and `R8`-`R11` are **C99 6.10.3.5
EXAMPLE 3 verbatim**; `--regress A B` diffs two builds of cpp over real
files (clisp's 31 TUs, and all 1128 `.c` under `lib/ap`). *Sound for
TOKEN questions only* — the binary is gcc's, so ILP64 where kencc is
LLP64, and `#if` arithmetic stays the VM's. Its root guard fired on its
own first run, for the FOURTH time: this directory is four levels below
the root, not three.
***Several of these need TWO compiles*** and the reason is the same every
time: a `-D` that renames libap's function out of the reference's way
applies to the CHECKER as well, and the sweep then compares libap against
itself and reports a clean number. *Break the unit on purpose and check
that the instrument notices.*

**Sweeps** — `apdecl-sweep.py` (a call whose non-`int` return type
nothing declares), `apehdr-sweep.py` (every `sys/include/ape` header
standalone, plus a TOGETHER case for collisions only a combination can
show), `rceq-sweep.py` (**gates**: a bare `=` in an mkfile recipe cannot
parse. ***ITS `RULE` WANTED TWO COLONS AND SO READ ONLY ATTRIBUTE
RULES*** — `install:V:` and nothing else — so every ordinary
`target: prereq` recipe in the tree was invisible to it: **870
recipe lines before, 1859 after**, with 0 findings both times. *A
gating sweep reporting 0 over lines it cannot see* is the failure its
own header already warned about for backquotes. **Found by control,
not by reading**: a bare `=` planted in `cmd/php/mkfile`'s `clean:V:`
was reported and the same `=` in one of that file's `%.$O:` rules was
not — *planting the break in one place would have passed*, which is
why `--control` now covers an attribute rule, a PLAIN rule and a
backquote, plus two that must NOT fire, and fails on exactly the
plain rule against the old regex), `mkcont-sweep.py` (**gates**: a logical line mk cannot parse. TWO
shapes, and *the second was added after the first reported 0 over
it*: a comment ending a continuation, and an INDENTED line that is
not a recipe — `cmd/php/mkfile` ended its `OFILES` at an ordinary
entry and left a tab-indented one orphaned five comment lines later.
**Recipes are the whole difficulty**, since every recipe body is
indented and has no `:` or `=`, so the discriminator is what the last
non-indented logical line was; `--control` carries one of each shape
*and a real recipe*, because a control without one would pass for a
version that reports every mkfile),
`ishadow-sweep.py` (does NOT gate — most hits are deliberate),
`hosthelper-sweep.py` (**does NOT gate, on purpose**: which mkfile
recipes run a binary the same mkfile builds, and whether it was built
with `hostcc`. A `no` is a QUESTION — a build-time helper should use
`hostcc`, a bootstrap stage cannot — so a gate would demand a change
that must not be made. Its first run **missed its own positive
control**, because it expanded `NAME=./thing` in recipes and not in
targets, and bash's rule is `$MKBUILTINS:`),
`bfmove-sweep.py` (which bit-field groups the sharing rule moves; a
LOWER bound, with an UNKNOWN column it reports rather than counts),
`apfunc-sweep.py` (**does NOT gate**: for each name, does libap
DEFINE it, only DECLARE it, or neither — **three states, and the
middle one is the point**, since a `config.h` claiming a
declared-only name link-fails far from the claim. `dlopen` and
`dlerror` are that state. Written for clisp's hand-answered
`config.h`; **its control caught two faults in two runs** — a `ROOT`
three `dirname`s deep where `sys/lib/tests` needs four, which made
every answer a confident `absent`, and a missing `\b` that reported
`setenv` as defined in `fenv/fenv.c` by eating the `fe` of
`fesetenv`. *The second is the worse shape: a hit, naming a real
file.* The control checks WHERE and not just whether, for that
reason),
`cfghdr-sweep.py` (**gates on ONE thing**: a `#define` in an
autoconf TEMPLATE that the hand-answered `config.h` does not carry.
`autoheader` emits only `#undef NAME`, so anything spelled `#define`
in a `.h.in` is text copied STRAIGHT THROUGH -- and *reading the
GENERATED config as a list of capabilities, which is how php's was
written, does not show it*. php's template copies three, and without
them `zend_map_ptr.h:82` answered `not a function` / `syntax error,
last name: ZEND_API`: an undefined identifier where a storage class
belongs, in a shape **every `ZEND_API` in php has**. 21 names were
missing in all. It does NOT gate on an unanswered `#undef` -- php's
template asks 696 questions and 474 are deliberately silent -- nor on
a name the answered file invents, which is reported because only the
author can tell a port's own addition from a typo. *It found one of
each on its first run*: `PHP_OS_FAMILY`, which `main/php.h:38` computes
itself so defining it was a collision, and five in clisp's config
that nobody has looked at. **Its LIMIT is that it reads names and not
arms** -- a `#define` inside a platform arm nobody takes is reported
though the omission is right -- so `PAIRS` holds only pairs whose
findings someone has read. **Its control caught two faults in two
runs**: the include guard is a `#define` like any other and was
demanded of the answered file, and a name the template both `#define`s
in a dead arm and `#undef`s elsewhere is a QUESTION rather than
verbatim text),
`ptrout-sweep.py` (**GATES**: `(char **)&x` on a 4-byte X ID -- Motif's
`XFindContext` into a `Window` overwrote a return address; `--control`
reads the pre-fix files out of git), `asmout-sweep.py` (**does NOT gate**: 403 GNU extended asm sites
with an OUTPUT operand under `external/`, classified by their
enclosing `#if`. **278 are guarded by `__GNUC__`/`_MSC_VER` and so
are correct as written**, 97 are other-arch, and **28 are the
dangerous class** -- an x86 guard with no compiler guard, libwebp's
shape -- *of which not one is compiled by this tree*. It answers the
question a STRICTER compiler creates, "where would the next build
stop", and ***the answer was confirmed by a full `mk install`
completing*** afterwards. It cannot gate because nothing here reads a
mkfile. **Two of the 28 were already solved independently**: zstd's
`cpu.h` reads `!defined(Plan9)` and its mkfile passes `-DPlan9`, which
is corroboration the class is real. **Control in two halves** --
libwebp's pre-fix header out of git MUST classify X86-REACHABLE and
the current one must NOT, since the first alone passes for a
classifier that fires on everything),
`baketype-sweep.py` (**does NOT gate**: a vendored package
declaring an APExp `sys/` typedef ITSELF has taken a copy of the
platform ABI that no header change can reach. **50 disagree, 48
inside `#if` arms this platform never takes** (gnulib and friends),
and the unguarded ones are the class that bites: EDG's
`unsigned short ino_t/dev_t` made its `struct stat` 88 bytes where
libap's `stat()` writes 104, smashing cpfe's return address on every
input. *It found the second unguarded pair by itself.* **Limits are
in the header**: it reads `#if` TEXT not arithmetic, it searches BOTH
header roots because APExp has arch arms (`_ptrdiff_t` was a false
positive on the first run against the generic arm alone), and it does
not resolve alias chains. **Control in two halves** -- the pre-fix
`host_envir.c` out of git MUST come back UNGUARDED+divergent and the
current one must NOT),
`cxxbuiltin-sweep.py` (**GATES**, unlike `baketype-sweep`, because
there is no arms-nobody-takes problem: a `__builtin_x` reached with
no capability test is a hard error on any compiler without one, and
cpfe is one. It exists because the four compiler-identity SELECTORS
were fixed and called the whole class — the other half is a builtin
with no test at all, nine in `numeric_limits.h` and one in
`addressof.h`, and ***`cxxlib-host.sh --portable` could not see
them***. **Its control caught two faults in two runs**: it reported
its own explanatory PROSE (comments and string literals are blanked
now, `truefalse-sweep`'s lesson), and its sibling rule hardcoded
`builtin/`/`generic/` so it reported two files that are perfectly
guarded — upstream uses the same indirection as `gcc_clang/`/`msvc/`
and `buildin_realization/`/`no_realization`, *a rule written from the
examples in front of you fires on the next naming convention*, so it
asks structurally now. One EXEMPT entry with its reason),
`truefalse-sweep.py` (**does NOT gate**: which vendored TUs use
`true`/`false` as an IDENTIFIER without defining the names themselves —
the shape kencc's C23 keywords break. **Its positive control is
EXTERNAL and has to be**, since the one package it found is already
fixed: `--control` stages the pre-rename `go.h` out of git and fires on
it. *Its pattern was widened twice before any number was written down* —
8148 hits when `return true;` matched, 379 when block-comment
continuation lines did, 3 once comments and literals are blanked).

**Models** — `clitzero-model.py`, `sualign-model.py`, `bitinit-model.py`,
`specbits-model.py` (after the `a68335214` merge: do the specifier
bits still fit a 32-bit `long`, and does anything alias? It READS the
enum out of `cc.h` rather than transcribing it, and **`--old` replays
the numbering the merge replaced**, which is what makes the headroom a
number: `TNORET` was `1L<<31` with **0 shifts spare**, and `TCFLOAT`
aliased `TAUTO` and `TCDOUBLE` aliased `TEXTERN`).
They exist because **kencc's own sources need Plan 9's `<u.h>`, so the
first build of any `cc/` change is the VM's**. Each extracts or
transcribes the real function and checks it on the host.
`sualign-model`'s control is `tmp/abi-bf-before.acid` — the real pcc's
real answer; `clitzero-model` has no external oracle so its control is a
deliberate break; `bitinit-model` is the only one with an EXTERNAL oracle
(gcc's own object bytes) and `--old` replays the replaced code.

**Probes** — `apeabi-probe` (compiled twice, `pcc -c -a` against
`pcc -9 -c -a`; the DIFF is the ABI cost, named struct by struct, from
the compiler itself), `edgtuoff-probe`, `edgscope-probe`, `tarhdr-probe`,
`tarblock-probe` (**must be built with tar's own `-I` flags**),
`chickenword-probe`, `vtparse-probe`, `vtlayout-probe`,
`cppelif-probe` and `cppskip-probe` (**`pcc -c`, result is whether
they COMPILE**, and BOTH are measured now. ***`cppelif-probe` passes:
cpp's skipping is FINE*** — `#elif` after `#ifdef`, after
`#if defined()`, and `asm volatile` with extended operands in a
skipped arm are all skipped correctly, so *the mechanism it was built
to catch does not exist* and `unix.c:851` had another cause, still
unexplained and no longer live. **The clue it was built on did not
hold either**: two `[stdin:N]` numbers ten apart were read as proving
cpp emitted the skipped arms, and they prove nothing, because cpp
removes lines AND inserts `#line` directives. ***`cppskip-probe` is
the one that found something***: cpp tokenises skipped blocks: an unterminated quote or a bare
apostrophe inside `#if 0` is a hard error under kencc and a warning
under gcc, *so prose containing `don't` inside an untaken arm will not
compile here*. **They are two files because one killed the other**:
cpp aborted on that line and `6c` never ran, so the other three cases
were unreported rather than cleared — a case that can kill the
preprocessor belongs in its own file, the same rule this tree has
about cases that can hang. The macros are INVENTED because the first
draft used `__x86_64__`, which gcc defines, so the arm meant to be
skipped was compiled),
**`asmout-probe` and `asmok-probe`** (**`pcc -c`, and the result is
whether they COMPILE — the first MUST FAIL and the second MUST
NOT.** *Neither is readable alone*: a compiler that refused every
`__asm__` would pass the first and break php's 50 files. kencc
swallows `__asm__ ( ... )` whole, which for a barrier loses a FENCE
and for an asm with an OUTPUT operand loses the VALUE — `6c -S`
emitted `MOVL swapped_bytes+-4(SP),AX`, *a read of an uninitialised
stack slot returned as the answer*, with only a `used and not set`
warning that reads like dead-code noise. Reachable because **APExp
defines `__x86_64__` itself**, which is right for architecture
questions and is also how a package picks its x86 asm; `__GNUC__` is
defined by nobody here, which is why packages guarding on the
COMPILER were never affected. Blast radius measured with `hostkencc`
BEFORE shipping: php 581 TUs 0 errors, libwebp 7 of 125. Two files for
the `cppelif`/`cppskip` reason, and `asmok-probe`'s WARNINGS ARE
EXPECTED — read the exit status),
`cppaste-probe` and `cpplimit-probe` (**BOTH ANSWERED AND BOTH
NEGATIVE, kept as regression ladders.** `cppaste` is 7 paste shapes,
`cpplimit` is a token limit (16405), a length limit (135221 chars) and
two-CONCATs-per-expansion — *three probes built UPWARD from guesses,
three negative results.* The fault was the HIDESET and
`cppclisp-probe` — the real `GEN_F_op2` copied character for character,
built DOWNWARD from the source — reproduced it on the first run.
**And the correlation these files were built on was an ARTIFACT TWICE
OVER**: the twelve residual `CONCAT`s are at `flo_rest.d:303`/`:310`
inside `GEN_LF_op2_0`, two per `s=0` call site, not at the six sites
these notes named — *six pairs cannot make twelve, and twelve was
already written down*),
`regpair-probe` and `regpair-min` (**native, and their result is
whether they COMPILE** — the bug they found is FIXED, so they are
regression tests now, and **the only things here that ask a non-amd64
backend anything**: run both against all ten `[1-9kqv]c` after any
change to `cc/`'s type tables),
`tagconst-probe` (**native, `6c -S` AND `6l -l -a`, and its answer is
now fixed**: `MOVQ $subr_tab_data+281474976716536(SB)` from both. It
was built with THREE outcomes rather than two, because compiler,
object file and linker each lose a wide link-time constant with the
same symptom — and the third is the one that happened. *Its first
command refuted the reading the file itself was written on*),
`devreg-probe` (**no host form and `pcc` only** — which files APE calls
regular and whether `select()` then reports them readable; the subject
is what *rio* serves, so run it in a rio window with no wish running,
and note that it never READS any of them, since reading `/dev/mouse` is
the call that hangs),
**`mmaptrim-probe`** (**ANSWERED, and the answer it was not built to
ask is the one that mattered.** Section 0: *0 of 8* 2MB mappings come
back 2MB-aligned, every one misaligned by exactly `0x1ff000` — a 2MB
grid, off by one page — so php's Zend allocator does trim; sections 2
and 3 say both trims survive. **But three of the eight `mmap` calls
FAILED**, and 10MB is not a memory limit, so **section 0b** asks how
many mappings a process may HOLD, at three sizes, *with the prediction
written down first*: slots give the same count at every size, address
space gives one falling as 1/size. It was **5 at 2MB and 5 at 16MB**,
and 64 at a size below `SEG_THRESHOLD` — the control. ***AND THE FIX
DISARMED IT***: with `SEG_THRESHOLD` at 64MB all three of 0b's sizes
take the malloc arm, so it answers 64/64/64 — right, worth keeping as
the regression check that `mmap` spends no slot, and *unable to say
how many slots exist*. **Section 0c** asks the platform instead,
`_SEGATTACH` in a loop at 64KB: **5**, the same number over a 256-fold
range of sizes for a total of 320KB, which excludes memory outright.
*A section whose cases have collapsed onto one path is a check that
can only pass.* **Two of its
sections can kill the process, so it takes an ARGUMENT**: no argument
runs the tail trim, `3` runs the head trim, never sharing a run,
because a section that can kill the process hides every section after
it. Calls `_mmapmark`, since a probe built against stale library code
reports a lie shaped like the platform's answer), and
`mkrecipe-probe/`, which is a whole mk DIRECTORY because the question is
what `mk` hands `rc` (`mk -k all`; `-k` is not optional).

**Shell and Tcl** — `bash-fdloop-test.sh`, `bash-comsub-test.sh` (a
BISECT, not a test: read `/tmp/comsub.log`, not the exit status),
`execfd-test.sh`; `bacon-test.bac` (the first BASIC test, because BaCon
ships none — and its exit status is NOT the failure count); the 25
`tk-*.tcl`; the harnesses `tk-runall.tcl`, `tk-runtest.tcl`,
`tcl-runall.tcl`, `itcl-runall.tcl` (**must run under `itclsh`**),
`tcl-fileevent-test.tcl`, `tcl-stdchan-test.tcl`, `tcl-machexp-probe.tcl`
(needs `$APEXP_STRTOD_DEBUG`), `tcl-fltmax-probe.tcl`, and
`tests/apexp-links.tcl`, which declares the `symlinks` constraint.
**Both Tcl harnesses REFUSE or WARN unless the test interpreter is
present**, because a suite failing for a missing package and one failing
because the port is broken give the same count.

**rc harnesses** live in **`sys/lib/tests`** beside everything else --
*this line said `rc/bin` and that was wrong; only `fdwatch` and
`vts-bash` are there* -- namely `bash-runtests` (which prints its own
validity line FIRST and refuses the result if it is not 0), the five
ladders `bash-scriptladder`, `bash-forkladder`, `bash-ifsladder`,
`bash-fileladder`, `bash-lineladder`, and **`go-ladder`** (**does NOT
gate, on purpose**: seven rungs from `go version` to
`go test sort strings`, and the useful output is the HIGHEST RUNG
REACHED, which a gate would throw away at rung 1. Rungs 4 and 5 are
split because *a linker can emit a file that is not a working
program* -- `miniperl`'s gap -- and rung 7 is the first that measures
CORRECTNESS rather than plumbing. `$GOROOT/src/run.bash` is the real
suite and is deliberately NOT a rung, because it can hang and a ladder
whose last rung hangs cannot be read for position), and **`qjs-ladder`**
(**does NOT gate**: the QuickTS port printed `-h` and nothing else, not
even a `throw`'s stderr, so every probe sends stdout/stderr to FILES and
reports byte counts beside the answer a gcc-built qjs gives, and the
native-call probes turn "which call threw" into an EXIT STATUS, which
survives broken printing), and **`sys/lib/qpm/scripts/qpm-ladder`**
(thirteen rungs from "qjs prints" to a nested install, a `require` of
it and `qpm run` through a linked `node_modules/.bin`; every rung runs, the first FAIL is the one to read; its control is a
`curl` that always fails). **They are rc on purpose**: a harness
written in the shell under test dies with it.

`sys/src/ape/lib/libressl/test/` is separate — upstream's own ML-KEM and
SHA-3 vectors, run by `mk test` there.

Beyond that, testing is still mostly ad-hoc — compile a program under
APExp and see whether it builds and runs.

## Current Development Focus: 0.7

**The plan and the running state are in `docs/releases/0.7.md`**; 0.6's
open-bug inventory stays in `docs/releases/0.6.md`. Five items:
the archivers, go/clisp/chicken, cross-compilation, portable_stl, and a
C++ proof-of-concept application.

**`$objtype` is what you compile FOR; `$cputype` is what you run ON.**
Headers and libraries take `$objtype` — they are compiled *against* —
and binaries take `$cputype`, because they are *executed*.
***386 CROSS-COMPILES: `objtype=386 mk install` COMPLETES.*** Ten
blockers, and every one was a thing that stopped being true for
everyone and was only ever checked on amd64. **perl is the only
package still gated out**, for its amd64 `config.h` and not for
anything to do with cross-compiling as such; the other ten
architectures are untried. The walk is in `docs/releases/0.7.md`.
**`tclConfig.sh`/`tkConfig.sh` are GENERATED** by `lib/tcl`/`lib/tk`'s
mkfiles into `$objtype/lib/ape` — a TEA configure needs them, and the
one already in the tree (`external/tcl/unix/tclConfig.sh`, tracked)
is **somebody's Linux configure output**: `TCL_CC='cc'`, `-O2`,
`NOTIFIER_EPOLL`, `.so`. *The answer was not missing, it was wrong.*
`sys/src/ape/config` and `apexp-sh` were already right; **`mount-include`
was not**, and bound the target's headers and libraries using
`$cputype`. *On a native build the two strings are equal, so nothing
could ever have shown it.* Hardcoding is NOT the problem: a grep for
`amd64`/`6c`/`6l`/`6a` across every mkfile in `sys/src/ape` finds two
non-comment hits and both are deliberate.
**The blocker that comes first is `stddef_arch.h`, which existed for
three architectures out of eleven** — the 64-bit ones, which are LLP64
under kencc and need `size_t` forced ahead of `<stddef.h>`'s own arm.
`<stddef.h>`, `<sys/types.h>`, `<limits_generic.h>` and
`<stdint_generic.h>` all include it **unconditionally**, so a missing
copy is a failure at the first `#include <stddef.h>` in the first file
compiled. 386 has one now. *The other seven are left out deliberately:
a cross build stops at the first thing missing and there will be more,
so the next should be found by a build rather than guessed.*
**And a recipe that runs a binary it just built cannot cross-compile**
— but **every such tool in this tree emits architecture-independent
text, so the question is COST and not possibility.** `mkbuiltins`
writes `.c` from `.def`; `embedder` prints a C header from `.meson`
scripts; `objc1` writes the C that `$thecc` then compiles; `miniperl`
writes `perlmain.c`. All four could run on the host. What differs:
*`mkbuiltins` and `embedder` are SINGLE-FILE tools* — one `hostcc` and
they are done, and both are. *`miniperl` and `objc1` ARE the port*, so
they need more than one word — **but "building the port twice" was an
overstatement and the cheaper route is to USE THE HOST BINARY THE TREE
ALREADY REQUIRES.** `apexp-sh`'s own first line is "APExp must already
have been built for `$cputype`", so after any native build
`$cputype/bin/ape/objc1` and `.../perl` exist and can do the
translating. *`objc` is cheaper still than that*: its stage 1 is
**147 files of Objective-C upstream has already translated to C**, so
a host `objc1` builds from them with `hostcc` and nothing needs
translating to get it. What a cross build then wants is stage 1's
BINARIES for `$cputype` and its RUNTIME LIBRARIES for `$objtype` —
the same split as everywhere else, applied inside a two-stage build,
rather than two whole builds. **The cost is version skew**: a host
binary left by an older native build generates from sources that have
since moved, and `perlmain.c` lists the extensions, so it is the kind
of staleness that compiles and is wrong.
**This file twice said a "bootstrap stage" CANNOT be host-built
because the binary it runs is the product. That is wrong**, and it is
what kept `embedder` in the wrong group for a round: *it was
classified from its position in a list instead of from reading
`tools/embedder.c`.* **Open the tool before deciding which kind it
is.**
**THE RULE IS `hostcc`**, `rc/bin/ape/hostcc`: one line of rc that
sets `objtype=$cputype` and execs `pcc`. Use it for anything the build
RUNS rather than ships. It is a command and not a
`HOSTCC=objtype=$cputype pcc` variable for two reasons, both about the
`=`: **a variable holding an assignment is invisible to
`rceq-sweep.py`**, which reads the mkfile TEXT and not what mk expands
it to; and an assignment is legal only LEADING, so such a variable
used anywhere but the start of a recipe line is a parse error in a
mkfile that reads fine. `hosthelper-sweep.py` reports who uses it.
**`mount-include` had to change with it**: every bind there is for
`$objtype`, including one over `/sys/include/ape`, so a host compile
during a cross build would have read **stock 9front's APE** — or the
target's `stddef_arch.h` — and said nothing. It now also binds
`$cputype/include/ape` and `$cputype/lib/ape` when the two differ, and
the header-order invariant is what makes that enough.
**Its companion is `$objtype` where `$cputype` was meant**, which is
the same confusion one level down: a tool that is EXECUTED takes
`$cputype` and only the things it reads or writes take `$objtype`.
`bash/mkfile`'s `LD` was `$objtype/bin/pcc` and answered `exec header
invalid` — a 386 binary handed to an amd64 kernel. *`BIN=` is the
counter-example and is right as it stands*: that is an install
destination, not something the build runs. So is
`cmd/pax/mkfile:189`'s `PAX_SAFE_PATH`, which is a path the finished
binary uses **on the target**.
**But for a TOOL the right answer is usually no path at all.** The
absolute paths on `LD`, `YACC` and `LEX` are residue from early APExp,
when nothing stopped the host's copy answering first; **`apexp-sh`
binds `$cputype/bin` and `$cputype/bin/ape` over `/bin` and sets
`LD=pcc` itself**, so a bare name is already this tree's own — and a
bare name has no architecture in it to get wrong. `LD=pcc`,
`YACC=bison`, `LEX=flex`. *A path is for something read as a
DIRECTORY*, like `objc`'s `OBJCBIN`, which is where the driver looks
for stage 1's `objc1` and so takes `$cputype`.
***THE FIRST CROSS BLOCKER IS FIXED AND IT WAS A TYPE TABLE.***
`objtype=386 mk install` got past `mount-include` and stopped on
`8c -FTVw ar.c`: `ar.c:586 bad in naddr: REGPAIR`, which is
`as->offset = ap->size;`, both members `vlong`, in a file this tree
has never touched. **The cause was `cc/sub.c`'s `typesuvinit[]` having
lost `TVLONG` and `TUVLONG`** — `8c/cgen.c` opens with
`if(typesuv[...]) sugen()`, so a 64-bit value stopped being a memory
object, fell into the register path where it is a PAIR, and a pair
reaches `naddr`, which can only take an address. *Invisible on amd64,
where a vlong is one register and `6c/cgen.c` has no such line.*
**It is now past `sys/src/cmd` entirely** — every compiler, assembler
and linker builds for 386 — and the eleven-round hunt is in
`docs/notes/kencc.md`, which is where to read it rather than here.

**Two consequences that outlive the bug.** First, **`typecmplx` is a
RETURN ABI**: `cc/pgen.c` reads it to decide the hidden `.ret`
pointer, so the same missing entry had moved every `vlong`-returning
function off upstream's convention on all eleven targets. Restoring it
needed a **matched pair** — the array *and* a new `typesuc` for the
64-bit backends to point at — because APExp had made two changes that
cancelled on amd64 and only one of which survived on 32-bit targets.
*A fix that restores upstream's data without restoring upstream's use
of it is half of one, and the half I shipped first broke the build.*
Second, **`regpair-min.c` and `regpair-probe.c` are regression tests
now**, and the only things here that ask a non-amd64 backend anything.
**ALL TEN BACKENDS COMPILE `regpair-min.c` and eight compile the
probe**, against a prediction written down before the run with a
refutation condition per backend. *One clause confirmed, two refuted.*
**The confirmation is the load-bearing one**: 5c's and qc's recorded
failure on *returning* a vlong was this same bug, through `pgen.c`'s
hidden `.ret` pointer — three backends, three symptoms, one cause,
filed at the time as three pieces of work. 1c and 2c, predicted to
stay broken, compile both files.
***The two that fail are kc and vc, on case 3 — and the fault is
UPSTREAM's, newly exposed rather than newly caused.*** `d->offset = v`,
widening into a `vlong` member, answers `unknown op in lcgen: CAST`:
of the six backends whose `cgen` hands a vlong to `sugen`, four have a
way out of `copy:` for a 64-bit value and kc and vc have none.
**Their `cgen.c` differs from 9front HEAD by `OALLOCA` and the
`true` → `cond` rename and nothing else**, and upstream's `typesuv`
carries `TVLONG` as ours does again — so *the emptied table that broke
8c was MASKING this on those two.* **This tree's rule about a fix
reaching code nothing reached before, applied to a compiler.** Not
fixed (sparc64 and mips, nothing builds for either); in 0.6's
open-bug inventory with the mechanism. **And "kc regressed" is only
half right**: vc appears in neither of the first run's two lists, so
its earlier state was never measured — *a name absent from a list is
not a measurement, including a list in these notes.*

**Three reading errors from that hunt, each of which cost rounds:**
*(1)* `git bisect` could not reach it — this repository's ROOT COMMIT
already carries `isbool`, `vlasizevar`, `alignas_req`, `_Generic` and
VLA, so a bisect runs to the root and reports "always broken", a wrong
answer shaped like a result. *(2)* **Read any `diff -r` against
`/sys/src` as two forks, not as a patch set.** `Spec` exists upstream
and nowhere in APExp's `cc.h`, so much of a 3768-line diff was 9front
moving forward rather than our patches — the second attribution error
in the same direction. **APExp's kencc base is dated**: it has
`3ea08ad83` (2025-12-28) and lacks `a68335214` (2026-06-10), so the
fork point is between those, and "stock compiles it" meant "9front
from before December 2025 does". *(3)* A compile-time result can only
name a LINE, so it rots when the file is edited above it; key a
results table on the CASE and re-key rather than renumber.

**portable_stl: MERGED, and one of the two "no"s this paragraph used to
carry was wrong.** The install question stands: its `CMakeLists.txt` has
**no `install()` rule and no `configure_file`** — the single target is
the gtest binary, so *the headers are the product* and installing is a
copy, which is what was done (`sys/include/ape/c++`, 80 entries, plus
`.stdh` public entrypoints for the common headers).
***THE NAMESPACE ONE WAS WRONG AND IS WITHDRAWN.*** This file said the
implementation namespace "cannot become `std`" because the library
already declares `namespace std` itself for `initializer_list` and
`type_info`. That is true and is **not an obstacle**: those two are
declarations the core language requires in `std`, so after the rename
they simply coincide with the rest of the library instead of sitting
beside it. *A fact about the code was read as a conclusion about the
change.* It is `std` now.
**What does NOT go away is the convention underneath**, and that was
the half worth keeping: `vector::push_back` returns
`expected<void, ...>` because the library is exception-free by
construction, so this is a usable library and **not a drop-in `std`**.
`docs/notes/cxx-library.md` has the limitations and the conformance
roadmap.

## What is open, as a list

**The whole history of every entry below is in `docs/notes/ports.md`
and `docs/notes/edg.md`.** What is here is the state and the next step.

**`_OPTIONAL_APPS` is read, not recalled.** `grep -n 'optional'
sys/src/ape/cmd/mkfile` and read the list; this paragraph has been stale
twice by naming a state the mkfile had moved past, and line numbers go
stale faster than names. **The reason for caution is unchanged**: one
failing entry aborts the whole tree's `mk`, so anything newly enabled is
a thing the next full rebuild can stop on, and *a port that has only been
built by hand has not been measured in that position*.

**The clisp campaign — A WORKING PORT NOW, still out of the default
build.** It is kept as its own section rather than folded into the list
below because the nine bugs it flushed out are the reason the list
below is shorter than it was, and four of them were in the COMPILER and
silent:
- **clisp** — ***THE NEXT STOP WAS A KENCC PREPROCESSOR BUG AFFECTING
  EVERY PACKAGE IN THE TREE, AND IT IS FIXED.*** `lisparit.c` answered
  `flo_rest.d:338 name not declared: TO_F_`: `cpp/expand()` painted a
  macro's expansion with `HS(name) | {macro}` where Prosser's algorithm
  specifies `(HS(name) & HS(')')) | {macro}` for a CALL, so **a macro
  whose NAME was manufactured by `##` carried the paste machinery's own
  hideset into its body** and any macro that helped build the name
  stayed hidden there for good — clisp's two-level `CONCAT`, twelve
  times. **The first half of the fix HANGS**: with the intersection but
  the old NAME-only painting, a `)` written in a macro body has hideset
  0, so mutually recursive `a(x)->b(x)`/`b(x)->a(x)` preprocesses for
  ever; the loop now paints `NAME` and `RP`, which are the only two
  types whose hideset is ever read. ***AND THE FIX CAME WITH A 27x
  SPEEDUP***, because painting RP made an EXISTING cost visible —
  `newhideset` compared its candidate against every hideset seen so far,
  quadratic per file — so it is hash-interned now: `spvw.c` 15429ms ->
  579ms. *A correctness fix whose cost exposed a bigger win than the fix
  itself.* **The instrument matters more than the bug**: see
  `cpp-xcheck/` above, which was available for the whole campaign while
  these notes said kencc "cannot be compiled on the build host at all" —
  true of `cc/` and the backends, generalised to a directory it did not
  cover. *Check which sources actually need `<u.h>` before accepting
  that a question needs the VM.*
  `config.h` is hand-answered, `ARCHDEF` covers every `$objtype`.
  ***PAST `lisparit` NOW, AND THE SECOND OF THE THREE BLOCKERS WOULD
  HAVE BUILT AND NOT WORKED.*** (1) `modules.c` wanted the GENERATED
  `clisp.h`; `makemake.in:2606` takes that only for
  `unix && !cross` and otherwise passes **`-DNO_CLISP_H`**, which
  includes `lispbibl.c` like every other `$CPARTS` file — upstream's
  own route, and right here because `clisp.h` is for EXTERNAL MODULE
  WRITERS and this port is `--without-dynamic-modules`. (2)
  **`lispbibl.d`'s `bit(n)` is `(1UL<<(n))` and `wbit` falls back to
  it**, while `WIDE_HARD` (defined for AMD64) puts the type tags at
  bit 48+ — `cons_bit_o` is 54. On every other `WIDE_HARD` platform
  `unsigned long` is 64 bits so the fallback is fine; **kencc is the
  first LLP64 one**. *Measured*: `x & (1UL<<54)` folds to `MOVL $0,AX`,
  so `consp`/`atomp`/`symbolp` were all constant false in a GC'd Lisp.
  Widened at `bit`/`bitm`/`minus_bit` rather than at `wbit`, because
  `constant_var_p` reaches the same hazard through `header_flags`
  without touching `wbit` — two families, one cause — and because
  widening there makes kencc agree with LP64, where `bit()` is already
  64-bit. (3) `config.h` said `/* #undef vfork */`, which is autoconf's
  "vfork WORKS" answer; APExp has none, so `#define vfork fork` (its
  own fallback). *The prose beside the macro already said "vfork is not
  provided"* — the hand-answered-capability shape again, after
  `VALID_FILENAME_CHAR`.
  ***AND THE GC CRASH WAS `~0UL`, THE SAME LLP64 FAMILY A THIRD TIME.***
  `lisp.run` ran, got to `init_subr_tab_2`, and died in `gc_mark` with
  a general protection violation; acid showed `DX = BP =
  0x000100000041a7c0` — `subr_type` 0x01 over a good heap address —
  being dereferenced at `6(DX)` with **no mask**.
  `lispbibl.d:4010`'s `hardware_addressbus_mask` is `~0UL`, which means
  "nothing is dropped" and is 64 bits on every LP64 platform CLISP is
  built on; under kencc it is `0x00000000FFFFFFFF`, so the tag bits read
  as *dropped by the address bus* and `type_pointable()` takes its
  UNMASKED arm. On a 68000 or an Alpha that is upstream's intended
  optimisation; x86-64 traps on a non-canonical address.
  ***THE SAME EXPRESSION IS EVALUATED TWICE, TWO WAYS***: the `#elif`
  that selects the form tests the mask in the PREPROCESSOR, where `#if`
  arithmetic is 64-bit, decides the mask is needed and emits a runtime
  check — which the COMPILER then evaluates in 32 bits and answers the
  other way. *A constant that disagrees with itself between cpp and cc.*
  Fixed as `0xFFFFFFFFFFFFFFFFUL` (upstream's own spelling at `:2768`);
  1087 sites move to the masked form and `gc_mark` now ANDs with
  `0x0000FFFFFFFFFFFF` before dereferencing.
  ***AND I HAD WAVED THAT `~0UL` THROUGH A ROUND EARLIER***:
  `STACK_ADDRESS_RANGE`'s `~0UL` was checked and correctly cleared
  because it occurs only in `#if` — and the verdict was generalised to
  the other `~0UL` eleven lines away, which is used in a C expression.
  **A verdict about one use of a constant is not a verdict about the
  constant.**
  **All 31 TUs compile clean under `hostkencc` (`6c -J -p`)**, and
  ***`lisp.run` LINKS AND RUNS***. `base:V:` is now the three-stage bootstrap
  from `makemake.in:2870-2920` — `interpreted.mem`, then
  `compiler.fas`+`halfcompiled.mem` (*the same command as stage 1
  re-run*: `LOAD` prefers a `.fas`, so the image comes back with a
  compiled compiler), then `lispinit.mem` from `init.fas`.
  **Nothing needs installing first**: `init.lisp` loads by BARE NAME,
  so `-lp <srcdir>` plus the build dir as cwd resolves everything and
  `-o ./` lands the `.fas`; *the one file that must be created* is
  `config.lisp`, a copy of `cfgunix.lisp`. **The 86-name list is
  DERIVED from `makemake.in`'s own shell, not transcribed** — run with
  this port's settings and diffed against the mkfile, 86 and 86,
  identical including order, and each feature test matches a `#+`
  guard at the end of `init.lisp`.
  ***STAGE 1 COMPLETES.*** `interpreted.mem` is built: every file in
  the 86-name list loads, `config.lisp` last, the GC stats print and
  it exits clean. So the derived list and the whole `-lp`/`-o ./`
  arrangement are measured rather than swept, and the three
  wide-constant compiler bugs plus `mkvar` were what stood between
  `lisp.run' running and the bootstrap working. **Stage 2 now stops
  compiling `compiler.lisp`**: `trap: fault read addr=0x1a`, a small
  offset off a null-ish pointer, unattributed.
  `sys/src/ape/cmd/clisp/debug-stage1` runs stage 1 with
  `EXT::SHOW-STACK` armed; its header carries the three ways the
  invocation was got wrong by hand.
  ***AND `-J` IS NOT OPTIONAL WHEN `6c` STANDS IN FOR `pcc`***: without
  it `stream.d:17311` answers `duplicate cases in switch 8`, because
  `sizeof(ffloatjanus)` is 4 under `-J` and 8 under the 9front rule.
  *That was written down as a clisp bug before the flag was checked.*
  Historically: `configure` reaches `C compiler cannot create executables`
  under hundreds of `5: Bad file descriptor`, and the fd mechanism is
  **cleared** (`execfd-test.sh`, 11 sections, 0 failures), so that is a
  configure that could not write its own log. **`config.h` is
  hand-answered now** (`cmd/clisp/config.h`), and `configure:V:` builds
  and RUNS upstream's own `intparam`/`floatparam` probes for the other
  two generated headers — *those must not be hand-answered and must not
  use `hostcc`*, because they measure the compiler and kencc is LLP64,
  so a host run reports the wrong widths rather than none.
  ***AND THE STRONGER REASON TO HAND-ANSWER IS THAT A WORKING CONFIGURE
  WOULD GET THIS MACHINE WRONG.*** `mman.c:44`'s `mprotect` is
  `return 0` — a stub answering SUCCESS — so a configure probe passes
  and sets `HAVE_WORKING_MPROTECT`, which `lispbibl.d:3013` reads to
  switch on the GENERATIONAL GC, whose write barrier is page protection
  plus SIGSEGV. *The barrier would never fire and the collector would
  free live objects.* The memory model is forced the same way and is
  not a preference: `p9_mmap_impl` refuses `MAP_FIXED` to an address,
  so `SINGLEMAP_MEMORY` is impossible, and a mapping cannot grow in
  place, so `TRIVIALMAP` is too — `lispbibl.d:4259` then selects the
  malloc-backed `SPVW_BLOCKS`/`SPVW_MIXED`, a supported upstream mode.
  ***AND THE FOURTH LLP64 ONE WAS `(long)&x` ON A STACK ADDRESS.***
  `lispbibl.d:9320`'s `sp_jmp_buf_to_jmp_buf` rounds the address of a
  local `sp_jmp_buf` and hands it to `setjmp`; `(long)` truncated it
  and the compiler sign-extended it back, so
  `0x00007ffffffde498` reached `setjmp.s:34`'s `MOVQ SP,0(BP)` as
  `0xfffffffffffde498` and faulted. **The registers named it before
  the stack did** — `SI` held the true address and `BP` its low 32
  bits sign-extended, to the digit — and *a STACK address is what made
  it visible*: non-canonical, so it traps, where a heap pointer
  mangled the same way would have scribbled and survived. `uintP`
  now. **The control is `6c`'s own output**: `MOVQL BP,BP` then
  `MOVLQSX BP,BP` around the `ANDL`, and neither after. **A sweep
  found no second LIVE site** — the other `(long)`-on-an-address casts
  are in `foreign.d` and `MULTITHREAD`, neither of which this port
  compiles.
  ***ALL THREE BOOTSTRAP STAGES COMPLETE AND IT INSTALLS.***
  `lispinit.mem` is 3,048,296 bytes. `install` lays out
  `$objtype/lib/ape/clisp/{base,data}` — `lisp.run`, `lispinit.mem`,
  and the two data files, which are **already tracked source**
  (`utils/unicode/UnicodeDataFull.txt`, `doc/Symbol-Table.text`), so
  nothing needed pre-installing. `linkkit`/`build-aux`/`full` are for
  EXTERNAL MODULES and `--without-dynamic-modules` rules them out.
  **`rc/bin/ape/clisp` replaces upstream's `clisp.c` driver**, whose
  only job is to find its own executable and supply `-B`/`-M`:
  `execname.c:153` is `#error "not implemented: find_executable()"`
  for every platform it does not know, and rc says the same thing in
  one line *and* stays architecture-independent, because `$objtype` is
  a runtime variable where `-DLISPLIBDIR` would have been baked in.
  ***AND IT EVALUATES LISP***: `clisp -x '(print (+ 1 2))'` answers
  `3`. **It answers it TWICE and prints the banner, and both are
  upstream's**, checked at source rather than assumed: `-x` forms go
  to `SYS::MAIN-LOOP` through a string input stream (`spvw.d:3601`),
  which is a read-eval-PRINT loop, so `print` writes 3 and the REPL
  echoes the returned 3; and `argv_verbose` defaults to 2
  (`spvw.d:2418`) with `print_banner()` at `>=2` (`:3316`), suppressed
  automatically only for `SYS::*QUIET*` or batch mode. For a script,
  `clisp -q -x '(progn (print (+ 1 2)) (values))'` — no banner, and
  zero values means no echo.
  **NOT in `_OPTIONAL_APPS` yet, and the blocker is now purely the
  BUILD COST**: `install` depends on `build` depends on `base`, a `V:`
  target, so a tree-wide `mk install` would re-run the whole
  three-stage bootstrap every time. Making `install` depend on
  `$BUILD/lispinit.mem` as a FILE instead is the change that would
  make enabling it cheap.

**Ports built and running**, each with what is NOT measured:
- **go** — ***SIX OF SEVEN RUNGS, INCLUDING THE CORRECTNESS ONE.***
  `sys/lib/tests/go-ladder` reports: `go version go1.4.3 plan9/amd64`;
  GOROOT/GOOS/GOARCH/CGO_ENABLED all as `-DGOROOT_FINAL` baked them;
  **`go build` and the binary RUNS**; `go run` runs; and
  **`go test sort strings` is `ok` for both** — upstream's own
  assertions against this compiler and runtime, which is the first
  thing in this port that is a capability rather than a stage.
  *Rungs 4 and 5 are separate deliberately and both passed, so this is
  not `miniperl`'s gap.*
  **The one failure is `go list std`**, and it is specific rather
  than general: the GC reports `invalid heap pointer`, and the span
  it names is `0x8d0c000-0x0-0x8d10000` with the object INSIDE it —
  `start<<PageShift` and `(start+npages)<<PageShift` are both right
  and **`s->limit` is 0**, which alone fails `mgc0.c:379`. `limit` is
  written in only two places (`malloc.c:391`, `mcentral.c:204`), and
  since `start<<PageShift` printed correctly either would have given
  a non-zero value. The stack is `scanstack` → `gentraceback` →
  `scanframe`, i.e. the bad word was found **scanning a goroutine's
  frame**, under `os.(*File).readdir` (`os/dir_plan9.go:15`) —
  go's own Plan 9 directory path, walking the whole of `$GOROOT/src`.
  ***THAT `go test` PASSES REFUTES "the collector is broken"***: those
  test binaries allocate and collect freely. So this is one path, not
  the runtime.
  ***`GOGC=off go list std` PRINTS 156, THE RIGHT NUMBER***, so the
  heap data is fine and it is purely the collector on that path.
  ***AND THE OBVIOUS READING OF THAT MESSAGE IS WRONG***: `state=2`
  is `MSpanFree` (`malloc.h:404`), and a free span having `limit` 0
  is simply what a free span looks like — *the field that looked
  broken was the one field behaving*. What it actually says is that a
  word in a goroutine FRAME was scanned as a pointer and points into
  FREED memory; go1.4 scans stacks PRECISELY, so a non-pointer is
  scanned only if that frame's STACK MAP claims the slot is one.
  ***AND THE READDIR PATH IS INNOCENT***, measured:
  `sys/lib/tests/go-readdir-probe.go` walks `$GOROOT/src` with
  `runtime.GC()` every 200 entries and completes — 297 dirs, 2759
  files — **both with the GC on and with `GOGC=off`**. So the frame
  that is scanned wrongly is elsewhere in `go list std`
  (`go/build`, the package graph, `matchPackages`), and
  `os/dir_plan9.go` being at the bottom of the traceback was where
  the GC happened to fire, not what caused it. *The obvious
  candidate was refuted by the cheapest instrument available.*
  **Whose bug it is is NOT established**: go1.4's plan9/amd64 port was
  new and thinly exercised in that release, so upstream is a live
  candidate beside `6g`/`6l`, which this tree's `pcc` builds and which
  this release found four silent miscompiles in. **Out of the default build**; four earlier
  stops were all this tree's own mkfile (the `bool` keyword, a missing
  `-c`, Makefile backslashes in a `-D`, `-DPLAN9` doing two unrelated
  jobs) and are long past.
- **EDG** — `cpfe` builds, runs, and translates: `c++ -v -K /tmp/t.cpp`
  takes a toy through cpfe and through `cc -c` with no complaint, which
  is the first end-to-end measurement the driver has had. **It then
  fails at the LINK, on a template**: `main: undefined: _Z5twiceIiET_S0_`
  — `int twice<int>(int)` — because under EDG's default mode an
  instantiation is emitted by NO translation unit and a separate
  `edg_prelink` pass is meant to place it. *We have no prelinker and mk
  cannot naturally express one*, so the default can never link a
  template here; the tree had already measured this from the other end,
  556 of 558 undefined `_Z` names in cpfe's own link being
  instantiations emitted nowhere.
  **`eccp` passes `--instantiate local`, and IT LINKS**: the same
  command now runs cpfe, `cc -c` and the link with no complaint and
  `./a.out` returns. *The prediction and its refutation condition were
  written down before the run and the condition did not fire*, so the C
  back end does honour the mode and **C++ with templates is a working
  pipeline on this machine** — which is the first thing in this port
  that is a capability rather than a stage.
  **THE SILENCE IS CORRECT AND THE TOY RETURNS ITS ANSWER INSTEAD.**
  `/tmp/t.cpp` is a virtual base with an override, a destructor, a
  template, and `int main(){ D d; B *p = &d; return p->f() + twice(3); }`
  — no `printf` anywhere, so nothing should print. **But it is not inert
  either: it returns `2 + 6`, and `echo $?` is the measurement.**
  ***8 means virtual dispatch AND the template both work at run time***
  — `p->f()` reaching `D::f()` for 2, `twice(3)` for 6. **7 means the
  vtable resolved to the BASE** (`B::f()` returning 1) with the template
  fine, which is a different bug in a different place. *A program that
  links and runs is not a program that works*, and here one command
  separates three outcomes rather than two.
  **Its cost is named rather than feared**: internal linkage gives each object
  its own copy, so a template's static data member or a static local
  inside a template function stops being one object shared across the
  program — a program whose correctness rests on that identity is
  silently wrong rather than loudly broken, and one translation unit
  cannot show it. `-C` (COMDAT) stays for the runtime's duplicate
  typeinfo, which `local` does not touch.
  ***IT CRASHED ON EVERYTHING, INCLUDING AN EMPTY FILE — FIXED, see
  the `struct stat` entry above; the bracketing below is kept because
  it is what found it.***
  `sys/lib/tests/cxx-bisect`'s case 0 — an empty translation unit, run
  before any header — answers `fault read addr=0x1 pc=0x1`, so **this
  is not about the C++ headers** and the 35 header runs after it would
  only reprint one crash. *That is what the case-0 control is for*: a
  bisect that cannot say "everything fails" cannot tell "this header
  breaks cpfe" from "cpfe is broken", and the first version of the
  script went straight to the headers.
  ***`cpfe-ladder` BRACKETS IT: `--version` WORKS AND `-E` CRASHES.***
  A bad option is diagnosed, `--version` prints, and then
  **preprocessing an empty file dies with `pc=0x1`** -- so semantic
  analysis, IL and the whole C back end are cleared in one line. *Its
  rung 3 was mine to get wrong*: bare `-E` answers
  `check_target_config: must use SoftFloat library`, the DOCUMENTED
  refusal without `--target win64`, so it measured a missing flag
  rather than the preprocessor.
  ***AND IT IS FOUND: EDG's OWN `struct stat` WAS 88 BYTES AND libap
  WRITES 104.*** `cmd/edg/mkfile` passes **NO -I and NO -D** -- "each
  file declares everything it uses" -- so the generated corpus carries
  its own `typedef unsigned short ino_t/dev_t` and its own
  `struct stat` built from them, member-identical to APExp's. **This
  release widened both to `unsigned long long`** (64-bit qids,
  `struct stat` 88 -> 104) and *a header change cannot reach a copy*.
  `get_file_modification_time` puts that 88-byte struct ON THE STACK
  and `stat()` writes 104 -- sixteen past the end, over the return
  address, which is exactly why the fault is `pc=0x1`: Plan 9 has no
  stack protector, so a smashed return address is returned to.
  **Measured with the host `6c`: 88 old, 104 new, 104 for APExp's real
  header.** Fixed in five files. *It accounts for every observation
  the ladder made*, above all the one rung that PASSES -- a
  nonexistent file makes `stat()` fail, so nothing is written and
  nothing is smashed. **`baketype-sweep.py` is the general form**: 50
  vendored declarations of an APExp `sys/` typedef disagree, 48 inside
  `#if` arms nobody takes, and the sweep found the second unguarded
  pair (`util/edg_prelink.c`) that I had missed by hand.
  ***AND RUNG 3, A NONEXISTENT INPUT FILE, PASSES*** -- so the 27
  `fe_translation_unit_init` calls (direct, no function-pointer
  dispatch), `fe_init_part_2` and the LEXER's own `fopen`
  (`lexical.c:30694` -> `host_envir.c:10072`) all ran, and **the fault
  is after the source is successfully opened**, on a path common to
  `-E` and full translation, independent of content. *That also
  clears `mmap`*, which this release changed heavily:
  `open_mapped_input_file` serves PCH and IFC modules only, never a
  source file -- checked, because "EDG maps its input" is a plausible
  sentence and is not true. **Its pass condition had to be tightened
  first**: any non-zero exit passed it, which a command-line error
  gives too, so it now requires a diagnostic NAMING the file. Every
  crashing rung also reports its stdout byte count now -- cpfe emits
  a `#line` before any token, so 0 means it died before the first
  emit and non-zero means inside the output loop.
  ***A FULL REBUILD DID NOT MOVE IT, AND `regs()` SAYS WHY IT WILL
  NOT.*** `PC` is **1 exactly**, `TYPE` 0xe with `ERROR` 0x14 decodes
  to a user-mode **INSTRUCTION FETCH**, and `SP` is an ordinary stack
  address -- so this is a CALL through a function pointer holding 1,
  not a dereference and not the stack. **A table entry of 1 is not an
  uninitialised one** (a static-init gap leaves zeros), and EDG's
  generated C indexes functions by `a_function_number`, so a function
  NUMBER reaching a call site where a POINTER belongs is the shape
  that fits. **`acid: src(*SP)` names the caller in one command** --
  the `CALL` pushed the return address before the fetch faulted.
  *That also refutes the cheapest of the three readings below*, which
  was the half-rebuilt corpus.
  **What bears on it otherwise is that TWO LAYOUT RULES HAVE
  LANDED since cpfe last translated a toy** — the bit-field
  head-sharing `follow` rule in `cc/dcl.c` and `gbitagg`'s static
  initialiser — and EDG's corpus **folds `sizeof` and `offsetof` into
  integer literals**, so it can only be built by a compiler that
  agrees with the one that generated it. `mk distclean` before
  `mk install` (a half-rebuilt 2.9M-line corpus with two struct
  layouts in it is exactly what a jump to address 1 looks like from
  outside), then `edgtuoff-probe` for whether pcc still puts those
  two members at 400/416, then `edgscope-probe` and
  `structalign-test`.
  ***THE HOST-BUILT cpfe CRASHES TOO AND IT IS A DIFFERENT BUG, now
  on a measured mechanism rather than an absence***: it needs `long`
  to be 8 bytes and kencc's is 4. `edgbaked-xcheck.sh` has the four
  short allocations and `docs/notes/edg.md` the watchpoint chain. *So
  the host build is sound for compile-time questions and void at run
  time*, and **the static-init gap is still open but has stopped being
  the suspect for either crash** — the only evidence pointing it at one
  was that backtrace.
  **Also open**: `__thread` silently dropped.
  ***THE CRASH IS FIXED AND THE C++ LIBRARY IS MEASURED FOR THE FIRST
  TIME.*** `cxx-bisect` answers **19 ok, 16 error, 0 CRASH**, and all
  16 are fixed. **Eleven of them were ONE SHAPE**: four files chose an
  implementation with `#if defined(_MSC_VER)` ... `#else /* clang and
  gcc */`, a split by COMPILER IDENTITY where the question is
  CAPABILITY — and cpfe is a third thing, defining neither `_MSC_VER`
  nor `__GNUC__`, so it took the gcc arm and reached `__integer_pack`,
  `__builtin_is_constant_evaluated` and `__LONG_LONG_MAX__`.
  `common/compiler_builtins.h` asks directly now. **Two of the four had
  no portable arm to select**: `make_integer_seq_generic.h` is new (the
  doubling recursion, whose obvious shape is ill-formed — a partial
  specialisation may not have a non-type argument whose type depends on
  its own parameter), and `limits_msvc/` turned out to BE the portable
  arm with only its directory name saying otherwise.
  The rest: `std::std_error` did not exist (the rename rewrote 21 USES
  and left the 1 DEFINITION), `using max_align_t = ;` was an alias to
  nothing, `<cstdint>` declared `imaxdiv_t` (`<cinttypes>`'s) and not
  `int32_t`, five names were re-exported from `::` into `std` that the
  library defines in `std` itself, EDG's C++98 `std::unexpected`
  function collided with C++23's class template, the **no-RTTI**
  `typeid_wrap` called `typeid`, and `move_algo.h` had a stray
  `template` disambiguator — **the one of the sixteen where cpfe is
  right and g++ is lenient**.
  ***AND THE SELECTORS WERE ONLY HALF THE CLASS***: the next VM run
  gave **27 ok, 7 error, 1 CRASH**, and all seven errors were a
  builtin used with NO test of any kind — nine `__builtin_nan`/
  `huge_val` sites in the SHARED `numeric_limits.h`, outside both
  limits directories, plus `memory/addressof.h`, which has no sibling
  at all. **`--portable` could not have caught them**: it forces the
  SELECTORS, and a bare `__builtin_x` answers to no macro while g++
  has the builtin — *a flag that forces the arms you know about says
  nothing about code with no arms*. `cxxbuiltin-sweep.py` is the
  instrument and it GATES. **A second hole was in the switch itself**:
  the new guards first read `|| defined(__GNUC__)`, true on the host
  whatever the flag says, so `PSTL_HAS_GNU_BUILTINS` exists —
  *a switch the thing it switches can ignore is not a switch*, caught
  by counting surviving builtins in `g++ -E` rather than trusting it.
  **`constexpr` went two ways on one rule**: APE's `HUGE_VAL` is
  `Inf(1)`, a CALL, so the portable arm is ill-formed NDR —
  `numeric_limits` DROPS the keyword (0 callers outside the file, so
  nothing cascades) and `addressof` KEEPS it (called from `constexpr`
  code throughout `functional/`). *Same rule, opposite answers,
  because the callers differ.*
  **All 50 public headers compile now on both arms** but `<compare>`
  and `<source_location>`, which `#error` because they are C++20 and
  `eccp` passes `--c++14`; `cxx-library-test.cpp` builds and runs clean.
  **The one thing NOT fixed is a `vector` CRASH**, and ***THE
  PREDICTION WAS REFUTED BY ITS OWN STATED CONDITION***: it was
  predicted to be error RECOVERY, the refutation written down was "a
  CRASH with 0 errors", and the next run was **34 ok, 0 error, 1
  CRASH**. *The seven headers that hit the identical error without
  crashing showed the error was not SUFFICIENT, and were read as
  showing recovery depth was the cause.*
  **`cxx-vecnarrow` then put it inside `vector/vector.h` itself** — no
  single include of that file crashes and no cumulative prefix of its
  56 does. ***And the shape of the question is the bigger finding***:
  the TU is `#include <vector>` plus an empty `main`, so **nothing
  instantiates `vector<T>`** and cpfe is dying in PARSING — which
  rules out deduction, instantiation, `--instantiate local` and the
  whole back end at once. ***AND `cxx-vecnarrow` WAS WRONG***: `cxx-vecsplit` refused
  because its SHORTEST prefix already crashed, and the guard that
  caught the contradiction convicted the earlier harness. Two faults,
  independent: **phase 2 tested `~ $k CRASH` and nothing else**, so an
  ERRORED prefix counted as clean though cpfe stops at the first error
  and never reaches the crash — *a negative result with two
  explanations* — and **it derived the include list with `#include` at
  column 0, where the file has 58 directives and not 56**, two being
  `#  include` inside an `#if`. Both fixed; the script gives NO VERDICT
  when it stops on an error.
  **`cxx-vecsplit`'s own fault was the same shape**: its cut list
  covered only `template<` boundaries, so its first rung was the whole
  include block in one step — *a ladder whose first rung fails has no
  rungs*. It spans the file now (`LINE DEPTH`, **137 validated of
  164**, 56 in the include block), generated and validated by g++, and
  **an ERROR rung STOPS the bisect** rather than counting as clean.
  *The generator's first attempt answered `0 candidates`, because the
  include guard is itself an open `#if` for the whole file.*
  ***AND IT IS ONE LINE: `vector.h:28`,
  `#include "../iterator/niter_base.h"`*** — seven cpfe runs over 137
  cut points, line 27 clean and line 28 CRASH. **But a boundary is
  not a reproducer**: `cxx-vecnarrow` phase 1 compiled that header
  ALONE and it was fine, so the crash is a COMBINATION and line 28 is
  only its last member. `cxx-vecsplit` phase C minimises it by greedy
  removal — **keeping any include whose removal makes the file merely
  ERROR**, since that says the prefix stopped compiling rather than
  stopped crashing — and prints the smallest reproducing file.
  Beside it, **`cxx-niterbase-probe.cpp` is twenty lines of pure
  C++14 with no library headers**, capturing the one unusual shape in
  that header: two overloads declared with a **trailing return type
  that calls the function being declared**, so the overload set the
  `decltype` resolves against includes it. g++ accepts it as written
  and instantiated. ***ANSWERED `ok`: THE GUESS IS REFUTED*** and the
  only unusual construct in that header is cleared — *one command
  where the alternative was a round of reasoning, and one in eight is
  the recorded tally for mechanisms guessed from code alone*. So the
  fault is the INTERACTION, and **phase D** now also replaces the
  culprit with each of ITS own includes, because `reverse_iterator.h`
  and `wrap_iter.h` are not among the thirteen and line 28 brings in
  three new things at once.
  ***AND PHASE C REBUILT THE FILE INSTEAD OF SHRINKING IT***, so "the
  includes ALONE answer ok" was honest and the method was wrong — *a
  minimiser must SHRINK the input, never reconstruct it*, since a
  reconstruction differs in every way you did not think to copy. It
  minimises in place now and re-establishes its baseline through its
  own builder first. **But the gap it left is the best lead yet**:
  nothing tests `PSTL_VECTOR_H`, lines 1-11 are a comment, no include
  is circular — and ***`g++ -E` over the two forms gives BYTE-IDENTICAL
  token streams, 6428 lines each***. So nothing about the C++ differs
  and what is left is the file NAMES and the SEARCH: a relative
  include that misses in the including file's directory and is then
  found through `-I`, against an absolute one found at once. *This
  port's whole crash history is `stat` in `host_envir.c`.* Phase C2
  asks that directly.
  ***AND IT IS SIX INCLUDES, AND THE GUARD IS LOAD-BEARING.***
  Phase C2 answers CRASH with the includes rewritten ABSOLUTE, so the
  spelling is innocent after all and the content is the cause; phase D
  answers `ok` for all five of `niter_base.h`'s own includes, so that
  file is not an envelope. **But removing `#ifndef PSTL_VECTOR_H` /
  `#define` / `#endif` turns CRASH into `ok`** — and nothing tests
  that name and no include is circular, so the guard changes what the
  PREPROCESSOR does and not what is compiled. The standard thing a
  preprocessor does with a wholly guarded file is the
  MULTIPLE-INCLUSION OPTIMISATION, bookkeeping over a file table —
  which is the shape of a fault at a small, input-stable address.
  **`cxx-guardgen` tests that with no C++ in it at all**: flat and
  chained generated headers, each with and WITHOUT the guard, since
  the no-guard arm is the control. *Its chain is capped at 150 because
  g++ refuses past 200 — a documented limit, so a 300-deep arm would
  have measured the limit and not the bug.*
  ***ALL FOUR ANSWER `ok`***, so a guard plus volume is ruled out on
  its own and the guard is necessary without being sufficient — *and
  the control arms passing is what makes that readable*. **The
  elimination is now: not the C++** (`g++ -E` byte-identical, 6428
  lines), **not the spelling** (C2 crashes absolute), **not an
  envelope** (D clears all five), **not the trailing-return shape**,
  **not volume**, **not a circular include**, **not the guard being
  read**. What is left is the guard AND the content together, at
  which point another guess is worth less than one stack —
  **`cxx-vecacid`**, which is possible now because the input is
  twelve lines and the crash has a REAL CODE ADDRESS, unlike the
  `pc=0x1` one `acid` was tried on and correctly gave nothing for.
  ***AND IT NAMES IT: `free_memory_region+0x21` under `fe_wrapup`,
  `mem_manage.c:1208`, which is `next_hdr = hdr->next` with
  `hdr == 0x3f4a1`.*** **So it is TEARDOWN and not parsing** — cpfe
  finishes the translation and dies freeing its memory regions, and
  *six rounds of narrowing had all been looking at the front end*.
  ***AND "THE MEMORY MANAGER IS `mmap`" WAS MINE AND IS WITHDRAWN —
  THE SAME ERROR AS THE SENTENCE IT CORRECTED, ONE FUNCTION LATER.***
  Last round these notes said `alloc_new_mem_block` "has no
  alternative path, every block being
  `mmap(NULL, n, RW, MAP_PRIVATE, fileno(tmpfile), off)`". That is
  true OF THAT FUNCTION and false of the manager, because
  `mem_manage.c:751` only CALLS it under
  `if(precompiled_header_processing_required)` — the `else` arm is
  `malloc_with_check`, and this port uses no PCH. **EDG's blocks are
  plain `malloc`.** *I read the function and not its caller*, having
  the round before read `open_mapped_input_file` and generalised it
  to the mechanism: the identical mistake in the identical paragraph,
  the clisp `~0UL` shape a third time. So `edgmmap-probe` measured
  something not on this path at all — its section 3 fix stands on its
  own merits and its section 2 result says nothing about this crash.
  **What the crash is reached through is libap's `malloc`/`realloc`**,
  which this release rewrote (`_malloc_growtop`, the aligned break).
  *The baked-type class is CLEARED here and was checked rather than
  assumed*: `mem_manage.c:4652` typedefs EDG's own `size_t` as
  `unsigned long long`, so the `malloc(size_t)`/`realloc(void*,size_t)`
  it declares for itself agree with libap's, and `adjusted_header_size`
  is baked `48ULL`, which is what kencc lays `a_mem_block_header` out
  as under both rules.
  **`edgmmap-probe.c` reproduces the CALL SEQUENCE**, its section 2
  being EDG's own teardown loop — unmap one, re-read the survivors —
  and **section 3 a bug read out of the source**: `if(off != 0) lseek`
  skips the seek for offset 0, where the fd's position is whatever
  stdio left it. *0 failures on glibc with `-Wall -Wextra`*, so a
  failure on the VM is attributable.
  ***AND IT REFUTES ITS OWN HYPOTHESIS: section 2 PASSES***, so a
  `munmap` releasing more than asked is dead as a reading — that is
  the one thing the probe existed for. **Section 3 FAILS and is
  fixed**: `if(off != 0) lseek(...)` assumed the fd was already at 0,
  which is true only of a freshly opened file, and EDG hands over
  `fileno(tmpfile)` after `fseek`/`fputc`/`fflush` — so a mapping at
  offset 0 saw none of the file. *Almost certainly not the crash*
  (EDG's scratch file is all zeros and the buffer was already
  zeroed) — a POSIX fix found while hunting something else.
  **It needed a marker of its own**: `_mmapmark` already existed, so a
  probe referencing only that links against a libap predating this fix
  and reports the OLD behaviour — *a version marker is only a marker
  for the fix it was added with*. `_mmapoffmark`, thirteenth use.
  **The addresses are the other keeper**: `DX` and `BP` in the
  faulting frame hold `0x3cdcd30` and `0x3c9f2a8`, so the heap is
  around `0x3c00000` and `hdr == 0x3f4a1` is three orders of magnitude
  below it — never a heap pointer at all, and below Plan 9 amd64's
  TEXT base as well. *An earlier line here put the heap at `0x400000`
  from `edgmmap-probe`'s own mappings, which is a different and much
  smaller process.* So what remains is exactly two places `hdr` can
  come from — `mem_region_table[0]` or a previous `hdr->next` —
  **different bugs that end at the same instruction**, which is why
  `cxx-vecacid` now WALKS the chain.
  ***AND THE FIRST WALK DID NOT RUN, WHICH IS THE LUCKY HALF***: acid
  answered `syntax error, near symbol '1'`, because inside `{ }` every
  statement needs a trailing `;`, the last one included. **The fault
  it hid is the one worth remembering** — `mem_region_table` is
  `a_mem_block_header_ptr *`, a POINTER to a `realloc`'d array
  (`:455`, grown at `:7030`), so entry 0 is `**table` and the walk
  asked for `*table`. *A dereference one level short does not fail, it
  answers*: it would have printed a plausible chain rooted at the table
  BUFFER's own address. Caught only by opening the declaration.
  **And `region_number=0x0` in `lstk()` is not evidence** — it is that
  frame's FIRST parameter, which this tree's own rule says is always
  garbage on amd64. It is 0 because `fe_wrapup.c:854` passes a literal
  0 and `acid` resolved the call site to `fe_wrapup+0x109`; *the source
  is what says so, not the debugger.*
  ***AND THEN THE WALK RAN AND ANSWERED ABOUT THE WRONG OBJECT.***
  **33 entries in perfect order** — `start` exactly `hdr+0x30`, each
  entry's `end` equal to the NEXT entry's `hdr`, `msize` 0 for a block
  carved by `trim_mem_block` and 0x10000 for its parent. **It is not
  the region chain**: `free_mem_block` pushes every visited block onto
  `reusable_blocks_list`, *overwriting `hdr->next`*, and the table head
  is cleared only AFTER the loop — so a post-mortem walk from
  `mem_region_table[0]` follows blocks already freed. ***The loop
  destroys its own evidence as it goes***, so NO post-mortem walk can
  name the bad entry however carefully written. *The third time in
  this hunt that an instrument answered confidently about something
  adjacent to the question.* **What it does establish**: 33 well-formed
  headers and a sane table say the heap is not generally scribbled,
  which corroborates `malloc-xcheck` from inside the real process. So
  `free_memory_region` now RECORDS five globals as it walks —
  `edg_dbg_cur`/`prev`/`prev2`/`n`/`rn`, five stores per block, no
  output — and `cxx-vecacid` reads them first. **`rn` is there because
  `lstk()` cannot say**, and `prev`'s own `next` is overwritten by
  then, so only its IDENTITY survives.
  **A prediction with its refutation, written before the run**: the
  three bad values across three builds (`0x3f4cd`, `0x3f4a9`,
  `0x3f4a1`) each shifted LEFT BY EIGHT land just above the live
  blocks, so the value may be a heap pointer **read one byte late**;
  refuted if `cur << 8` is nowhere near the heap or `prev` is far from
  it. *Guessed from arithmetic on the symptom, which is weaker than
  guessing from code.*
  ***AND THE RECORDER ANSWERED AND REFUTED IT ON ITS FIRST DATUM.***
  `rn=0`, **`n=13`**, `cur=0x0003f4a1`, `prev=0x03c9f2c8`,
  `prev2=0x03cdcd50` — twelve links read correctly through the SAME
  instruction before the thirteenth was not, where a load generated one
  byte high would have been wrong on the first. *And the refutation
  condition I wrote down is not the one that fired*, which is the part
  to notice: the stated condition was the weaker test. **Two things
  corroborated**: `prev->next` now reads `prev2` exactly as
  `free_mem_block`'s push order predicts, confirming the reusable-list
  reading from the other side, and `rn` is measured rather than taken
  from `lstk()`. **`prev` is a CARVED sub-block** — `msize` 0,
  `trimmed` 1, payload full to within eight bytes, header preceded by
  live-looking data (a pointer, `9`, a pointer, `0x4d1b`) — so
  `0x3f4a1` is **stale front-end data**, not a mangled pointer. That
  leaves two explanations, separated by what the field held at LINK
  time: a store that never happened makes the ring's read-back wrong
  too, a later overwrite leaves it right. `alloc_mem_block` now records
  every link **reading the field back** (recording the intent would
  answer neither) and `trim_mem_block` records each sub-block's parent,
  because a carved header sits exactly ONE BYTE PAST the parent's
  payload and a reused parent re-bumps from `start_of_block`.
  ***AND THE RINGS WRAPPED — 1647 LINKS AND 1094 CARVES INTO 256
  SLOTS.*** A sizing error of mine, and **the untruncated count is what
  made it legible**: a silent wrap would have read as "prev was never
  linked", a completely different finding with no way to tell it apart.
  4096 now. *The numbers beside it are the keeper*: the chain faults at
  entry 13 and pushes go at the HEAD, so entry 13 is the thirteenth
  most recent surviving link — `prev` should have been inside even a
  256-slot window, so the next run separates THREE things, the third
  being "absent from a ring that did not wrap", i.e. prev reached that
  chain by some route other than `alloc_mem_block`. It also dumps the
  last two dozen region-0 links in order, which reconstructs the top of
  the chain **from a record the teardown loop never touches**.
  ***AND THE BAD VALUE IS IDENTICAL IN EVERY RUN WHILE EVERY ADDRESS
  MOVES***: `0x0003f4a1` from four binaries whose `pc` differs
  (`0x9da331`/`0x9da39d`/`0x9da451`), whose heap sits elsewhere each
  time, and whose `prev` was `0x03c9f2c8` then `0x03ca16c8`. **A value
  stable across builds while the addresses around it are not is not an
  address** — it is computed from the input, which is fixed. 259233: a
  count, a length or an index. *That sharpens "stale front-end data"
  rather than contradicting it*, and is why the parent ring is worth
  having.
  ***AND THE RING ANSWERED: THE STORE WAS CORRECT, SO SOMETHING
  OVERWROTE IT.*** Slot 996 recorded
  `hdr=0x03cc32c8 next-read-back=0x03cd0cf0` — a valid heap pointer and
  exactly link 995's own `hdr`, the block it was pushed on top of. *The
  READ-BACK is what makes that a measurement rather than a restatement
  of intent.* **The carve ring named the parent and it is innocent by
  its own bookkeeping**: `avail == end == the sub-block's header
  address`, so the carve is intact and the bump stopped where it should.
  **And `alloc_in_region` explains the numbers rather than merely
  permitting them**: `true_size = size + 8`, the block is taken only
  when that fits, and `next_avail` then advances by `size` ALONE — so
  every block keeps eight bytes of slack, which is exactly why `prev`
  reads `avail = end - 8`, and the dedicated arm (`>= 2096`) slams
  `next_avail = after_end_of_block`, which is why the parent reads full.
  ***So a write AT `after_end_of_block` is past the object AND past
  EDG's own slack.***
  **Reading has gone as far as it can, so the question is WHEN**:
  `alloc_mem_block` now walks region 0 every sixteenth call and records
  the FIRST moment a link stops being a plausible heap pointer
  (`edg_dbg_bad_at`/`_trim`/`_pos`/`_hdr`/`_val`), and the script dumps
  the nine links and nine carves ending there. **`edg_dbg_checks` is
  load-bearing**: a walk that never ran and a chain that never went bad
  print the same `-1` without it.
  ***AND THE WINDOW IS SIXTEEN LINKS WIDE.*** `bad_at=1040`,
  `bad_pos=7`, `bad_hdr` == `prev`, after **65 clean walks** — and since
  the walk ran at every multiple of sixteen the last clean one was 1024,
  while `prev` was linked at 996. **So the write happened between link
  1024 and 1040**, and the value found is already final, so it was
  written once. *The rings show one shape in that window*: links
  1033-1040 are eight BRAND-NEW REGIONS, 329 to 336, one per link, each
  `next = 0`, and the carves beside them are a CHAIN — each new region's
  block is the carved remainder of the previous one, so eight
  consecutive regions come out of one 64KB block. **None of those
  addresses is `prev`**, so the write is not one of those headers being
  placed. The `& 15` is gone (one interval, not sixteen) and
  `edg_dbg_bad_site` now says which of five sites saw it first —
  **site 4, `free_fe_huge`, is the one real suspect reading named**,
  being the only code besides `alloc_mem_block`/`free_mem_block` that
  writes a region LINK. **Site 5 is ARMED at link 1000** rather than
  always on, so the per-allocation resolution is spent inside the
  measured window: *an instrument aimed by a previous measurement
  rather than by a guess.* **And the block had to MOVE in the file** —
  two of its five sites are defined above where it was written, so they
  referenced an undeclared `edg_dbg_check`, which in C89 is an implicit
  `int` return: this tree's own undeclared-function trap, inside an
  instrument written to hunt a memory bug. *Caught by reading the file
  order, not by a build.*
  ***AND IT IS SITE 3, AND THE ARITHMETIC LANDS ON ONE OBJECT.***
  `bad_at=1026`, `bad_pos=1`, site 3 (entry to `trim_mem_block`), 3132
  clean walks. Link 1023 pushed `0x03d00d80` with `next` = `prev`, links
  1024/1025 created regions 327/328 and checked clean at entry AND exit,
  then link 1026's trim fired. ***AND `alloc_in_region` WAS NEVER
  CALLED: 0 of 0*** — it is COMDAT and **41 TUs define their own copy**,
  so instrumenting `mem_manage.c`'s measures the one nobody calls.
  *A COMDAT function instrumented in one TU is not the function the
  other forty call*, which is the instrument rule to keep.
  **The arithmetic is the finding**: the dedicated arm advances
  `next_avail` by `size` ALONE and `trim_mem_block` cuts there, so a
  dedicated block's payload is EXACTLY its object with **no slack** —
  the `+8` sized the REQUEST and the surplus went into the carved
  remainder. The parent is `start=0x03cc0d30 end=0x03cc32f8` = `0x25c8`
  = **9672 bytes = 1209 eight-byte words**, and the carved header begins
  at the object's last byte plus one. ***So `prev->next` is the word at
  INDEX 1209 of a 1209-word object*** — a plain off-by-one — and the
  `0x4d1b` at `prev-8` is the object's own last word. *An earlier note
  called that padding and was wrong.*
  **`EDG_DBG_CARVE_PAD` is the experiment**: move the carved header up
  64 bytes and leave the gap owned by nobody. *Prediction*: cpfe
  completes. *Refuted by*: the same fault at the same place, which would
  say the write aims at the carved header rather than running past the
  object. **An experiment and not a fix** — padding every carve changes
  EDG's layout everywhere, which can move a bug rather than remove one.
  ***AND THE PAD EXPERIMENT'S PREDICTION HELD: NO CRASH.*** With the
  carved header moved 64 bytes out of the way cpfe COMPLETES the
  twelve-line reproducer, so the write is a small overrun past a
  parent's object and the carved `next` had been one word past it.
  ***But "no crash" is the weakest form of that result*** — a layout
  change that moves everything can hide a bug as easily as dodge one,
  which is this tree's own rule about reaching new code read backwards.
  **So the pad carries a CANARY now**: `0xA5` at carve time, and a walk
  of the trim ring at the first `free_memory_region` reporting every
  pad no longer `0xA5`, with the parent's OBJECT SIZE and the bytes
  found. *An absence of crashes says only that nothing landed on a
  chain link; a dirtied canary says the write happened.* cpfe has no
  diagnostic channel that reaches a finished run, so the report is
  formatted by hand to fd 2 (`-c -C` and no `-T`, so no signature to
  disagree with the `write` declaration), **and the block was extracted
  and compiled alone with `gcc -std=c89 -Wall -Wextra` first**.
  **The next discriminator, stated before the run**: a FEW dirty pads
  means a specific EDG object and `objsize` names it; MANY means the
  overrun is systematic, which stops being an upstream off-by-one and
  starts pointing at a shared idiom or the compiler; **`dirty=0` with a
  nonzero carve count REFUTES the overrun reading** and says the pad
  merely moved the layout.
  ***AND THE CANARY FIRED: ONE PAD IN 1120, EIGHT BYTES, THE SAME
  VALUE.*** `dirty=1` of `carves=0x460`, `off 0`, bytes
  `a1 f4 03 00 00 00 00 00` — little-endian `0x0003f4a1`, the exact
  value that had been landing on `prev->next` — with every later byte
  still `0xA5`, and `chain-bad-at = -1`. **So the overrun is confirmed
  POSITIVELY and not by an absence**, and `dirty=1` settles the
  discriminator: **NOT systematic**, one object.
  **`objsize` is not the object's size, which corrects the last
  round**: it is `alloc_addr - start_of_block`, how FULL the block was
  when trimmed (0x25c8 unpadded, 0x7590 here — different blocks, not
  one object changing size). The report prints **`blockreq`** now, the
  block's own `min_size`: the dedicated arm asks `size + 8` and bumps
  by `size`, so `blockreq == objsize + 8` means ONE allocation of
  `objsize` bytes, which is the number to match against EDG's source.
  **The leading reading**: `alloc_in_region` reserves exactly one word
  per allocation and never hands it out, and `trim_mem_block` cuts at
  `next_avail`, REMOVING that reservation for the last allocation in a
  trimmed block — upstream's slack absorbs a one-word write everywhere
  except at a carve boundary. *And the count keeps it honest*: if
  every allocation wrote its reserved word, 1120 carves would give many
  dirty pads, and one does — so one EDG structure writes a terminator
  past its end and the `+8` is otherwise unused.
  ***AND `blockreq` SAYS THE BLOCK WAS NOT ONE OBJECT***: `0x150`
  (336) against `objsize` `0x7590` (30096), where a single dedicated
  allocation would give `objsize + 8`. 336 is the `true_size` that
  first overflowed the PREVIOUS block; this one then grew to 30096 by
  many small bumps and the overrun belongs to the LAST of them. **So
  neither column names the object** — that needs the last
  `alloc_in_region` call's size, and it is COMDAT with 41 copies.
  ***AND THE RING WRAPPED, SO `dirty=0` MEANT NOTHING***:
  `carves=0x1051 checked=0x1000` on the bigger input — 4177 into 4096,
  the 81 oldest never looked at. *A count that can only report what
  the ring still holds cannot fail for anything older.* A slot is
  checked when EVICTED now, and the first dirty pad anywhere is kept
  in full.
  ***AND THREE C++ LIBRARY ERRORS NO HEADER CHECK COULD REACH.***
  `cxx-library-test.cpp` named them: `split_buffer.h`'s nested
  `M_destroy_buffer` calls `M_clear`, `M_M_alloc` (the prefix applied
  TWICE) and `M_end_cap` where the members are `clear`, `M_alloc` and
  `end_cap` — upstream's `__clear`/`__alloc`/`__end_cap` put through
  the rename with the wrong prefix. **Nothing could see them until
  something INSTANTIATED that class**: the uses are on a dependent
  type, so cpfe AND g++ both defer the lookup. `cxx-bisect` compiles
  headers alone and `--headers`/`--run` never touch that nested class.
  ***A HEADER THAT COMPILES IS NOT A TEMPLATE THAT INSTANTIATES.***
  **`cxxlib-host.sh --instantiate`** is the instrument — an explicit
  instantiation DEFINITION reaches member functions and member classes
  — five specialisations, 0 failures, **reports rather than gates**.
  **Its control searches git HISTORY rather than `HEAD`**, since the
  names are fixed and `HEAD` would stage the fix; ***and its first
  version fired for the WRONG REASON***, naming the staged source by a
  label that did not match the loop's, so `No such file or directory`
  read as "the control fired". It demands `M_M_alloc` in the
  diagnostic now — *caught by reading the output, not the status.*
  ***AND ITS CONTROL DOES NOT FIRE ANY MORE***: the staged pre-fix
  `split_buffer.h` instantiates cleanly, so the mode is not asking
  what it claims and **its clean `0 of 5` says nothing**. *Established
  as pre-existing by stashing an unrelated diff and re-running*, which
  is the cheapest way to tell "my change did this" from "this was
  already so"; in 0.6's inventory.
  ***AND THE CRASH IS BACK ON THE BIGGER INPUT AT A DIFFERENT pc, AND
  IT IS NOT THE MEMORY MANAGER AT ALL.*** `evicted=0x42` plus 4096 live
  is `carves=0x1042` exactly, so **the pad scan is complete and
  `dirty=0` is a real zero** -- the carve overrun did not happen on
  this input, and *a count that can only report what a ring still
  holds was the whole reason the previous `0` meant nothing*. The
  stack names `get_token_from_reusable_cache_stack+0x241`, which is
  `token->base.extra_info_kind`, the FIRST dereference of `token`,
  with `CX = 0x3f4b1` and the fault at CX+0x1c; **Plan 9 amd64's text
  base is 0x200000**, so that was never an address. `0x3f4a1`,
  `0x3f4a9`, `0x3f4b1`, `0x3f4cd` are ONE FAMILY eight apart and the
  first is what had landed on a region link -- *one producer of bogus
  small values in two places*, which is what "stale front-end data"
  meant. The chain back is short and fully read: `object` is at
  OFFSET 0 of the control block so `ptr()` returns it unchanged,
  `Shared_obj` is one 8-byte pointer, and `Dyn_array::operator[]` is
  `return elems + i` with **no bounds check at all** -- so the array
  element holds the bad value, by an out-of-range index or a corrupt
  store, **different bugs with one symptom**. `edg_tok_note` records
  five fields and a 64-deep ring before the dereference; `endcache`
  is among them because the loop's sentinel is built from a different
  cache than the one indexed, and if they ever differ the walk cannot
  stop. **Two plausible sentences cost one compile each and both said
  no**: the `memcpy(..., 12ULL)` is EDG's own `__SO__` form, the
  padding-excluding object representation, and the bit-field-then-
  struct layout of `a_token_cache` agrees (host `6c -J -p -a`: 32,
  128, 120, 16) while corpus member access is SYMBOLIC, so layout
  only bites where a size is baked.
  ***AND IT IS FOUND, AND IT IS THE `ino_t`/`dev_t` WIDENING A SECOND
  TIME.*** The tagged allocation record named `lexical.c`'s
  `alloc_include_file_history`: **the corpus bakes `alloc_fe(32)` and
  kencc lays `an_include_file_history` out at 48**, because its
  `a_unique_file_id` is `{dev_t; ino_t}` and this release widened both
  to `unsigned long long` — *the same change that took `struct stat`
  from 88 to 104*. The typedefs were widened in EDG's five files and
  **the baked allocation sizes were not, because nothing looks at
  them**. Every observation falls out: the stable `9` is the bit-field
  word and `0x4d1b`/`0x3f4b1` are the two halves of a FILE ID, which is
  why they were identical across builds and across a twelve-line input
  and a 2000-line one while every address moved — *a value stable while
  addresses move is not an address*; exactly one word lands past the
  block, the other 8 being inside EDG's own slack; and the victim is
  whatever was allocated next, a carved header's `next` then and a
  token array's `elems[0]` now. **One write, two victims, one bug from
  the beginning.** Fixed as `sizeof(struct ...)` rather than `48`, on a
  corpus restored to a pristine base so that `EDG_DBG_CARVE_PAD` — a
  64-byte layout experiment — is not in what gets tested.
  **`edgsize-sweep.py` is the general form and GATES**: 209 baked
  `alloc_fe` sites agree, 0 short, 5 larger (arrays, reported not
  counted), 52 unknown. *`X_ptr` is EDG's own typedef for `X *` and the
  mangled length prefix must be RECOMPUTED* — without that the one real
  finding sat inside the 52 unknowns. Its root guard fired on its own
  first run, the fifth time in this tree.
  ***AND THE CRASH IS GONE: `cxx-vecacid cxx-library-test.cpp` ANSWERS
  NO CRASH.*** cpfe completes, and `cc -c` reaches cpfe's OUTPUT for
  the first time — where it answers `Syntax error in #line`, once per
  header switch. **It is a GNU linemarker**: `c_gen_be.c:782` builds
  the directive from `"#line "`, sets `buf[1]` to a SPACE for a
  gcc-or-clang target so it becomes `# N`, and appends gcc's
  system-header flag after the name, and kencc's cpp rejected any token
  after the name. The flags (1 enter, 2 return, 3 system header, 4
  `extern "C"`) are **skipped rather than acted on**, which is what a
  compiler that is not gcc should do. **`cpp-linemarker.sh` is the
  instrument**: 8 forms that must be accepted, **4 that must still be
  refused** (a one-line "accept anything after the number" passes the
  first section and is wrong), and a third section asserting the
  position is still RECORDED — 0 failures, and its control removes the
  skip loop and fires on exactly the 6 flagged cases. ***It is NOT a
  `cpp-xcheck.sh` case file, and that was tried first***: that harness
  diffs against `gcc -E -P`, and `-P` is the flag that SUPPRESSES line
  markers while kencc's cpp writes its own, so such a case file differs
  by construction in every line — *a comparison whose two sides are
  asked different questions cannot be read*, and the tell was a diff
  that was 100% noise rather than one line of signal. No regression:
  `hideset-cases` and `ppnum-cases` still PASS and `--regress` over 400
  real libap files reports `same` for every one.
  ***AND PAST `#line` THE NEXT ONE IS AN EMPTY STRUCT, FROM THE SAME
  CLASS AS THE LINEMARKERS.*** `6c` reaches the generated C and stops at
  `syntax error, last name: _Z24mainEUliE_`, `main`'s `(int)` lambda —
  and the host `6c` reproduces it in one line, message and identifier
  verbatim: `struct X { };` fails, `struct X { char __dummy; };` passes.
  EDG writes an empty struct for any class of size <= 1 (every
  captureless lambda's closure type, every empty C++ class), and **it
  is a target SETTING** — `use_empty_struct_in_generated_c`, whose
  other arm writes `char __dummy;`, which is what this corpus's own
  structs contain on nearly every page. ***And the target description
  is not what runs***: `kencc_targ.h` already said
  `GCC_IS_GENERATED_CODE_TARGET 0` while the baked `src/target.c` says
  **1**, which is exactly where the linemarker flags came from.
  **`edgtarg-sweep.py` GATES** on the two files disagreeing: 5 agree, 3
  disagree (all KNOWN, each with a reason not taken this round), 10 not
  comparable, 18 absent. ***Its first version reported two ABI
  disagreements that do not exist*** — `TARG_ALIGNOF_POINTER` and
  `TARG_ALIGNOF_LONG_DOUBLE`, each the regex taking the FIRST of eight
  assignments, since those are set once per DATA MODEL in arms chosen
  at run time. *A name assigned more than once is NOT COMPARABLE and
  never counted; the finding it refuses to make is the one that would
  have been believed.*
  ***AND PAST THE COMPILER THE LINK WANTS MANGLED C NAMES***:
  `main: undefined: _Z6wcslenPKw` and `_Z8iswalphaj`, because
  **`<wchar.h>` and `<wctype.h>` have NO `extern "C"` guard at all**
  while `<stdio.h>`, `<string.h>` and `<ctype.h>` do. *A header
  without the guard is a link error in C++ and nothing else*: it
  compiles, it preprocesses, every C program is unaffected.
  **Measured on the host by an A/B over a staged copy** -- without the
  guards g++ asks for `_Z6wcslenPKw`/`_Z7imaxabsx`, with them `wcslen`/
  `imaxabs`, and the first is the VM's error to the digit; the host is
  sound here because the question is a NAME. Guarded: `wchar.h`,
  `wctype.h`, `inttypes.h`. ***`stddef.h` was guarded too and should
  not have been*** -- its one declaration is inside
  `#ifndef __cplusplus`, so the guard put `extern "C" {` in a
  conditional arm whose `}` was outside it, **an unbalanced brace in
  the arm nobody compiles**. **`apexternc-sweep.py` GATES**: 31 of 165
  headers declare functions with no guard, the gate is the set the C++
  library includes (0 now) and the other 30 are REPORTED, since
  *a sweep that gates on a decision nobody has taken gets switched
  off*. ***Its first run reported `stddef.h`***, the one header just
  decided about, because the not-C++ pattern was anchored at `^ndef`
  and the keyword is `ifndef`.
  **The host build is NOT the tool here and nearly became one** —
  `edgbaked-xcheck`'s verdict is sound-for-compile-time,
  VOID-at-run-time, and a crash is a run-time question.
  ***AND THE ALLOCATOR IS CLEARED, WITHOUT A VM ROUND***:
  `malloc-xcheck.{c,sh}` compiles the REAL
  `lib/ap/malloc/{malloc,free,realloc,aligned_alloc,mallocwatch}.c`
  with gcc against a fake break and replays EDG's pattern — **418
  checks, 0 failures.** See the Host cross-checks paragraph for its
  limits; ***its control found TWO of its own checks that could not
  fail***, neither visible in a green run.
  ***`std::variant` IS A NAME AND NOT AN IMPLEMENTATION*** — an empty
  class body, the only one of 53 in the library that is a public
  header's own principal type. What also does not go away is the
  exception-free convention, `vector::push_back` returning
  `expected<void, ...>`, so it is not a drop-in `std`.
  `docs/notes/cxx-library.md` has all sixteen and the instrument.
  ***AND THE NEXT QUESTION IS REAL APPLICATIONS, WHICH IS A DIFFERENT
  QUESTION FROM A LIBRARY THAT COMPILES.***
  `hostkencc/cxxapp-host.sh` compiles a package in
  `sys/src/external/c++` against the library on the host and **reports
  rather than gates** (these are ports in progress; a gate would fail
  every run and get switched off). **unrar: 42 of 44 objects.** Four
  harness faults each gave a result-shaped non-result first — the four
  cpfe predefines missing (85/85 fail on `__EDG_SIZE_TYPE__`), an
  include scan that globbed `.cpp/.h/.cc` while **every unrar header
  is `.hpp`**, compiling `*.cpp` when unrar `#include`s several INTO
  others (38 failures, all `wchar does not name a type` at line 1),
  and an `OBJECTS` parse that took only the first physical line, 9 of
  44, reported as a tidy "9 failed". Missing headers are STUBBED and
  the stub is ANNOUNCED, since the first absent header otherwise stops
  every file and says nothing about what else is missing.
  ***AND THE GAP IT NAMED WAS NOT THE BUG IT FOUND.***
  `std::to_wstring` was ten unrar sites and six wrappers over the
  generic `to_string2<t_string>` already in the tree — but **nothing
  had ever included that file**, so compiling it found `convert.h`
  using `uint32_t` with nothing declaring it, and *running* it found
  **six sites in `basic_string` and its storage passing an ELEMENT
  count where `memcpy`/`memmove`/`memset` want BYTES**.
  `wstring(L" -md=") + to_wstring(3)` answered `" -\0\0\0" "3"`: five
  elements asked for, five bytes copied. ***EVERY ONE IS CORRECT FOR
  `char`***, so the whole library, `cxx-library-test` and
  `--instantiate` were green over it — *a class of bug unreachable
  through the only character type anybody tests.* The `memset` one is
  a TYPE bug and not an arithmetic one (`replace(1,2,3,L'Q')` gave
  `0x00515151`; `traits_type::assign` is the per-element fill).
  **`cxx-wstring-test.cpp` has three arms**: subject 0, **reference 0
  under `-DREFERENCE`, which is libstdc++ answering the same questions
  for one flag**, and the pre-fix headers out of git **21**. *Its
  sizing rule is the keeper*: the SSO buffer is 23 BYTES, so 23 `char`
  and **5** `wchar_t`, and a case sized to look reasonable for `char`
  never reallocates — the first `append` case passed against the
  broken library while `+=` on the same data failed. **And its header
  first counted EIGHT bugs**: two are in the `sizeof(value_type) == 1`
  specialisation, where a scaled index and an unscaled width are both
  right. *A fact about the code read as a conclusion about it, with
  the specialisation condition one line above the class.*
  **`to_wstring` has SIX overloads and no float, deliberately**: the
  generic converter works but answers `"100"` where `%f` gives
  `"100.000000"`, and a different string from the one the standard
  promises is worse than a compile error.
  ***AND THE NEXT ONE WAS `<stdexcept>`, WHERE TWO FAULTS SAT IN ONE
  PLACE AND THE FIRST HID THE SECOND.*** **EDG ships `<stdexcept>`
  EMPTY** — `namespace std { }`, the runtime having only `exception`,
  `bad_alloc` and `type_info` — so unrar's `os.hpp:16`, literally
  `#include <stdexcept> // For std::length_error.`, declared NOTHING
  and compiled anyway because `<vector>` drags the header in by
  another route. *A header that answers an include and declares
  nothing is the stub-that-says-nothing family, one layer up from a
  function, and what kept it invisible is that the name arrived by
  accident.* Underneath, portable_stl's four were
  `template<class = void> class length_error`, so
  `catch (std::length_error &)` is *invalid use of template-name
  without an argument list* (g++ offers C++17 CTAD, which is the wrong
  lead). **Upstream's reason is good and is KEPT** — a template member
  `what()` needs no `.cpp` and no COMDAT, which is what makes the
  library header-only — so the fix is a RENAME AND AN ALIAS,
  `using length_error = length_error_impl<>`, and not a real class,
  which would be a LINK-MODEL change. **Six of the nine did not exist
  in any form.** `cxx-stdexcept-test.cpp`: subject 0, reference 0,
  and **its control is a COMPILE FAILURE** (42 errors), so a run that
  prints nothing is the expected result. ***Its section 2 is the half
  that constrains the design***: one template plus nine aliases gives
  nine SIBLINGS, passes every line of section 1 and fails every line
  of section 2, because `catch (std::logic_error &)` must catch a
  thrown `length_error`. **unrar is 43 of 44.**
  ***AND THE FOURTH WAS THE ITERATOR-PAIR OVERLOADS, WHOSE LOUD HALF
  WAS THE LUCKY ONE.*** They `to_address`ed the first element and
  copied a BLOCK, so they rejected an iterator whose `value_type`
  merely CONVERTS (unrar's `unsigned char *`, and the diagnostic then
  named the wrong constructor) and ***were SILENTLY WRONG for a
  non-contiguous one*** — `to_address` on a `list` iterator answers an
  address inside one node, measured at **66 bytes of the wrong memory
  at the right length**. A per-element loop now, with the reserve
  TAG-DISPATCHED on `has_forward_iterator_category`, *because a
  single-pass iterator cannot be measured and then read* — which is
  the whole design constraint and why `cxx-striter-test.cpp` carries a
  hand-written input iterator with no `operator->`. **Its control had
  to be SPLIT**: the whole file does not compile against the pre-fix
  headers (19 errors), so `-DCONTROL_SECTION2_ONLY` drops the two
  sections needing the fix and the remaining one reports 3 failures
  with the garbage printed — *a control that can only say "it did not
  build" cannot tell this bug's silent half from its loud one.*
  ***unrar IS 49 OF 49 NOW***, four rounds and four library gaps
  (`to_wstring`, `<stdexcept>`, the iterator pair, `<deque>`), **and
  two of the four were silent, which a compile-only harness cannot
  see**: it named the loud half and the tests found the rest. `<deque>`
  is fixed in UNRAR rather than the library, the include being unused
  there — shipping one that declares nothing is what EDG's empty
  `<stdexcept>` already did to this port.
  ***AND THE TOTAL WAS 44 BECAUSE OF THE HARNESS, THE FIFTH FAULT OF
  THAT FAMILY***: it read `OBJECTS=` while the link rule is
  `unrar: $(OBJECTS) $(UNRAR_OBJ)`, so five files had never been
  compiled, and `-DUNRAR` had never been passed either, arriving as
  `-D$(WHAT)` in the compile rule rather than through `DEFINES=`. All
  five compile and the define changes nothing — *but a clean 44 was
  being read as "the package builds", and it was not the package.* **A
  variable named `OBJECTS` in a makefile with a second object variable
  is a trap the name itself sets**; the only place that cannot lie is
  the rule that builds the program, and `OBJECTS` alone is the
  FALLBACK, announced when taken.
  **`sys/src/ape/c++` EXISTS NOW** — apps and libraries needing a C++
  compiler, last in the top-level `DIRS` so the dependency on
  `lib/edg` + `cmd/edg` is said once rather than hidden in the ORDER
  of `cmd/mkfile`'s app list, with its own `DIRS` **empty** (a port
  built only by hand has not been measured in that position).
  ***AND THERE IS NO `libc++`, MEASURED RATHER THAN ASSUMED***: all 49
  unrar objects built on the host, `nm -u` minus their own definitions
  gives **16 mangled externals**, every one `libedg.a`'s but three
  `__cxxabiv1` RTTI vtables, which are gcc's ABI and not cpfe's — and
  `sys/include/ape/c++` is header-only by construction. *A `libc++`
  will be wanted when the LIBRARY grows a `.cpp`, not because an
  application asked.* Of the 109 plain-C externals,
  `apfunc-sweep.py`'s three non-`defined` answers are all it being
  right about a FUNCTION and wrong about availability — `lchown` is
  `#define lchown chown` and `towlower`/`towupper` are `#define`d over
  their own declarations in `<wctype.h>`: **a fourth state the sweep's
  three cannot express**, and a false alarm in the one state that is
  supposed to be alarming.
  **`sys/src/ape/c++/unrar/mkfile` builds it with `eccp -fexceptions`,
  and THAT is what it is waiting on rather than a compile**: unrar
  throws `std::bad_alloc` in three files and catches it and
  `std::length_error` in `rar.cpp` — those catches ARE the
  out-of-memory path — while `eccp` passes `--no_exceptions` by
  default because EDG itself is built that way, so **EDG's
  setjmp-based EH has never been run here**. `cxx-stdexcept-test.cpp`
  answers it in isolation and its section 2 is exactly the
  catch-by-base unrar needs; *written a round earlier for another
  reason*. RTTI stays off. **`RAR_SMP` is left out as a CHOICE** (one
  thing at a time; 49 of 49 compile either way), so the harness and
  the mkfile pass different DEFINES on purpose while their FILE lists
  are gated to agree.
  ***AND `eccp -c` COULD NOT BE USED IN A PATTERN RULE AT ALL***: it
  named the object after the generated C (`foo.eccp.o`) and wrote both
  that C and the object BESIDE THE SOURCE, i.e. into
  `sys/src/external`, with `-o` accepted and ignored under `-c`. gcc's
  rule now — object into the CURRENT directory from the source's
  basename, `-c -o` exact, several inputs refused. *Invisible to
  `eccp -o prog x.cpp`, which computes the object names it then links
  itself*, which is why it survived until something wanted an mkfile.
  ***AND THE SUFFIX IS `$O` NOW, NOT `.o`.*** `eccp` ran `cc` rather
  than `pcc` PRECISELY to get `.o` on every architecture
  (`pcc.c:75` picks the extension from the name it is invoked under),
  because that saved carrying a suffix table — **and `.o` is the same
  name on every architecture**, so a cross build and a native one
  cannot share a source directory, which is the one thing `%.$O`
  exists to make possible. *Nothing in the resulting message is about
  architectures*, the `bash/mkfile` `LD` family again. The `-o` change
  above pays for it: the extension is the script's choice now, so
  `pcc`, and `$O` is read from `/$objtype/mkfile`'s own `O=` line
  rather than transcribed — **derive from the authority**, as
  `cxxapp-host.sh` takes its object list from the link rule.
  ***AND THE FIRST `mk install` STOPPED ON `va_copy`***, `strfn.cpp:538`,
  `identifier "va_copy" is undefined` — while `va_list` one line above
  it, and `va_start`/`va_arg`/`va_end` elsewhere in the file, are fine.
  So a `<stdarg.h>` WAS read and the one read lacks only `va_copy`,
  and **every reading of the tree says that cannot happen**
  (`stdarg_arch.h` defines it, both wrappers chain to it,
  `mount-include` binds them, nothing else defines `__STDARG`). Not
  guessed: `cxx-stdarg-probe.cpp` asks, and **it answered** —
  `__STDARG` is NOT defined, so neither APExp's `stdarg_arch.h` nor
  stock 9front's (same guard, which is how it once DISABLED APExp's)
  was read, while `va_list` is a type **cpfe enters itself**
  (`symbol_tbl.c:33309`) and `va_start`/`va_arg`/`va_end` are its
  builtins. *Four of the five names work with no header at all*, which
  is why only the fifth failed.
  ***AND THE NEXT RUN FOUND THE MECHANISM, AND THE LINE THAT NAMED IT
  WAS `va_start IS A MACRO`.*** With no header read, a macro can only
  be cpfe's — and a BUILTIN is not a macro, which is what an `#ifdef`
  separates. `preproc.c:15496` intercepts `#include <stdarg.h>` and
  sets **`actual_include_was_suppressed`**, so no file is opened and
  the search never happens; `proc_stdarg_include` enters the first
  three unconditionally and `va_copy` only `if (va_copy_macro_allowed)`
  — set in a C-mode path and for `microsoft_version >= 1900`, **never
  in C++, and no option for it**. *So the search order, the binds, the
  wrapper and the header were all innocent*: every reading that said
  "this cannot happen" was right about the tree, and the question was
  never about the tree.
  ***AND THE FINDING IS NOT `va_copy`, IT IS `sizeof(va_list)` = 24.***
  With the builtin in force `sys_predef.c:312656` does
  `#define va_list __gnuc_va_list`, so cpfe's own 24-byte `va_list` is
  what the generated C carries while APExp's is `char *`, which is 8.
  The CALLER's side of a vararg call is the target's convention and is
  fine (every `printf` works); the CALLEE's is `va_list`, and it bites
  only in a `...` function **defined** in C++ — which nothing built
  through `eccp` had ever run. **Every line of the prediction held**:
  `__STDARG` and `_APEXP_STDARG_H_` both defined, five macros,
  `sizeof` 8, section 4 right — and *section 1's verdict text was then
  wrong*, having hung a conclusion on `_APEXP_STDARG_H_` ALONE
  ("so the wrapper ran and `<stdarg_arch.h>` did not") on the silent
  assumption that the two guards were mutually exclusive. The healthy
  state has both. **A conclusion attached to one of two conditions is
  wrong in every case the other one changes**; the verdict reads the
  pair now. Fixed with **`--no_stdarg_builtin`**
  (`cmd_line.c:9769`; `add_option_description`'s 4th argument is the
  value, as the `exceptions`/`no_exceptions` and `export`/`no_export`
  pairs both show), so cpfe opens the real header and cpfe and `pcc`
  agree **because they read the same file**. ***Patching
  `va_copy_macro_allowed` in the corpus was the obvious fix and would
  have cleared the message while leaving the ABI split standing*** — a
  build that compiles, links, runs and is wrong only in a vararg
  function nobody had written yet. *The one-line fix for a diagnostic
  is not always the fix for the bug the diagnostic found.* The probe
  has a **section 4** that defines and calls vararg functions so this
  is measured rather than argued, and the prediction is written down:
  `__STDARG` defined, all five macros, `sizeof` **8**, section 4
  unchanged. **Two instrument faults in the same run**: `eccp` had no
  `-H` at all, its own comment claiming the `--*` case passed it
  through — *a claim in a comment about which arm handles something is
  a claim like any other* — and **`pcc` will not compile a `.cpp`**,
  answering `no files to compile or load`, so the C half needs a `.c`
  copy first.
  ***AND THE RUN THAT ANSWERED IT WAS INVALID AS A DUMP, WHICH IS THE
  INSTRUMENT HALF***: **`eccp -F` is NOT a preprocess** — it is cpfe
  doing a FULL TRANSLATION that stops before `cc` — and **`eccp` had
  no `-E` at all**, so a probe written to be read after the
  preprocessor was compiled instead and reported its own syntax. `-E`
  runs cpfe's `--preprocess` now, to STDOUT and deliberately not to
  `-o`, since a redirection inside the driver creates the target
  whatever the command does. *And the dump lost its second question to
  a parse CASCADE*, so the probe is a RUNNABLE PROGRAM now: every
  question an `#ifdef` printing its own line, all reached in one run.
  ***AND IT IS `cxxapp-host.sh`'s OWN STATED LIMIT BITING***: it
  compiles against the HOST's C headers, glibc's `<stdarg.h>` has
  `va_copy`, so all 49 files compile clean there and always will. *A
  harness that compiles a package against a different C library has
  measured the C++ and nothing else* — written down a round before it
  cost anything, which is why this was one line to recognise rather
  than a round to find.
  ***AND PAST `va_copy` THE NEXT STOP WAS `getpass`, WHICH libap HAS
  HAD ALL ALONG.*** `lib/ap/plan9/getpass.c` is a real implementation
  (opens `/dev/cons`, saves and restores the raw state, handles kill
  and backspace) **declared only in `<libv.h>`** — the Plan 9 / V10
  header no portable program includes, while SVID, BSD and glibc all
  put it in `<unistd.h>`. ***`apfunc-sweep.py` ANSWERS `defined` AND
  NAMES THE FILE***, which is the all-clear: *a capability can be
  present, implemented and declared and still be unreachable*, a FIFTH
  state those three cannot express. (A sixth turned up beside it:
  `signal` reads `declared` because `signal.c:61` is
  `(*signal(int, void(*)(int)))(int)` — **a function returning a
  function pointer has its name inside the declarator, not at the
  start of it**.) The signature is **`const char *`**, checked rather
  than chosen: the one call passes a string LITERAL, and every gnulib
  `unistd.in.h` in `external/` already declares the `const` form, so
  `char *` would have disagreed with bison's and diffutils' own
  prototypes. All three sites moved together, since a C++ TU including
  both headers would otherwise see two overloads of an `extern "C"`
  function.
  **`cxxapp-host.sh --cnames` is the general form and REPORTS**: build
  the objects for real, `nm -u` minus their own definitions, and for
  each plain-C name ask WHICH APE header declares it — `NONE`,
  `ELSEWHERE` (`getpass`'s state), or silent. unrar is **95 names, 0
  and 0**, so the C-library side is predicted complete; *one
  measurement in place of one VM round per missing name*.
  ***ITS FIRST RUN HAD TWO FAULTS AND BOTH REPORTED THE RIGHT ANSWER
  AS A FINDING*** — `POSIXH` written across lines, so its separators
  are NEWLINES and a space-delimited match never fired, and glibc's
  LFS aliases (`lseek64`, `stat64`) read as `NONE` though APExp's
  `off_t` is already 64-bit. **Nine missing names and eleven
  unreachable ones, every one the instrument's**, and *a clean first
  run would have been believed on sight*. Control is EXTERNAL (the
  finding is fixed, so `HEAD` cannot show it): staging the pre-fix
  `unistd.h` answers `ELSEWHERE getpass -> libv.h`, run and recorded.
  ***AND PAST `getpass` IT IS `lstat`, WHICH DROPPED A `const` ITS
  FIVE NEIGHBOURS HAVE.*** `<sys/stat.h>` said
  `lstat(char *, struct stat *)` while `stat`, `chmod`, `mkdir`,
  `unlink` and `access` all say `const char *`, which is POSIX for all
  six; unrar's `find.cpp:122` passes `c_str()`. **A C++ error and
  nothing else** — C converts `const char *` to `char *` with at most
  a warning — so every C caller compiled and ran for years. *The port
  that first reaches a header is the one that measures it*, the
  `<wchar.h>` `extern "C"` shape again.
  **`apconst-xcheck.py` is the general form and REPORTS**: a bare grep
  cannot ask this, since 30 `char *` parameters in these headers are
  nearly all CORRECT (`fgets`, `strerror_r`, `mktemp`, `putenv` are
  non-const in POSIX itself), so it needs an oracle — and
  **`gcc -aux-info` is one**, dumping every declaration a TU saw.
  *Const-ness only, position by position*, never the types, which
  sidesteps `mode_t` against `__mode_t` and every typedef difference
  at once. **22 drop a const, 5 are stricter than glibc** — and
  **unrar reaches only `utimensat`**, where it passes a non-const
  array into a const parameter, so *`lstat` was the only one blocking
  anything*; the other 21 are a round of their own. It does not gate
  because **glibc is not POSIX**, and `basename` proves that limit is
  real rather than a hedge: glibc has TWO, and `-aux-info` reported
  GNU's `const` one while APExp declares XPG's non-const one
  **correctly** — the single EXEMPT entry, named with its reason,
  since *an exemption with no reason is indistinguishable from a bug
  someone got tired of*. Control is EXTERNAL and REFUSES TO RUN if
  `lstat` is not currently const, because then it could not
  distinguish anything.
  ***ALL 49 COMPILE AND THE LINK IS THE NEXT WALL: NO COMDAT.***
  `6l` answers `redefinition` for every `inline` entity the objects
  share, until `too many errors`. **The list has two halves and they
  prove one mechanism**: `_ZSt11memcpy_implPvPKvy` is a plain `inline`
  function with no template in it, so *`--instantiate local` could
  never have reached it*, while `_ZNSaIwEC1ERKS_` is a template member
  DEFINED IN-CLASS and therefore also inline — **inline-ness chose the
  COMDAT path for both**. ***AND `GCC_IS_GENERATED_CODE_TARGET` BEING
  BAKED 1 IS WHAT MADE IT SILENT***: cpfe writes
  `__attribute__((__weak__))` and **kencc swallows the attribute
  whole**, so a weak definition becomes a strong one with no
  diagnostic from either tool. The lever is
  **`INSTANTIATE_EXTERN_INLINE`**, which `edgtarg-sweep.py` had been
  reporting for rounds as header 1 / baked 0, *"a link-model change
  and needs its own round"* — extern inline entities route through the
  template instantiation machinery, which `--instantiate local` then
  emits INTERNAL. ***AND `kencc_targ.h` HAD MISFILED IT INSIDE
  `APEXP_TRY_CFRONT_ABI`***, so it read as needing `IA64_ABI 0` and
  went down with that experiment: **IA64_ABI decides its DEFAULT, not
  what it may be SET to** — *a fact about a macro's default read as a
  constraint on its value*, the `~0UL` shape again. `cmd_line.c:12094`
  assigns the same variable and does NOT run (`set_c_mode_flags`, a C
  path, against `--c++14`): *two places assign it and patching the one
  that does not run gives a clean diff and no change*. The cost is
  `--instantiate local`'s own, widened to inline functions.
  ***AND THE OBJECTS MUST BE DELETED BEFORE THE NEXT BUILD***: this
  changes **cpfe**, and the pattern rule depends on the `.cpp`, so `mk`
  sees 49 up-to-date objects and relinks the stale ones. *A COMPILER
  fix does not reach a built object, and no mkfile here expresses
  that* — the libap rule one level up.
  ***AND THAT PREDICTION WAS REFUTED BY ITS OWN STATED CONDITION: the
  SAME list came back byte for byte.*** `lower_il.c:61268` is the whole
  of `lower_extern_inline_routine` —
  `if(!suppress_inline_body) put_routine_into_comdat_group(...)` —
  **unconditional, because the other arm was compiled out when the
  corpus was generated** under `LINKER_CAN_DISCARD_DUPLICATE_DEFINITIONS`
  1; that macro survives in 2.9M lines only as a STRING in a `#define`
  dump. *A setting named in a header is not a setting the generated
  code still reads.* The pair is kept (the files must agree and a
  regeneration wants them) with its comments corrected to say it is
  INERT.
  ***AND THE FIX WAS IN THE TREE THE WHOLE TIME: `-C`.***
  `6l/obj.c:995` is `if(p->from.scale & DUPOK){skip = 1; goto casdef;}`
  and `-C` (`cc/cc.h:649`, `6c/txt.c:1518`) is how C sets that bit —
  **added for this very corpus**, its own documentation counting 3124
  symbols defined in more than one of 75 objects and quoting the same
  `redefinition:` / `too many errors`. **`cmd/edg/mkfile:255` is
  `CFLAGS= -c -C` and its line 95 says "`-C` IS WHY THIS LINKS AT
  ALL"** — so cpfe itself has always linked by it, while ***`eccp`,
  which compiles the same generated C for everyone else, never passed
  it***, and nothing could notice until a multi-TU C++ program was
  linked. **On the GENERATED C only**: `-C` is blunt, per-TU, so it
  belongs where every duplicate is one EDG emitted on purpose, and the
  caller's own `.c` must keep its diagnostic. *Corroborated from the
  other direction*: the HOST cpfe build stops at the same wall and its
  recorded remedy is GNU ld's `--allow-multiple-definition` — **the
  same corpus needing the same accommodation from two unrelated
  linkers** is what says it is intrinsic to a C++ front end lowered to
  C.
  ***AND unrar BUILDS, LINKS AND RUNS: `unrar -V` PRINTS ITS BANNER
  AND ITS WHOLE USAGE.*** **The first real C++ application on this
  machine** — 49 TUs, templates, virtual dispatch, the C++ library,
  cpfe, `pcc` and `6l` end to end, a capability rather than a stage.
  **It ends with `C++ runtime abort: terminate() called by the
  exception handling mechanism`** (`lib_src/eh_util.c:214`), reached
  when the unwinder finds NO HANDLER — which is exactly what
  `c++/unrar/mkfile` named as what it was waiting on rather than a
  compile, EDG's setjmp EH never having been run here.
  **Three cheap explanations are already refuted**: it is not a
  missing `catch` (`rar.cpp:35`'s `try` has `catch (...)`, and a
  `catch (...)` that does not catch means the region was never seen);
  it is not `-fexceptions` failing to take effect (`fe_init.c:50235`
  defaults `exceptions_enabled` 0, *which looked like the answer*, but
  `cmd_line.c:13335` is `if(!option_kind_used[34]) exceptions_enabled
  = 1` in ANSI mode, so omitting `--no_exceptions` IS enough — *a
  default overridden by the mode is not a default that applies*, and
  passing `--exceptions` would have been a change whose justification
  was refuted before it was made); and it is not the setjmp name or
  buffer, both recorded in `kencc_targ.h:227`.
  **The next measurement is `cxx-stdexcept-test.cpp` built WITH
  `-fexceptions`**, because it separates two bugs with one symptom: a
  failure makes the reproducer ONE file instead of 49, and a pass says
  the fault is CROSS-TU (the `throw` in `errhnd.$O`, the `try` in
  `rar.$O`) and points at the EH stack globals. ***AND `-C` IS A NAMED
  SUSPECT IN THAT SECOND CASE, BY ITS OWN DOCUMENTATION***: it marks
  every TEXT and GLOBL `DUPOK`, so `cc/cc.h:649`'s own warning about
  "two genuinely different functions with one name" applies — *a flag
  that suppresses a diagnostic can hide the bug the diagnostic would
  have named*, which is the cost side of the round that made the link
  work.
  ***AND THE MEASUREMENT ANSWERED: EH FAILS IN ONE TRANSLATION UNIT.***
  `cxx-stdexcept-test` prints its header, prints section 1's title and
  aborts on the FIRST throw — so **the reproducer is one file instead
  of forty-nine**, the cross-TU reading is dead (throw and catch are
  in the same function), and ***`-C` is cleared by the same datum***,
  it having been the named suspect only for the cross-TU case.
  **`catch (...)` not catching and a same-TU catch-by-name not
  catching are ONE fact**: the handler list was never consulted, so
  the EH stack was empty when the throw walked it. The runtime is not
  the gap — `lib/edg/mkfile`'s `OFILES` now covers every one of
  `lib_src/*.c`, `c99_complex` included by way of `c99ord.awk`, and
  `bad_alloc.c` pushes EH entries on every page.
  ***AND MY REFUTATION FROM LAST ROUND WAS ITSELF WRONG***: I said
  `-fexceptions` could not be the problem because
  `check_and_set_ansi_mode_options` sets `exceptions_enabled` — **its
  caller is `if (strict_ansi_mode)`**, which `eccp` does not pass. *I
  read "ansi mode" as "the default standard mode" and it means the
  flag*, the same shape as reading a macro's default as a constraint
  on its value, two rounds running. **The conclusion survives by
  another route** (`--c++14` → `std_version` 201402 →
  `check_and_set_cpp11_mode_options(1)` → `exceptions_enabled = 1`),
  *and a right answer reached through a wrong reading is still a wrong
  reading* — the next question asked of that arm would have got a
  wrong answer.
  ***AND IT IS FOUND, AND IT IS THE BAKED-SIZE FAMILY A THIRD TIME:
  `TARG_JMP_BUF_NUM_ELEMENTS` WAS win64's 39 AND APE's `jmp_buf` IS
  `int[20]`.*** The EH stack entry's try-block variant BEGINS with
  the buffer, so the count decides where `catch_entries` and
  `catch_info` sit — and the two sides get it from different places.
  `lib_src/throw.c:87` is `typedef int jmp_buf[20]` with a `#line`
  naming `ape-sys/setjmp.h`, so **EDG's own runtime was translated
  against APE's real 80-byte buffer**, while a client TU builds the
  type from `targ_jmp_buf_num_elements` (`lower_eh.c:12564`), 156
  bytes. *The client wrote `catch_entries` at +176 and `throw.c` read
  it at +96.* **One offset error, two different failures**: a
  non-null junk `catch_info` makes `:1322` SKIP the arm before any
  type is compared, so the destination stays null and `:1494`
  terminates — *which is why `catch (...)` did not catch and why the
  table's perfectly correct ellipsis entry was irrelevant* — and when
  the junk reads null instead, the arm is entered, `catch_entries`
  reads 0, the match is unconditional, and the transfer longjmps
  through a buffer at the wrong offset: `fault read addr=0x5074f8`.
  **Bigger is NOT safer and that is the trap**: the round before had
  asked whether `setjmp` would overrun 156 bytes and correctly
  answered no. *The buffer was never the question; the offset of what
  follows it was.* `src/target.c` is patched as
  `GCC_IS_GENERATED_CODE_TARGET` taught, and the pair is in
  `kencc_targ.h` so `edgtarg-sweep.py` gates on it instead of
  reporting it absent. **This changes cpfe, so every C++ object must
  be deleted before the rebuild**; `libedg.a` is untouched.
  ***The instrument is `sys/lib/tests/cxx-ehchain`***, and the shape
  of it is the lesson: five throw shapes, **one process each**,
  because the terminate handler exits and one failure had hidden
  every case after it for a round. Its raw hex dump is what found
  this — **the named fields were transcribed from `throw.c` and so
  carried the very error under investigation**, printing
  `catch_entries 0xFEFEFEFEFEFEFEFE` (the middle of the client's
  buffer) which was nearly shipped as "the stores never happened".
  *A reader derived from one side of a disagreement cannot see the
  disagreement.*
  ***AND IT IS CONFIRMED BEHAVIOURALLY: ALL FIVE CASES EXIT 0.***
  `throw 42` and `throw Boom(7)`, each caught by `...` and by its own
  type, and **case 4 — the one that FAULTED at `0x5074f8` rather than
  terminating — now returns `v = 7`**, so the longjmp transfer reads
  the buffer at the right place too. `unrar -V` prints its banner with
  no runtime abort. **EDG's setjmp EH runs on this machine**, which is
  what `c++/unrar/mkfile` said it was waiting on.
  ***And the walker being WRONG is what made it positive rather than
  an absence***: left at 39 for one run, it read `catch_entries` at
  +176 and printed junk while the hex dump showed case 1's real
  `0x407818` at **+96** — *the same value moving between two runs*,
  which no "it stopped crashing" could have said. It is 20 now.
  ***AND `edgtarg-sweep.py` COULD NOT HAVE CAUGHT THIS, WHICH IS NOW
  FIXED***: it walks the HEADER's names and asks `target.c`, so a
  setting the baked target assigns and the header never mentions
  cannot DISAGREE — only one side has an opinion. **83 of the win64
  arm's settings are in that bucket**, `--baked` lists them, and it
  reports rather than gates. *Naming why they are mostly fine is the
  point*: win64 is the only stock arm that is LLP64 like kencc, which
  is why `eccp` selects it — so it agrees about `long` and pointers,
  and **what it gets wrong is whatever has nothing to do with the data
  model**. Read `reuse_tail_padding`, the `*_field_alignment` family,
  `bit_field_container_size`, `minimum_struct_alignment` and the
  `*_int_kind` typedefs first.
  ***AND THE FIRST APPLICATION BUG FOUND BY RUNNING ONE WAS THAT NO
  C++ STATIC CONSTRUCTOR HAD EVER RUN.*** `unrar x` on a downloaded
  archive reported a corrupt main header, a corrupt file header,
  extraction to 100%, a checksum error and 7 errors — which reads as
  a bad download and is not. **The PATTERN is free to read**: every
  structural field parsed and every CHECKSUM failed, so everything
  that is a LENGTH worked — *one mechanism, not seven, and a
  corrupted file does not parse cleanly and fail every CRC, it fails
  to parse.* `crc.cpp:75` is six words,
  `struct CallInitCRC {CallInitCRC() {InitTables();}} static
  CallInit32;`, the only thing that fills `crc_tables`.
  **Three things were missing and any one was sufficient**: no munch
  pass, so `munch_ctors.c`'s placeholder `_ctors[1] = {0}` was never
  regenerated; nothing called `_Z12__call_ctorsv`, since `_main`
  would and `lib/edg/mkfile` renames it `__edg_main` because `_main`
  is `6l`'s default entry while APE's startup is `main9.s` →
  `_callmain` → `_apemain` → `main`; and **no cpfe option emits the
  call from `main`** — `call_ctors`/`init_before_main` occur nowhere
  in 2.9M lines. **`eccp` munches now** (scan the objects for
  `__sti__<tu>`, generate `_ctors[]` and a `_cxxinit`, name it on the
  link line) and libap's `_callmain` calls the hook; *both
  placeholders fall to one rule — an object on the link line is
  always included, an archive member only on demand — which is the
  first-archive-wins rule that let `_main` capture the entry point,
  used deliberately.* `cxx-staticinit-test` 3 failures → **0**, both
  controls passing, `0xCBF43926`.
  ***And cpfe's own build had the same gap, which is the
  corroboration***: `__sti___9_fe_init_c_2cbd8fba` is defined in
  `src/fe_init.c` and referenced nowhere. **cpfe is NOT munched and
  does not need to be, measured**: that is the ONLY real `__sti__` in
  2.9M lines (the other three hits are the emitter's own string
  literal, so a count of files matching the name is not a count of
  initialisers), and all it does is zero `diagnostic_counters` —
  which the loader already does for a namespace-scope global. *Not
  changing a working compiler on the strength of "the machinery
  exists now".* **The old note excused the
  gap by saying cpfe has "no dynamic initialisation that reaches this
  path — it runs, which is the measurement"**, and that was reading a
  working program as evidence its initialisers had run. *The first
  thing to NEED one is the first thing that shows it.*
  **`nm` and not the generated C**, because the common case is
  `eccp -c` per file then a separate link, where the C is gone and the
  objects are the only thing present at both times; ` T ` is required,
  since a `U` line is cpfe's own extern of the same name and matching
  the bare name would emit a reference nothing defines — *a link error
  manufactured by the fixer.* **And my first version wrote `$O`**
  where `eccp`'s own line 182 says `$O` is mk's variable and not in the
  environment, which is why it reads `OBJEXT` from `/$objtype/mkfile`:
  `null list in concatenation`, `mkone`'s unset `BIN` again, *in the
  file carrying the explanation.*
  ***AND unrar EXTRACTS: `All OK`, EVERY CRC VERIFIED.*** A real
  archive, downloaded, decompressed, checksummed — **the first C++
  application on this machine doing WORK rather than printing a
  banner**, with cpfe, the C++ library, EH, static constructors, the
  RAR decompressor and file I/O end to end.
  ***And it retires one of the two explanations the ARCHIVERS' open
  item rests on***: `unxz xz_sample_file_1MB.xz` and
  `unlz4 sample.txt.lz4` are unseparated because each file "was
  produced ELSEWHERE", so a bad download and a real decode bug look
  alike — and **unrar verifying a downloaded archive's CRCs is a
  checksum over the whole download path**. *So `hget` is not
  corrupting files*, and those two are a port bug or a genuinely bad
  source file, which is one hypothesis rather than two.
  ***AND THE IOSTREAMS EXIST NOW: `sys/include/ape/c++/io/`, NINE
  HEADERS, HEADER-ONLY.*** No `<locale>` and no facets -- formatting
  through `snprintf`, parsing through `strtoll`/`strtold`, which is
  the C function `num_put`/`num_get` reach anyway; the four
  money/time manipulators are **absent rather than stubbed**.
  **Header-only is FORCED and measured**: `eccp`'s munch scans the
  OBJECT FILES on the link line and an archive member is pulled only
  on demand, *so a constructor in a `libc++.a` would never run* --
  which is exactly why the standard puts `ios_base::Init` in the
  user's TU, and `cout` is a reference to a function-local static
  here for the same reason. The `stringbuf` owns a RAW buffer because
  this library returns `expected` from every growing operation and
  `overflow` has nowhere to put one but `eof()`; the `filebuf` is a
  `FILE *` so libap's stdio answers the platform questions once, and
  its `sync` is `fflush` and **not** `fsync`. ***THE `-DREFERENCE`
  ARM PAID FOR ITSELF ON ITS FIRST RUN***: the test asserted the
  C++98 rule that a failed extraction leaves the value alone,
  libstdc++ disagreed, and C++11 zeroes it -- *the test was wrong and
  the library had the same bug*, which one arm cannot separate.
  **67 reference / 73 of 73 APExp**, `cxxlib-host.sh --iostream`,
  two controls at 2 and 1 failures. ***AND THE VM AGREES: `eccp -o
  cxx-iostream-test` BUILT AND RAN 73 OF 73 ON THE FIRST ATTEMPT***,
  so cpfe and g++ disagree about none of it -- *the host arm
  predicted the VM exactly*, which is the whole case for writing the
  test against an oracle before the VM sees it. `docs/notes/cxx-library.md` has
  the rest, including the second draft that was wrong the OTHER way.
  ***AND `deque`, `stack`, `queue` AND `cassert` LANDED NEXT, 65 OF
  65 ON THE VM FIRST ATTEMPT*** (reference 55), with the same two-arm
  shape. **They follow the LIBRARY's convention and not the
  standard's**, read out of `vector/vector.h` rather than chosen: a
  default ctor that cannot fail, static `make_deque` factories
  returning `expected`, and mutators returning
  `expected<void, std_error>` -- *a second convention inside one
  library is worse than one deviation*, and a `void push_back` could
  only report an allocation failure by discarding it. No copy
  constructor, so the copy is `clone()` and can say no.
  ***THE CONTROL MUST READ THE EXIT STATUS AND NOT THE FAILURE
  COUNT***: two of three deliberate breaks corrupt memory, so the
  test SEGFAULTS before printing a count and `grep -c FAIL` answers
  **0**, which is what a clean run prints -- *a control that crashes
  the thing it tests reports the same number as one that did not
  fire.* The third break is countable on purpose. **And the
  reference arm was not being built `-DREFERENCE`, in BOTH modes**:
  for `--iostream` it passed anyway because libstdc++ happens to
  satisfy that APExp-only section too, so *the arm passed and was not
  the arm it claimed to be* -- `--deque` found it only because its
  own APExp-only section calls `make_deque`, which libstdc++ has not
  got, so the build failed outright. *The loud case is the lucky
  one.*
  ***AND `std::hash` + `unordered_set` LANDED, 78 OF 78 ON THE VM
  FIRST ATTEMPT*** (reference 68). **There was no `std::hash` anywhere
  in the library**, measured, which is why this was bigger than "a
  self-contained container": the whole unordered half rests on it.
  Integers hash to themselves and the rest is FNV-1a, **safe only
  because the bucket index is modulo a PRIME** -- the two are a pair
  and neither is sound alone. ***ITS CONTROL DID NOT FIRE AND THE DATA
  WAS WHY***: the break is `rehash` using the OLD bucket count, and the
  keys were `0..size-1` while a rehash happens at
  `size == bucket_count`, so every key was smaller than the old modulus
  and `h % old == h % new == h`. *The wrong modulus was not wrong for
  that data.* Section 2b uses multiples of a large prime and it fires
  with 4. **A dense `0..N` run is the shape that makes a hash container
  look right**; it tests the chain and not the index.
  ***AND `valarray` CLOSED THE LIST, 39 OF 39 ON THE VM FIRST
  ATTEMPT*** (reference 30), **sized by a measurement rather than by
  the synopsis**:
  `<valarray>` is in five re2c files and the only name used from it in
  2,900 is `std::valarray<bool> loops(n)`, a DFS visited bitmap. So it
  is a contiguous array with IN-PLACE arithmetic; the binary operators
  are **absent with a named substitute** (`clone()` then `+=` -- two
  lines, one allocation instead of one per operator, same failure
  reported), since under this library's convention they would answer
  `expected` and an operator whose result cannot be an operand does not
  chain. Slices and the transcendentals are absent too. ***Its control
  was predicted to CRASH and does not***: `m_data[(size_type)-2]` wraps
  to `m_data - 2`, a read just below the block, so the assertion
  catches it -- 1, deterministic. *The recorded value is the measured
  one, not the guessed mechanism.* **And correcting that number with an
  unanchored `sed` retuned the two DEQUE controls** to expect a count
  they cannot produce; a substitution written for one occurrence needs
  an anchor, which is the rule the controls already follow with `cmp`.
  ***SO re2c's HEADER GAP IS CLOSED: 20 of its standard includes, 20
  present, 0 missing.*** **That is not "re2c builds"** -- a header that
  exists is not a header that has what is used -- and the instrument
  for the real question is `cxxapp-host.sh`, which needs an object list
  re2c has no makefile for.
  ***AND THE REAL QUESTION IS ANSWERED: re2c IS 67 OF 67 OBJECTS, 0
  FAILURES.*** It started at **11 of 67**, and the gap was one type:
  **145 uses of `std::pair`, which this library did not have at all**,
  `tuple<A, B>` standing in for it everywhere including
  `map::value_type` -- *a coherent choice inside a library that only
  has to satisfy itself and not one a PROGRAM can meet*, since
  `it->second` on a map iterator is the most ordinary line anyone
  writes. 114 two-argument `tuple` spellings across eight container
  files are `pair` now (by BALANCED BRACE: the first pass was a regex
  that cannot cross the `<` in `tuple<typename tree<A,B,C>::iterator,
  bool>` and left sixteen out-of-line definitions disagreeing with
  their declarations), and `pair` is tuple-like -- `get<N>`,
  `tuple_size`, `tuple_element` -- because the containers index their
  value_type that way in 45 places.
  **`for_each`, `fill` and `sort` came with it**, and *`sort` is
  introsort although it is three call sites*: the standard requires
  O(n log n) WORST CASE and a plain quicksort is quadratic on sorted
  input, which is the shape a code generator produces.
  ***AND THREE HEADERS ANSWERED AN INCLUDE AND NOT THE NAME, IN ONE
  ROUND***: `<sstream>` gave `basic_string` and not `std::string`,
  `<string>` did not make `std::ostream` visible (the standard does not
  require it and libstdc++ and libc++ both do it, so every program
  assumes it), and `integral_constant` had the call operator and not
  `::value` -- **every trait here is an ALIAS for a
  `true_type`/`false_type`, so the name was missing from one class and
  adding it reaches all of them**. The tag TYPE `piecewise_construct_t`
  was there and the tag OBJECT was not.
  ***AND TWO CONSTRUCTORS WERE A GAP WHERE I HAD READ A CONVENTION.***
  `unordered_set` had no `initializer_list` constructor and `valarray`
  no sizing one -- both mine, both written in the `make_*` style
  because a constructor that allocates cannot report failure. *Right
  about the tension and wrong about the convention*: `vector`,
  `basic_string`, `set` and `map` in this same library all have such
  constructors and every one resolves it with
  `throw_on_true<bad_alloc>`. **The way to tell was to read the other
  containers rather than reason from the one rule.** `deque` has the
  same gap, recorded and not filled.
  **What re2c itself needed was four lines**: `insert` returns
  `expected<pair<iterator, bool>>`, correctly, since it CAN report, and
  four call sites read it as a pair. `sys/src/ape/c++/re2c/mkfile`
  builds it with `eccp -fexceptions`, its `config.h` is hand-answered
  beside it (26 questions, 8 read), the seven pre-generated units come
  from upstream's own `bootstrap/` so **no bison, no re2c and no
  bootstrap re2c**, and `OFILES` is DERIVED by `amsrc.py` from
  `Makefile.am` rather than transcribed -- with `cxxapp-host.sh`
  gating on the two agreeing. It is in
  `sys/src/ape/c++`'s `DIRS`, which is last in the top-level list, so
  an abort there costs nothing already built.
  ***AND THE VM's LINK NAMED THE OTHER HALF OF `--instantiate local`,
  WHICH unrar COULD NOT HAVE SHOWN.*** 67 objects compiled and `6l`
  answered `_ZN4re2c22tagged_epsilon_closureI...` and
  `_ZN4re2c10find_stateI...` not defined, from
  `_INTERNAL_18_determinization_cc_`. **The names are the finding**:
  `src/dfa/closure.cc:57` and `find_state.cc:86` carry **explicit
  instantiation DEFINITIONS** -- upstream keeping two large function
  templates out of every caller -- while `determinization.cc` sees only
  the `extern template`. *That is precisely what the mode cannot
  express*: internal linkage makes the one deliberate definition
  `static` in its own TU. **Not a bug and not new** -- it is the cost
  this tree wrote down when the mode was adopted, arriving at the first
  package that uses the idiom, unrar having none. Fixed by compiling
  the six files that carry it as ONE TU (`c++/re2c/dfa_unity.cc`), which
  is the only arrangement satisfying both internal linkage and upstream's
  intent; deleting the explicit instantiations is the same object code
  with more compiles. **`cxxapp-host.sh`'s drift check had to learn
  about it** -- six objects vanishing from one side is what a unity TU
  looks like -- so `expand_unity()` substitutes a unity file's
  `#include "...cc"` lines and the gate asks *"is every upstream source
  compiled exactly once"*; verified both ways, and removing one include
  gives `*** makefile only: src/dfa/tcmd`.
  ***AND IT RUNS: `re2c --version` ANSWERS `re2c 4.6` ON THE VM***, so
  **`sys/src/ape/cmd/re2c` (the last C release, 1.0.0) AND
  `sys/src/external/re2c` ARE DELETED**, with the `cmd/mkfile` entry --
  the condition `c++/re2c/mkfile` had written down for itself, met. The
  man page comes from `bootstrap/doc/re2c.1`, upstream shipping the
  docutils output for exactly the case where python is absent, so the
  port still needs no python, no bison and no re2c. **One ordering fact
  falls out**: re2c is now a build-time tool in `sys/src/ape/c++`, which
  runs AFTER `sys/src/ape/cmd` because it needs `lib/edg` + `cmd/edg`,
  so anything that ever wants re2c AS A TOOL cannot live in `cmd`.
  Nothing does today -- php and re2c both take upstream's
  `bootstrap/` -- and *that is the thing to check before adding such a
  package, not afterwards.*
  ***re2c WAS GATED ON IOSTREAMS, AND "ten missing headers"
  UNDERSTATED IT.*** Measured against the 50 public entrypoints in
  `sys/include/ape/c++`: **five of the ten are the whole iostreams
  stack** — `iostream`, `ostream`, `fstream`, `sstream`, `iomanip`,
  i.e. streambuf, the locale and facet machinery and
  `num_put`/`num_get` — which portable_stl omits *deliberately*,
  being exception-free and embedded-oriented. For a code generator
  that reads and writes through streams that is core use, not
  incidental. **The other five split**: `cassert` is a one-line
  wrapper, `stack` and `queue` are ADAPTORS (over `vector`, though
  both default to `deque` and *the library has no `deque`* — the
  entry below records it being fixed in unrar rather than added),
  and `unordered_set` and `valarray` are self-contained containers.
  *So this is a campaign and not a round*, and the live choice is a
  minimal iostreams, a second C++ application that does not need
  them, or deferring re2c — **not** "add ten headers". Also no
  `makefile` for `cxxapp-host.sh` to read an object list from, which
  given the `OBJECTS=` trap is the part to get right first. Both in
  0.6's inventory with the missing `(char const *)` constructors.
  ***AND `--control` EXPIRED A SECOND TIME, EXACTLY AS ITS OWN COMMENT
  SAID***: with no gap left to require it printed its "this may be good
  news" branch and exited 1. It asserts the MEASURED STATE now — 44
  objects, 0 failures, no stubbed header — so it has become a
  regression gate on a result.
  ***AND `cxxapp-host.sh --control` IS STRUCTURAL NOW***: its first
  version required the harness to still report `to_wstring` missing,
  `to_wstring` was added, the control failed, and **what it was
  reporting was a success** — so it asks for a compile FLOOR plus a
  named gap instead, and was measured both ways (42 passes; `EDGDEF`
  emptied gives `0 compiled, 44 failed` and fires).
- **qpm** — ***`npm install` WORKS ON PLAN 9***, as `npm`/`qpm` in
  `rc/bin` over the GENERATED `sys/lib/qpm` (edit the qpm repo, then its
  `scripts/export-to-apexp.sh`; never the copy), with `qjs-node` running
  CommonJS packages through qpm's Node layer. Three libap fixes were the
  APExp side of it -- QuickTS's signed enum bit-field, `SOCK_NONBLOCK`,
  `popen`'s missing shell. `docs/notes/ports.md` has the rest, including
  what is not done (redirects, ES-module packages, `stream`). `npm run`/
  `test`/`start` run package.json scripts through `/bin/sh`, with
  `sys/lib/qpm/shim/node` as `node` inside a script and nowhere else.
- **muon** — builds and prints its own usage. *A port that builds and
  prints a usage is not a port*: `muon setup` on a real `meson.build` is
  the next thing that would say anything.
- **chicken** — both compiler bugs it found are fixed and measured
  (`longconst-test`, `switchcase-test`, both 0). What remains is running
  `chickenword-probe` with chicken's own flags.
- **bacon** — **IT SELF-HOSTS, AND THE FIXPOINT IS PROVEN AT THE
  SOURCE.** `bacon -p -n -q bacon.bac` and then `./bacon -p -n -q
  bacon.bac` produce **identical C**: the compiled converter reproduces
  its own input exactly. Generation 2 doing real work is the half that
  matters — *a compiler that produces a binary has not been shown to
  produce a WORKING one*, the gap `miniperl` had.
  **And that EXPLAINS the equal binary sizes rather than merely agreeing
  with them**: gen 2 was built from C1 and gen 3 from C2, so with
  C1 == C2 and the same `Makefile.bacon` link command both times the two
  binaries must be identical — which is what 3048736 twice was saying.
  *Two observables, one of which accounts for the other.*
  ***THE REMAINING DOUBT IS THE INSTRUMENT, NOT THE RESULT.*** APE's
  `cmp` prints nothing when two files are the SAME, and it also printed
  nothing when it wrongly believed its stdout was `/dev/null` — and
  those are indistinguishable from the prompt. The `st_rdev` fix below
  reaches the VM only after `mk install` in `lib/ap` **and a relink of
  `cmp`**, since a libap fix does not reach a binary already built. Any
  one of three settles it without a rebuild: Plan 9's own `cmp` from
  `term%`; `echo $?` (the status is correct even when it is silent); or
  **the sharpest, running the same `cmp` on a pair KNOWN to differ** —
  if it speaks there and is silent here, the silence means identical.
  *The equal binary sizes were already independent corroboration, so
  this tightens a result rather than doubting it.*
  **Comparing against `src/bacon.bac.c` is a DIFFERENT question and was
  the wrong test**: that file came from `bacon.sh`, a *second,
  independent implementation of BaCon written in bash*, so agreement was
  never the expected outcome — the first difference is at byte 17,
  exactly where `/* Created with BaCon ` and `/* Created with Shell
  BaCon ` diverge, and `/* Created with ` is sixteen characters.
  **Getting the C out at all needs a flag**, because bacon DELETES it
  (`bacon.bac:8294` puts it on the temp list, `:10509` removes it), and
  the flags do not do what their names suggest: **`-n` alone converts
  and then throws the conversion away**, since the cleanup is outside
  the no-compile branch. `-p` is the one that keeps it. ***And `-p`
  also runs `indent` over what it keeps*** (`:10399`), which would
  rewrite the file and make any comparison measure formatting — **safe
  here only because APExp ships no `indent`**, and bacon says which case
  it is: `WARNING: 'indent' not found` means untouched, `Applying
  indentation... done.` means the comparison is void.
  ***And it had to be `./bacon`***: plain `bacon` resolves through
  `$PATH` to generation 1, so the second run would have re-measured the
  first binary and reported a clean, meaningless result.
  `bacon-test.bac` remains 3 failures, all three the 32-bit-`long`
  invariant arriving through a language whose only integer type is that
  `long`.
- **the archivers** — **BOTH HANGS ARE FIXED AND MEASURED, AND THE
  PREDICTION HELD.** `xz -c <sample.txt >/tmp/t.xz` returns and writes
  72 bytes; `unlz4` returns with an error instead of freezing. The
  cause was libap's `pthread_create` (three bugs — a child rendezvous
  the parent never answered, an unwritten `*t`, and an `attr != NULL`
  EINVAL that libap's own `pthread_cond_timedwait` tripped over every
  call, spinning `wait_for_work` through `clock_gettime` → `_PREAD`,
  which is why `s` was pinned and `l` was not). ***The refutation
  condition written down before the run did not fire***: lz4 was
  wedged on the same mechanism, via `programs/threadpool.c`, so the
  earlier "they share no mechanism" claim stays withdrawn. *A grep
  that finds nothing has ruled out what you grepped for and nothing
  else.* `docs/notes/libap.md` has the two `acid` stacks.
  **Then `fsync` DELETED THE OUTPUT.** `unxz /tmp/t.xz` decompressed
  correctly and printed `Synchronizing the file failed: Invalid
  argument` — libap's `fsync` was `errno = EINVAL; return -1`, xz
  turns a nonzero fsync into `success = false`, and
  `io_close_dest(pair, false)` REMOVES the destination;
  `opt_synchronous` is on by default, so this was every `xz`/`unxz` on
  a named file, every time. **The stub-answers-FAILURE family again**,
  and libap already held the right answer in a second place that
  disagreed (`plan9/__p9_syscall.c:594`, "Plan9 writes are
  synchronous; no-op is correct"). Fixed; `fsync-test` 0 on gcc, 1 on
  the replaced line.
  ***AND THE FIRST ATTEMPT TO MEASURE IT MEASURED NOTHING.***
  `fsync-test` printed **nothing at all** — no header, no count — and
  in the SAME run `unxz /tmp/t.xz` still said `Synchronizing the file
  failed` and still deleted the output. *A fault, a kill and a clean
  finish all give the prompt back*, so "no output" is not a pass; and
  the `unxz` line says the build did not contain the fix, which is
  this tree's own rule twice over — **`mk install` rebuilds `libap.a`
  without relinking binaries already built against it**, so `xz` keeps
  the old `fsync` until something forces the relink. The test now sets
  line buffering and prints `fsync-test: starting` before any work, so
  silence and a first-call crash are different outputs. **`/dev/cons`
  answering `S_ISREG` with `FD_ISTTY` unset makes a fully buffered
  stdout a live explanation for the silence**, which is why the
  `setvbuf` is the first statement.
  ***AND lz4 IS SEPARATED NOW, BY A SCRIPT WHOSE OWN FAULT ANSWERED
  IT.*** `sys/lib/tests/archive-roundtrip` compresses this tree's own
  sources and reads them back, and its first run printed
  `Error 26 ... invalid frame` and `PASS: lz4 round trip` **in two
  adjacent lines** -- v1 compared the BYTES and ignored the tools'
  exit STATUS, this tree's own *check that can pass for the wrong
  reason*, with the run printing the evidence against itself. *The
  contradiction is the finding*: the payload is byte-identical and
  `lz4io.c:2074`'s `lastStatus` is the decoder's "how much more input
  do I need", so nonzero at EOF with complete output means every block
  decoded and **the EndMark never arrived** -- the FRAME, not the
  data, and a LOCAL file, so not a download either.
  **And the threadpool is ON in this port where upstream leaves it
  OFF**: `cmd/lz4/mkfile` passes `-DLZ4IO_MULTITHREAD` against
  `lz4conf.h:45`'s non-Windows default of 0 ("Requires `<pthread>`
  support. Can't be reliably and portably tested at source code
  level"), so lz4 runs its threaded paths on the pthreads this release
  fixed. ***The host clears upstream's logic for one command***: the
  same sources under `gcc -DLZ4IO_MULTITHREAD=1` round-trip 1.8MB both
  ways, status 0 -- and hand over the **reference tail**,
  `00 00 00 00 ea 08 55 0a`, which is what separates writer from
  reader with no rebuild. `-T1` is **compression only** (the decode
  path calls `TPool_create(1,1)` unconditionally), so it is a
  one-sided switch and therefore the discriminator. Three faults in
  v1, all mine, and **one of the three diagnoses was wrong too**: the
  short corpus is not a hidden failure, it is that **nothing binds
  this repo's `sys/src` over `/sys/src`**, so the VM's
  `/sys/src/ape/lib/ap` is **stock 9front's** -- *two trees with one
  path, compared as though they were one.*
  ***AND THE SEVEN-SECTION RUN FOUND IT, AND MY OWN DIAGNOSIS WAS
  WRONG: THE EndMark IS THERE.*** Section 6 dumps the tail and all
  three locally produced streams end
  `00 00 00 00 cf d7 f7 12` -- four zero bytes of EndMark then four
  checksum bytes, exactly the shape asked for, then EOF. *So "the
  EndMark never arrived" is dead*; the frame is structurally complete,
  the payload is byte-identical, and the decoder errors anyway. **The
  host reference's `ea 08 55 0a` differs only because it is a
  different corpus** -- a checksum compared across two inputs says
  nothing, and only the SHAPE was ever comparable.
  **Sections 3, 4 and 5 vary the compressor three ways and fail
  identically**, and the NOTE fired: the threaded and `-T1` streams
  are byte-identical, so the compressor is cleared from two
  directions and the DECODER pool is the one thing never varied --
  `TPool_create(1,1)` being unconditional on that path.
  ***AND IT IS THE STACK: `lz4io.c:2104-2106` DECLARES `filesize`,
  `lastStatus` AND `storedSkips` AS LOCALS AND HANDS ALL THREE TO THE
  WORKER BY ADDRESS.*** `pthread_create.c:85` rforks
  `RFFDG|RFPROC|RFMEM`, and **its own comment eleven lines down says
  `the STACK is not shared -- dupseg() gives SG_STACK a new segment
  whatever RFMEM says`** -- *written there as a REASSURANCE*, to
  explain why the parent returning through the child's frame is safe,
  with the cost side of the identical fact never written down. So the
  worker's `*lastStatus = 0` lands in its own frame and the parent
  reads the initial 1 for ever. **One mechanism, three predictions,
  two already on the screen**: error 26; `Decompressed : 0 MiB`, which
  is `filesize` one field over and had been read as part of the frame
  error; and a correct payload, because the worker does its own
  `fwrite` through a SHARED fd. *So the shipped sample may never have
  been corrupt.*
  **`cmd/lz4/mkfile` no longer defines `LZ4IO_MULTITHREAD`**, which
  restores upstream's own non-Windows default -- not caution now but a
  named mechanism, and `-T1` cannot avoid it because the decode pool
  is unconditional.
  ***AND BOTH HALVES ARE CONFIRMED, IN THE ORDER THEY HAD TO BE READ.***
  `pthread-stack-test` answers **1 failure**: bss and heap visible,
  the creator's stack NOT, the creator's frame undamaged -- and its
  disambiguator printed `ran=0, read back=0`, so the worker's writes
  to the argument struct did not come back either and *the whole frame
  is private* rather than one store having gone astray. Then
  `archive-roundtrip` answers **COMPLETE, 0 failure(s)**: every lz4
  section `ok`, pipe and file, threaded and `-T1`, and the file run
  reports `decoded 2527731 bytes`. **So `lz4` is CLOSED locally** --
  one mechanism confirmed directly by the test and indirectly by the
  package, and *the test had to be read first*, since a stack that
  turned out to be shared would have made the mkfile change mean
  something else entirely.
  ***And section 7 said NOTHING, which is the instrument fault of this
  round***: it prints only for a sample file it FINDS, so finding none
  gave a heading, no body and then `COMPLETE` -- which reads exactly
  like "both samples decoded". It names the paths it searched now.
  ***AND THE lz4 SAMPLE DECODES: `sample lz4: decodes`, ON A FRESHLY
  DOWNLOADED FILE.*** So it was never corrupt and never a bad
  download -- it was the decoder pool, which is the prediction
  confirmed from the one direction left. **Half the open item is
  retired and the hypothesis count on it goes from two to zero.**
  ***AND SECTION 7 PRINTED A FALSE FAILURE IN BOTH RUNS, WHICH IS
  MINE***: a path on the command line was added to BOTH lists, so an
  `.lz4` argument was also handed to `unxz` (`File format not
  recognized`, reported as **`sample xz: FAILS` in a run where no xz
  sample existed**) and an `.xz` one to `unlz4` (`Error 44 :
  Unrecognized header`). *A FAILS line naming a sample that was never
  tried is worse than the silence it replaced.* Routed by SUFFIX now,
  with anything else named and ignored.
  **WHAT IS LEFT IS ONE FILE: `sample.txt.xz` says `Compressed data
  is corrupt`** -- and **that message is not `File format not
  recognized`**, which the same `unxz` prints for a file whose magic
  is wrong, *measured in the very same run on the lz4 file*. So the
  stream header PARSED and the failure is inside the stream, which
  rules out a download that fetched an error page and rules out a
  wrong-format mixup. **hget is cleared for small binaries too**, the
  246-byte lz4 sample from the same server decoding perfectly.
  ***AND THE SAMPLE IS EXONERATED BY ITS OWN CHECKSUMS: THE FAULT IS
  OURS.*** `xz -lvv` on it answers `Compressed data is corrupt` too --
  and **`xz --list` does not read the compressed payload at all**,
  measured on the host rather than assumed: a file with one flipped
  PAYLOAD bit lists perfectly and exits 0 while `xz -t` on the same
  file reports corrupt. So a bad payload cannot produce that message
  from `-l`.
  **And the container is provably intact, by hand from 380 bytes of
  `od`**: the stream header, block header, index and stream footer
  each verify against their own stored CRC32 (`46b4d6e6`, `a3e52f74`,
  `57088405`, `fb67c4b1`, four for four), the two copies of the stream
  flags agree, and **the index's own arithmetic lands on the file
  size to the byte** -- 1 block, unpadded 343, uncompressed 472, so
  `12 + 344 + 12 + 12 = 380`. An ordinary CRC64 / LZMA2 / 8 MiB-dict
  stream, not truncated, not another format. *Four independent
  checksums and a size identity are what turn "the download may be
  bad" from a hypothesis into a refuted one.*
  ***AND THE REASON NOBODY SAW IT IS THAT NOTHING HERE HAD EVER RUN
  `xz -l`***: every section compresses, decompresses and compares
  BYTES, so a whole subcommand was unmeasured and `unxz` working said
  nothing about it. **Section 5b runs it on the streams sections 1
  and 2 just made, and COUNTS** -- a stream this tree's own `xz`
  wrote and its own `unxz` read back byte-identically must be
  listable, which is a rule and not a question. *It is also the
  discriminator*: if those fail too, the listing path is broken for
  everything and the reproducer needs no download.
  ***AND IT IS FOUND, AND IT IS EVERY CRC32 AND CRC64 FROM AN
  ALL-ZERO TABLE.*** Section 5c compressed a FIXED 78-byte input and
  printed the bytes: magic right, stream flags right, **LZMA2 payload
  byte-identical to GNU's**, and the stream-header CRC32 `00 00 ff ff`
  where every CRC64-check xz file carries `e6 d6 b4 46` — a CONSTANT,
  CRC32 of the two flag bytes, so checkable with no compressor
  involved. `check/crc32_small.c` fills `lzma_crc32_table` in a
  function **nothing calls**: its
  `__attribute__((__constructor__))` is commented out in this tree
  (kencc swallows the attribute whole) while `config.h` claimed
  `HAVE_FUNC_ATTRIBUTE_CONSTRUCTOR`, which compiles out the fallback
  `mythread_once` call as well. *Two files, each locally consistent,
  and nothing reads both* — **the hand-answered-capability family for
  the fifth time** after clisp's `mprotect`/`vfork`/
  `VALID_FILENAME_CHAR` and php's `HAVE_STATVFS`. A zero table makes
  the answer a function of the LENGTH alone, `0xFFFF0000` for two
  bytes and `0xFFFFFFFF` for four or more, which is why the other
  three CRC32 fields read `ff ff ff ff`. **CRC64 shares it**, so the
  block check was equally wrong.
  ***WRITER AND READER SHARED THE MISUNDERSTANDING, WHICH IS WHY
  EVERY MEASUREMENT PASSED***: APExp's `xz` wrote files its own `unxz`
  read back byte-identically and its own `xz -lvv` listed, while every
  correctly made xz file in existence was rejected — with
  `LZMA_DATA_ERROR` and not a format error, the magic matching and the
  CRC not, which is exactly the `Compressed data is corrupt` the
  exonerated sample produced. **And the line this entry used to lean
  on is the one that hid it**: "encoder and decoder already agree on a
  small file" was read as a positive result, and *agreement between
  two halves that share one misunderstanding is not evidence about
  either*. Fixed at the root (`config.h` answers no) and, for
  upstream's own either/or, `lib/lzma/mkfile` drops the two `_small`
  objects. **`mk nuke` in `lib/lzma` is required, not `install`**: a
  name dropped from `OFILES` leaves its member in `liblzma.a` and it
  keeps winning the link, the `mcontext.$O` rule again — and `xz` must
  then be RELINKED.
  ***AND IT IS CONFIRMED ON THE VM: `e6 d6 b4 46`, AND BOTH SAMPLES
  DECODE.*** After the rebuild section 5c's tiny stream carries the
  right stream-header CRC32 where it carried `00 00 ff ff`, and
  section 7 answers `sample xz: decodes` beside `sample lz4: decodes`
  — **the archivers item is CLOSED**, `COMPLETE, 0 failure(s)`.
  *The instrument that named the field is the one that confirmed the
  fix*, which is what a fixed input bought.
  **One difference remains and it is NOT the CRC's**: 144 bytes
  against GNU's 136, and the stream was 144 BEFORE the fix too, so it
  is pre-existing and independent. The LZMA2 payload is byte-identical
  to GNU's and all 8 bytes are in the BLOCK HEADER — APExp's size byte
  is `04` (20 bytes) with flags `0xc0`, so the optional compressed and
  uncompressed size fields are PRESENT (`53` = 83, `4e` = 78, and 78
  is exactly the fixed input), where GNU writes `02`/`0x00` and omits
  them. **Legal xz either way**, and this tree's own `xz -lvv` and
  `unxz` both accept it. *Recorded and not chased*: what it would take
  to call it a fault is GNU xz refusing an APExp stream, and nothing
  on the VM can ask that — **the direction that IS measured is
  foreign → APExp, and it now works.** `unarj` lists a 1MB archive
  correctly; unace, zstd and clzip untried.
  **`pcc -9` is NOT available as an A/B**: one package rebuilt under
  the old layout rule against a `-J` libap is the silent ABI split, so
  it cannot separate "`-J` broke it" from "it never worked".
  **`ratrace -c "cmd args >file"` DOES NOT RUN THE COMMAND** — it
  execs the whole string as one argv[0] and answers `file does not
  exist: '/bin/xz -c <sample.txt >'`. A run that reports "cannot
  reproduce" from that line has measured nothing; `ps` and `acid` on
  the pid are what worked.
- **itcl** — done. 10 failures, all upstream or Tcl 9's, two settled at
  source, none ours.
- **ocaml 4.06.1** — ***has NEVER completed a build***, and this round
  fixed five things, four of them certain and one measured. (1) The
  `boot/ocamlrun: file does not exist` the VM reported is **mk's
  parallelism**: fifteen targets have EXPLICIT rules and so do not
  inherit the `%.cmi`/`%.cmo` pattern rules' `$OCAMLRUN` prerequisite,
  and `$NPROC` jobs meant another branch reached a stage-0 compile
  before the link finished -- *a missing prerequisite is invisible until
  something runs in parallel*. (2) `jumptbl.h` carried three labels that
  are not opcodes (`lbl_FIRST_UNIMPLEMENTED_OP` and the
  `CAML_INTERNALS`/`CAML_INSTRUCT_H` of two `#endif` comments), because
  the rule here took every uppercase token in the enum's range;
  **upstream's own sed anchors on two leading spaces** and is in
  `byterun/Makefile:167` — *the version here was written from the enum's
  shape and upstream's from the file's*. (3) `make-prims.rc` read a
Wis., or Cha. is your   LITERAL `primitives` rather than `$1`, so every `extern value X();`
  was absent from `prims.c`. (4) `install:V:` wrote to `/$objtype/bin`,
  `/rc/bin` and `/sys/lib/ocaml` — **outside the repository**, which
  APExp never does — and the same edit took the hardcoded `amd64` out of
  the `utils/config.ml`/`ocamlmklibconfig.ml` generation so this is not
  an eleventh cross blocker later. (5) **`HAS_STDINT_H`, the
  hand-answered-capability family a SIXTH time and the first where the
  fault is an answer that is MISSING** — see `ocaml-mirror.sh` above.
  ***AND THE SIXTH WAS A BRE GROUP, WHICH IS THE SECOND TIME IN THIS
  OVERLAY.*** `bytecomp/runtimedef.ml`'s sed answered `invalid
  reference \1 on 's' command's RHS`: a group in POSIX BRE is `\(` `\)`
  and a bare `(` is a LITERAL, which is what `fail.h` has round each
  name -- so nothing was captured. **It came verbatim from cat-v's
  `plan9/mkfile:199`, checked rather than assumed**, so it is INHERITED;
  *the likely reason is that Plan 9's own sed groups with bare parens*
  (egrep-style, `regexp(6)`), which would make it right for the sed
  cat-v ran and wrong for the one `apexp-sh` resolves -- **that half is
  a READING**, Plan 9's sed not being in this tree, and the measured
  part is only that GNU sed refuses one form and accepts the other.
  *`basename -d` again: a command inside apexp-sh is whatever the union
  resolves it to.* **Beside it `tr -d '\r'` had become `tr -d ''`**, and
  the mechanism is the keeper: the source it was copied from holds a
  **literal CR byte** there, which works, is invisible, and makes `grep`
  render the quotes as empty because the CR returns the cursor.
  **The audit around it found NOTHING ELSE and that is why there is no
  sweep**: 342 build files, 145 `sed` invocations, 16 lines with a
  `\N`, 8 with too few groups -- six dead copies, one dormant
  (f2c's `tokdefs.h` is tracked and nothing reads that makefile), and
  **`libc/9syscall/mkfile:5`, which is in the build's path and is never
  EXECUTED**: `ap/syscall/mkfile` reads that mkfile as TEXT and lifts
  only the `/switch/,/$AS /` range, which carries no backreference.
  *Those last two corroborate the Plan 9-sed reading from outside the
  ocaml tree.* **Two of the six dead copies are a trap worth knowing**:
  `ocaml-4.06.1/tools/make-version-header.rc` and `make-prims.rc` are
  the PRE-FIX copies of files already fixed in `plan9/tools/`, so each
  bug exists twice with one copy repaired; `$OCPLAN9` is the authority.
  ***AND THE SEVENTH WAS A COMPAT SHIM THAT OUTLIVED ITS GAP, WHERE THE
  ERROR IS WHAT SAVED THE PORT.*** `6l` answered `redefinition:
  getprotobynumber`: cat-v's `plan9/otherlibs/unix/libc/` is six lines
  returning NULL, needed because APE had none, and libap has had musl's
  real protocol table in `network/proto.c` for some time. *Had the link
  resolved the other way ocaml would have built clean with
  `Unix.getprotobynumber` answering `Not_found` for ever* -- **the loud
  case is the lucky one**, and it was loud only because BOTH are archive
  members; a shim compiled into an object on the link line would simply
  have won. **The stub-that-answers-nothing family seen from the PORT's
  side**, second after f2c's own `malloc`: *a port's own compat shims
  are worth re-reading whenever libap grows*, the opposite direction
  from a hand-answered `config.h`. **No sweep, audited instead**: five
  such directories under `external/`, and the other four are the stale
  ocaml duplicate, `tk/compat` (no `.c`), `quickts/compat` (one) and
  libressl's 36, which are upstream's own portability layer in a port
  that links and runs.
  ***AND `ocamlrun` RUNS NOW AND THE FAULT ADDRESS NAMED THE NEXT BUG BY
  ITSELF.*** It loads `boot/ocamlc` and dies at
  `fault read addr=0x100b77bc8`: `mlvalues.h:174`'s `Tag_val` is
  `p[-sizeof(value)]`, and `0xb77bd0 + 0xfffffff8 == 0x100b77bc8` to the
  digit -- see the `sizeof` invariant above, third symptom of one root.
  **The big-endian arm is `[-1]` and never had it**, which is why no
  upstream platform has. *No debugger was needed and none would have
  been better*: the low 32 bits of the bad address were the address.
  ***AND THE NEXT ONE IS THE SAME ROOT THROUGH A SPELLING NO GREP FOR
  `-sizeof` CAN MATCH.*** With `Tag_val` fixed it faults at
  `addr=0x10065a3a8 pc=0x210d24`, and **`acid: src(0x210d24)` names
  `interp.c:445`, `pc = Code_val(accu)`** -- whose macro is `[0]`, so
  the fault address IS `accu` and the pc not moving across the rebuild
  is exactly what a `Tag_val` fix does to a line that never used it.
  *The worry about a stale build was answered by the datum that named
  the site.* The bad value comes from `interp.c:591`, `OFFSETCLOSURE`:
  `accu = env + *pc++ * sizeof(value)`, where `opcode_t` is `int32_t`
  and the operand is NEGATIVE for a closure pointing back at an earlier
  infix block -- so the product is 32-bit, `-1 * 8` is `0xFFFFFFF8`,
  and it zero-extends. **The arithmetic lands on the fault twice**:
  `0x10065a3a8 - 0xFFFFFFF8` is `0x65a3b0`, 8-aligned, which is `env`,
  and the intended `env-8` is `0x65a3a8`, the fault's own low 32 bits.
  Fixed as `(intnat) sizeof(value)`; `sizeofneg-test`'s 6b/6c are the
  instrument and the re-sweep on the wider shape is **still one site,
  measured**. *Not in the default build and no VM stage has completed*,
  so everything else here is a compile-time result.
  **byterun is 48 of 48 on the host**; the OCaml half cannot be mirrored
  at all, since it needs the runtime -- and the mirror cannot see either
  `sizeof` bug, its `long` being 64 bits.
  **On upgrading**: the Plan 9 overlay (`plan9/byterun/caml/s.h`, the
  three `m.h`, the mkfiles) exists for 4.06.1 and nothing else, and 5.x
  is a different (multicore) runtime — *finish the baseline before
  moving it*, or two unknowns get debugged at once.
- **Xaw and Motif on xshim** — both run HEADLESS on the host (xawdemo,
  xmdemo); the libraries are in the default build, the demos are not,
  and **xmdemo runs on 9front** after two crashes (libap's `wcstombs`; an
  8-byte `XFindContext` result stored into a 4-byte `Window`, `ptrout-sweep.py`).
  `docs/notes/xshim.md` has the build order and what each found in xshim.
- **Tk is on xshim now too** — built from its stock `unix/` backend;
  `tk/plan9` and `tk/xlib` are DELETED. **On 9front: `Total 10027 Failed 102` against the old backend's 177**,
  same total, by name 97 fixed and 22 new -- exactly the 22 the host run
  predicted (cross-process `send`/`focus`, unmodelled wm behaviour, and
  `canvas-23.x`/`font-44.x`). **Run 10 is 100**: `canvas-23.x` was
  xshim's `XDrawRectangle`, fixed; `font-44.x` needs scalable fonts,
  which xshim now takes from fontsrv (`fontsrv-xcheck.sh`, unmeasured on
  9front) -- and **`apexp-sh` starts a session-private fontsrv** over
  the Noto faces in `sys/lib/fonts` (`fontsrv -f`, empty `-s`; `ls
  /mnt/font` lists all eight on 9front). **Run 11 (fontsrv on) is
110**: `font-44.x` pass, and a face LISTED as `times` LOADED as
lucida's exact bitmap NAMED lucida. Run 12 (136) preferred the scalable
face instead and moved TkDefaultFont/TkFixedFont onto Noto, costing 32
text tests -- withdrawn: the exact bitmap wins and is NAMED for the
asked-for family (`fontsrv-xcheck` N10-N14); **run 13 is 107**, as
predicted. Its last ten font failures were fontsrv's 35% LEADING
(`* 1.35`) on every face; `apexp-sh` passes the new `fontsrv -l 1`,
and **run 14 is 105** -- the seven left are Noto's own proportions.
Getting there took libdraw's
  `einit` not opening `/dev/mouse` and xshim giving a second process in
  a window NO input (rio's `/dev/consctl` is one-per-window too).
  Baseline `docs/notes/tk-xshim-baseline-failing.txt`;
  `docs/notes/xshim.md`, "On 9front: run 9".

**php — ***IT LINKS, IT RUNS AND IT EVALUATES***: `PHP 8.5.12 (cli)
(NTS)`, and `php-smoke.php` is **44 of 45** on the VM -- PHP_INT_SIZE
8, strlen, max, str_repeat at 100k, preg, json, and `/net/tcp/stats`
read as 404 bytes. Notes in `docs/notes/php.md`.**
***AND THIRTEEN EXTENSIONS ARE BUILT NOW***: the four Phoronix
REQUIRES (libxml, dom, simplexml, zlib -- `system-info` runs), eight
of the nine it calls OPTIONAL -- posix, pcntl, bz2, readline, openssl
(LibreSSL), curl, sqlite3, zip -- **and gd, which was the ninth and
was impossible until `lib/gd` existed**. php takes upstream's
EXTERNAL arm, so it is `gd.c` + `gd_compat.c`, **two objects and not
the forty of php's bundled libgd** -- which is also the copy not
worth keeping, since it announces `2.0.35` while carrying AVIF, WebP
and the interpolation code. *`HAVE_LIBGD` is the gate, not
`HAVE_GD`*, and the first probe got the empty-TU result again.
***ITS FORMAT ANSWERS ARE A CONFIGURE PROBE THAT WOULD LIE, THE
FOURTH OF THAT FAMILY***: php asks the installed libgd what it can do
by LINKING `gdImageCreateFromJpeg`/`...Avif`/`...Webp`/`...Xpm`, and
**all four link** -- upstream compiles those files with no library
present and stubs each to `gd_error("... has been disabled")`. `nm`
over the archive says so. Answered **no** by hand, because otherwise
`function_exists('imagejpeg')` and `imagetypes() & IMG_JPG`, the two
documented ways to ask, both lie. *`HAVE_GD_FREETYPE` is the one
where probe and truth agree* -- `gdFontCacheShutdown` is genuinely
absent. **579 TUs compile and `--undefined`
resolves 1120 symbols** against libap and eight library trees, all of
which come in by `#pragma lib` from their own headers, so `cmd/php`
still has no `LIB=` line. **`ext/sockets` is deferred to a libap change**: no `struct cmsghdr`, no `CMSG_*`, no `msg_flags`, `sendmsg`
a stub and **`recvmsg` declared-by-the-header-and-defined-nowhere**.
***THE MEASUREMENT THAT NEARLY SHIPPED WAS AN EMPTY TRANSLATION
UNIT***: five of these wrap their whole body in `#ifdef HAVE_<X>`, so
with the name unanswered they compile to nothing and report 0 errors
-- and *counting `TEXT` symbols does not separate them either*,
because kencc emits php's header `static inline`s that gcc at -O2
discards, putting the floor at ~360. **The discriminator is whether
the assembly mentions `<ext>_module_entry`**: 0 against 10-14, one
grep. Three findings, all upstream's: LibreSSL has no
`sk_X509_new_reserve` (a capacity hint, so `sk_X509_new_null()`);
readline reaches its CLI callbacks through `dlsym`, where APE's
`<dlfcn.h>` would have answered NULL and installed nothing *silently*,
and upstream's own commented-out direct call is the fix; and
`return <void expr>;` in a `void` function, which gcc accepts and C11
6.8.6.4p1 forbids -- fixed in php, **deviation recorded in 0.6 and not
taken**, since `ORETURN` with a left operand means "compute into the
return location" and accepting void is a statement-tree rewrite.
***`system-info` RUNS AND ASKS FOR NOTHING MORE.*** What is left on
its output is three messages and only one is ours:
`disk_free_space(): Function not implemented`, which was libap's
`statvfs` stub. ***THAT IS FIXED AND THE FIX IS A SWITCH***:
`statvfs` now SUCCEEDS by default with a recognisable synthetic
figure, and `APEXP_STATVFS=strict` restores ENOSYS. The platform
limit is real -- *9P2000 has no `Tstatfs`*, and hjfs's `df` console
command prints to the SYSTEM CONSOLE rather than to the caller, which
is what closes it rather than the protocol alone -- but ENOSYS
becomes ZERO in any caller that does not check, which is how
Phoronix got `Lock creation failed due to lack of disk space` on a
disk with plenty. `lib/ap/stat/statvfs.c` carries the argument. **And php's `config.h` answers `HAVE_STATVFS` YES against this
tree's own rule, deliberately**: with it yes php checks the return and
gives `false`; with it **no** php compiles neither arm, keeps
`bytesfree = 0` and returns SUCCESS -- *a silent `0.0`, which is the
quiet version of the same failure.* The other two are not ours: the
`strpos()/substr(): Passing null` deprecations are Phoronix's own code
not guarding a phodevi probe that read a Linux `/proc` path, and
`process exceeds 100 file descriptors` occurs nowhere under `sys/src`
-- it is the kernel growing an fd table, a notice and not a limit.
***AND THE SECOND ONE WAS EVERY MULTIPLICATION.***
`zend_multiply.h:135`'s fallback arm -- the one this port takes --
declared the product `long`, which is 64 bits on LP64 and **32
here**, so any product over 2**32 was truncated, the overflow check
fired on an overflow that had not happened, and PHP returned a
FLOAT: `2000000 * 2000000` was `float(4.0E+12)`. *Every other arm in
that file is guarded by `SIZEOF_LONG == SIZEOF_ZEND_LONG`; that one
assumes it.* Found sideways, because php compiles unary minus as
`(-1) * x` -- **the smoke test covered `+`, `-`, `max`, `strlen` and
`str_repeat` and not `*`**, and a test with five operators and not
the sixth catches the sixth only by luck. Section 3b asks directly
now, with two cases a never-report-overflow fix would fail.
***THE ONE BEFORE IT WAS `exit()`, AND IT WAS kencc's 32-BIT
`sizeof`***: `zend_object_properties_size` is `sizeof(zval) * (count -
1)` with count 0, which C makes 2**64-16 and kencc makes 4294967280 by
multiplying in 32 bits and zero-extending -- so every `exit()` asked
for 4GB and died. *A script with no `exit()` was always clean*, which
is the one-command bisect that found it (`php_cli.c:1318` returns
before `module_started` is set), and `acid`'s `src(pc)` named the line
the round before. Fixed locally in php; **the compiler deviation is
recorded and not taken**, see the invariant above. **`php -v` then FAULTED at exit and the cause
is a platform consequence**: `ZEND_EXTENSIONS_SUPPORT` is 0 without
dlopen (`zend_portability.h:200`), so `zend_extension_startup`'s body
is compiled out and **no zend_extension's startup ever runs here** --
while opcache's MSHUTDOWN is an ordinary MODULE shutdown, gated by
nothing, and destroys globals its ctor never built:
`zend_string_free(NULL)`, `GC_FLAGS` reading offset 4, which is what
`fault read addr=0x4` said. Guarded, as the next line of the same
function and `zend_accel_blacklist_shutdown` already are; upstream's,
and the second upstream php bug this campaign.
***THE DIAGNOSIS COST ONE COMMAND AND NO REBUILD***: `php -h` returns
before `module_started`/`sapi_started` are set (`php_cli.c:1318`
against `:1337`/`:1359`), so it runs `exit()` and neither shutdown --
it exits clean, which cleared libap's teardown and left two functions
standing where nine calls had been candidates. Then `acid 6.out` and
`src(pc)` named `zend_string.h:401` outright. *A CLI with an early
exit path is a bisect someone else already wrote.*
**Also `mk install` could not copy the binary**: `mkone`'s rule is
`cp $prereq $BIN/$TARG` and nothing set `BIN`, which in rc is a null
list in a concatenation rather than an empty string -- every other
APE command mkfile assigns it, and nothing could notice until a link
succeeded.
**ALL 515 TRANSLATION UNITS COMPILE**, measured on the HOST. 8.5.12, vendored at
`sys/src/external/php`; `--compile` answers `compiled 515, errors 0,
missing 0` and **`--undefined` says the program wants 283 symbols
from outside php, every one of which libap has** (273 the sweep
names outright; ten it misreports because they are assembly or DATA,
each opened by hand). **So the link is PREDICTED to succeed and has
not been run**, and the refutation condition is a name outside those
283 — which is what a newly reached `static inline` would be.
***`mk install` DID reach `6l` and named four***: `_volatile__`, from
`__asm__ __volatile__("")`, which kencc lexed as a function call
because it knew `__asm__` and not GNU's qualifiers (50 vendored files
use that spelling, and the two-line test for it found
`__extension__` eating the next character); and three lexbor
`lxb_dom_collection_*`, because **kencc emits an unused `static
inline` where gcc at -O2 discards it**, so a header-only helper
calling into a file upstream's `config.m4` does not list is a link
error here and silence there. Both fixed.
**The first sweep returned EIGHT errors in six files and all six were
fixed without a VM round trip** — three of them kencc's (a pointer
assigned to a `bool`; `bool visible;` declaring nothing, because
`indeclname` had every type specifier but `LBOOL`; and the
`__attribute__`/`__asm__` paren scanner counting delimiters INSIDE
string literals, which ate php's 1680-line inlined gdb script), three
APE headers' (no BSD `timeval` macros, five missing `syslog`
facilities, no `<arpa/nameser_compat.h>`), one php's (`void *`
arithmetic) and one the `config.h`'s (`HAVE_GETHOSTBYNAME_R` yes with
every arity no). ***And the nameser fix uncovered that `<resolv.h>`
had been defining the same sixteen constants itself*** — two
definitions with nothing making them agree, invisible until one TU
included both.
**508 objects with `--disable-all`**, derived from a real configure run
on the host rather than guessed, and `ext/lexbor` is 186 of them —
*`--disable-all` does not mean a small build in 8.5*. **Three things
are free and were checked rather than assumed**: the generated
parsers, scanners and the 4.2MB `zend_vm_execute.h` are all in the
tarball, so no bison, no re2c and *no bootstrap PHP* — the gap
`miniperl` has; that file is dispatch-kind AGNOSTIC, so
`ZEND_VM_KIND_CALL` falls out of `zend_vm_opcodes.h:40` by itself with
no computed gotos and no global register variables; and
`zend_portability.h` `#define`s `__has_attribute`/`__has_builtin`/
`__has_feature` to 0 when absent, so every GCC-ism takes its portable
arm and the atomics fall to a plain `volatile` implementation plus a
`#warning` — **which kencc's cpp has**, at WARNING and not FATAL
(`cpp/nlist.c:38`, `cpp.c:278`). *A first grep of the wrong two files
said it did not.*
**`main/php_config.h` is 2239 lines, 169 of them a `HAVE_*` define**,
and that is an INVENTORY of questions rather than a set of answers —
clisp's `mprotect` rule: a working configure would get this machine
wrong. `apfunc-sweep.py` answers 106 of them mechanically: **69
defined, 4 declared-only, 33 absent**. ***And the absent list must not
be read at face value***: most of its entries are not functions, and
two are the opposite of what it says — `HAVE_TM_ZONE` and
`HAVE_ST_BLOCKS` are both YES, `struct tm` and `struct stat` having
those members. *A sweep over function names, asked about a struct
field, answers `absent` confidently.*
**What can still stop it, in order**: (1) fibers — **CLOSED and
MEASURED**: `zend_fibers.c` is unconditional and wants either
boost.context's GAS assembly or `<ucontext.h>`, and APExp now has the
second (`lib/ap/arch/amd64/ucontext.s` + `makecontext.c`), with
`ucontext-test` at **0 failures on the VM**. amd64 only; the other ten
follow the same shape when wanted. *php has not been pointed at it
yet* — that is `ZEND_FIBER_UCONTEXT` in the `config.h`.
`docs/notes/libap.md` has the two bugs it cost, both of them
`long`-width and both invisible to the host check.
(2) **`ext/opcache` is mandatory in 8.5** — there is no
`--disable-opcache`, only `--disable-opcache-jit`, which is what drops
the 13-file `jit/ir` code generator; opcache only has to COMPILE, since
`opcache.enable_cli` is off by default, and all three of its shared
memory macros must be answered NO — *`shm_open` answering success with
a file in `/tmp` over a per-process `mmap` is `HAVE_WORKING_MPROTECT`
in its exact shape.* (3) the Zend allocator's memory, which is
**CLOSED**: the partial `munmap` is fixed and both trims are measured
to survive on the VM, and the segment-slot ceiling that would have
capped the Zend heap at about 10MB is gone with `SEG_THRESHOLD` at
64MB. *The alignment question answered no — 0 of 8 — so the trims do
run; they just work now.*
**No extension in the first build**, whatever its library's state.
***AND THE PHORONIX CRASH IS libap's `posix_spawn`, LOCALISED BUT NOT
EXPLAINED.*** `php-smoke.php` is **0 failures** now (the zip block
included, so `P_tmpdir` reached php), yet `system-info` still ends
with two php processes dead -- and `acid` puts both in
`lib/ap/process/posix_spawn.c`, a GP violation at `:461` and a stack
exception at `:133`. **`FA_FCHDIR` is 4 and php never adds it**, so
`a->op` came out of something that is not a `Faction`. *Four readings
refuted four candidates and none found it*, including the obvious
shared-memory race -- `fork()` is `RFENVG|RFFDG|RFPROC` with no
`RFMEM`. `posix-spawn-test`'s `test_proc_open_loop` reproduces php's
call sequence 200 times; 0 on glibc **and 200 of 200 on the VM**, so
the suspect moves to php's own heap -- *a narrowing, not a clearing*. **And `ZEND_CHECK_STACK_LIMIT` is
neither confirmed nor refuted by this**: it guards the PHP VM, and a
C recursion never reaches the check.

- **libwebp 1.6.0** — **125 files, 0 errors, installed as one archive**
  (`lib/webp`), with the public headers committed to
  `sys/include/ape/webp` and `sys/include/ape/sharpyuv` and ONE
  `#pragma lib` in `types.h`, which every other public header
  includes. 55 of the 125 are SIMD files that compile to nothing,
  which is upstream's arrangement for a target without SIMD.
  **It confirmed the cpp pp-number fix** — `src/dsp/lossless.c:611` is
  `IN##0_C`, plain C rather than SIMD-gated — ***but what it FOUND was
  `__asm__`***: `BSwap32`/`BSwap64`/`GetCPUInfo`/`xgetbv` are GNU
  extended asm gated on ARCHITECTURE alone, APExp defines
  `__x86_64__`, and kencc swallowed them and returned uninitialised
  stack. 14 occurrences, 7 TUs, every one silently wrong; see
  `asmout-probe` above. **Not wired to gd yet, on purpose** — gd's
  `HAVE_LIBWEBP` is still no, so this is one change to attribute
  rather than two, and enabling it compiles gd's webp code for the
  first time.

**Queued**: **tkdesk** gets its mkfile in `sys/src/ape/app` and is **not
built by default**, being a proof-of-concept rather than part of APExp.
(`tkblt` was dropped: 3.2 is C++ with namespaces, and tkdesk never needed
it — it ships its own BLT subset in C.)

### perl

`sys/src/ape/lib/perl` builds `libperl.a`; `sys/src/ape/cmd/perl` builds
`miniperl`, uses it to generate `perlmain.c`, links `perl`, and installs
the module library into `sys/lib/perl` (config.h's `PRIVLIB`).

Working: the interpreter runs, module loading works, and
`ExtUtils::Miniperl` generates `perlmain.c`.

**No XS extensions.** Plan 9 has no dlopen, so `usedl` is empty, `dlsrc`
is `dl_none.xs`, `xs_init` has an empty body, and only the pure-perl
`dist/` and `cpan/` trees are installed — the fourteen with a `.xs` are
deliberately left out, listed in the mkfile. *A `.pm` that dies in
`XSLoader` is worse than one that is absent.* PathTools is the exception.

**`Config.pm` is hand-maintained**, at `sys/src/ape/cmd/perl/Config.pm`,
and is the companion to the hand-answered
`sys/src/external/perl/config.h` — the two have to be kept in step.

*Getting perl to run at all turned up four bugs and only one was perl's;
three of them were silent. The set is worth reading as a set, in
`docs/notes/ports.md`.*

## The detailed notes

**This file is read in full at the start of every session, so it is kept
short on purpose.** The history -- every bug, what it cost, and how it was
found -- lives under `docs/notes/`, one file per area. Read the one that
covers what you are about to touch; do not re-derive from scratch.

| file | what is in it |
|---|---|
| `docs/notes/kencc.md` | the Plan 9 compilers: every patch to `cc`, `[1-9]c`, `[1-9]l` and `cpp`, C99/C11/C23 status, and the silent code-generation bugs (the 6c spill, the sign of zero, hex floats, `bool`, mixed-signedness `op=`) |
| `docs/notes/libap.md` | `sys/src/ape/lib/ap/` by directory: locale, math, malloc, thread, signal, process, aio |
| `docs/notes/invariants.md` | the traps that bite silently: ABI widths, variadic sentinels, missing prototypes, `free()`'s contract, amd64 setjmp/longjmp, the FP environment, header search order, and the stdio bugs found through flex |
| `docs/notes/tk-plan9.md` | the RETIRED `sys/src/external/tk/plan9/` backend and Tk's own suite, runs 1 to 16. Also the `HFILES` trap and the gcc syntax check, which apply tree-wide |
| `docs/notes/vts.md` | the VT emulator and its two clients: what `vtwin` and `vts-attach` are, why the missing piece is inside `vts/session.c`, and the order of work |
| `docs/notes/tcl-suite.md` | Tcl's suite: the allocator, sockets and the missing loopback, `shutdown()`, `listen()`, `select()` and `ap/plan9/_buf.c`, `fd_set`, the `chan-io` hangs, the per-name baselines (43, then 42), and itcl |
| `docs/notes/bash.md` | the bash campaign: the allocation storm and the twelve instrument faults it cost, the fourteen `config.h` features, printf, strftime, strtoull, strerror, dup, readdir, and the per-file state of its suite |
| `docs/notes/edg.md` | EDG's C++ front end: the target description, the link model, the `auto` grammar bug, the entry point, the folded `offsetof`, and the two bit-field rules it flushed out of kencc |
| `docs/notes/ports.md` | one section per package — cfront, bacon, muon, go, chicken, perl, GNU tar — what each took to build and what the breakage turned out to be about |
| `docs/notes/php.md` | the php 8.5.12 survey: the 508-object file list derived from upstream's own configure, why CALL dispatch falls out by itself, the `config.h` inventory and what `apfunc-sweep` answers of it, and the three things that can still stop it |
| `docs/notes/instruments.md` | every test, probe, sweep, model and cross-check: what it came from, what it cost, and which of them turned out to be the visible fault |

Two more under `docs/`, which are surveys rather than history:
`posix-coverage.md` (what of POSIX/musl is present, missing or stubbed,
compared file by file against musl's `src/`) and
`compiler-improvements.md` (the state of the Plan 9 C compilers and what
is still open). `docs/releases/` holds the release notes.

**`docs/releases/0.6.md` carries the OPEN-BUG INVENTORY**, and it is the
one place the recorded-not-fixed items are gathered rather than scattered
through this file at the point each was found. Its *Known limitations* is
sorted into platform limits (not bugs and not fixable here), compiler,
libap, headers, and the ports deliberately out of the default build --
each entry saying what it costs and **whether it has been measured**,
because that distinction is the point of the list. Add to it in the same
round a thing is recorded here.

**When a round finishes, the finding goes in the topic file and only the
one-line consequence comes back here.** That is what keeps this file from
growing back to the 8000 lines it was.

## Method: rules that each cost at least one round

These are distilled from the notes above; each one is a mistake that was
actually made here, most of them more than once. The evidence for each is
in the topic file.

**Reading a log**

- **A log's last line is not where the run stopped.** Four separate
  causes: block buffering; a child whose stdout is a pipe; a marker that
  could not print; and `-verbose t` being off, so only *failures* print
  and the last failure is not the last test.
- **`-verbose t` is what makes "last printed" mean "last started".**
  Without it a log cannot be read for position at all.
- **A fault, a kill and a clean finish all just give the shell prompt
  back.** Hence the completion marker in `tk-runall.tcl` and
  `tcl-runall.tcl`; check for it before reading any total.
- **A marker says the run reached the end, not that it was the run you
  asked for.** Read the `Total` line beside it.
- **A NAME absent from a list is not a measurement until you have
  checked that the name could ever have been present.** An absence has
  at least two explanations -- the thing passed, or it was never called
  that -- and only one of them is a result. `socket_inet.test` was
  recorded as having "left the failing-file list" and offered as the
  behavioural confirmation of `-J`; **there is no such file**, the
  names are generated inside `socket.test` by a `foreach {af ...}`
  loop, and `socket_inet`'s four failures never moved. One `ls` would
  have cleared it.
- **And check the log's own `Tests ended at` line before reading
  anything from it.** A copied file that was never committed leaves the
  previous run in place, and a stale log reads exactly like a real one.
  It happened: a suite log was fetched, opened and nearly analysed while
  being byte-identical to the frozen run three rounds earlier. Same
  family as the libap mark -- *anything measured from outside the source
  in front of you should say where it came from.*
- **A constraint says what a test *needs*; only the log says whether it
  ran.** Three tests were written off for three rounds on a constraint
  line while `---- chan-io-41.7 start` sat in the log.
- **A crash or freeze after test N is evidence about N only if nothing
  between N and the stop could have armed it.**
- **Compare runs per file, never by total.** A total cannot tell "nine
  fixed" from "fifteen fixed and six broken"; diff the failing test
  *names*.
- **A rising failure count after new tests become runnable is newly
  *measured*, not newly broken.**
- **And its coin's other face: a test that newly FAILS may be one that
  was passing for the wrong reason.** Before blaming the change in hand,
  read what the test asserts and ask whether anything else in its file
  moved. `socket_inet-5.1` wants a port bind refused, and a leftover
  listener had been refusing it.

**Before believing a result**

- **A measurement of a build that does not contain the change measures
  nothing.** Three instances, two of which nearly reversed a correct
  decision. `git merge-base --is-ancestor <fix> origin/main` before
  reading anything, and number the sections of a hand-built test so the
  output says which source ran.
- **And its opposite face: a build that DOES contain the change cannot
  tell you the change was needed.** A green run looks the same for a fix
  that was necessary and one that was not. To ask *that*, replicate the
  old code beside the new -- which is usually cheaper than a rebuild.
- **When a run comes back green, ask what the new case would have
  printed and look for it.** A test that could not run is
  indistinguishable from one that passed.
- **A fix that demonstrably changed the output has still not been shown
  to fix the test.** Two of `env-2.1`'s three unwanted lines went away
  and not one count moved: a test comparing exactly does not care how
  much of the difference is left. Count what remains before calling a
  cluster closed.
- **A check that cannot fail is not a check** -- and its twin, a check
  that can PASS for the wrong reason, and its other twin, a check whose
  *negative* result has two explanations.
- **A test that draws its own conclusion must do the arithmetic the
  reader would**, or it reports a refutation where there is a
  confirmation.

**Diagnosing**

- **Ask the harness which test before reasoning about which mechanism.**
  Five times a confident mechanism was wrong and one printed
  intermediate settled it in a single run.
- **Print what the machine says rather than what the code implies.** The
  missing loopback, the announce spelling and the `fd_set` width were all
  settled that way after rounds of reasoning went the wrong way.
- **...but `errstr` is only trustworthy when the errno came FROM a
  system call.** It is per-process and sticky, so when libap sets errno
  itself (`EINPROGRESS`, `EALREADY`, `ENOTSOCK`) the Plan 9 string
  beside it is left over from something else -- `asyncconnect-test`
  printed `file does not exist: '/proc/25180'` next to a perfectly
  correct EINPROGRESS.
- **An asynchronous call returning 0 says it was ACCEPTED, not done.**
  `kill()` posts a note; the target dies later and its descriptors close
  later still. A closed listener's port stayed held for exactly that
  reason, and the fix was a wait, not a different approach.
- **Predict the OBSERVATION, never the conclusion.** "Kill succeeds and
  the port is held -> therefore revert" smuggled a mechanism into what
  looked like a reading rule, and nearly threw away a working fix on the
  strength of my own earlier sentence.
- **A grep hit is a name, not an implementation.** Open the function.
- **When a constant is wrong, grep for EVERY definition of it.**
  `PATH_MAX` had two, and the second was in a file the first one
  includes at its own last line.
- **Replicate the code in the tree, line by line, not the code you
  remember.** A probe written from a recollection of `DoCopyFile`
  skipped its `unlink(dst)` and so reported 0 failures for a copy that
  did not work -- a probe that skips a call cannot clear it.
- **Plan 9 has `ratrace`**, and it names a failing system call outright
  where elimination takes rounds. It found the `utime()` return-value
  bug in one run, after six readings of the source had chased an errno
  the failing call never set.
- **Read what a test *compares*, not what it mentions.**
- **A fact that contradicts the diagnosis is not a loose end to come
  back to.** `HOME` was missing from a child's environment in the very
  first log, which alone refuted the `/env` leak; it was filed as an
  anomaly and four more source files were read looking for what had
  hidden it. Nothing had.
- **A flag one letter from another flag is checked, not recalled**, and
  a comment restating what a call does is a claim like any other.
  `RFCENVG` was read as "copy the group" from a comment I had written
  myself, and a committed change rested on it.
- **Every case expected to return must come before every case expected to
  hang**, in file order, each behind a flushed marker naming the
  statement about to run.
- **A freeze and a timeout are different evidence**: a timeout proves the
  event loop still ran, a freeze proves the process is blocked in a call.
- **Blocked and spinning are different bugs**: constant *light* CPU is a
  wait, a pinned core is a loop.
- **Read the `ps` STATES before taking a stack.** Seven `tcltest`
  processes and not one in `Sleep` said the timer process was missing,
  a round before `acid` said the same thing -- and a live timer sits in
  `_SLEEP(mux->waittime)`.
- **A stack's ARGUMENTS can refute the mechanism you predicted for the
  line you predicted.** `select` was blocked exactly where expected, and
  `timeout != 0`, `t = 200` in the same frame showed the reason was the
  opposite of the one argued.
- ***BUT `acid`'s `lstk()` MISREADS ARGUMENTS IN AN APExp amd64 BINARY,
  AND THE FIRST ONE IS ALWAYS GARBAGE.*** kencc's amd64 `REGARG` is
  `D_BP` (`6c/6.out.h:811`), so the first argument is passed in a
  REGISTER and the caller never writes `0(SP)` -- but `acid` reads every
  parameter from the frame, so **parameter one is whatever stale bytes
  are in that slot**. It cost a round here: `funcall(...,fun=0x41d5b0)`
  was read as a function object that had lost its type tag, and the
  caller's own code is `MOVQ $subr_tab_data+281474976722416(SB),BP` --
  the tag is there, in a register, and `0x41d5b0` was leftover stack.
  **The tell is beside it**: a 4-byte parameter comes back as eight,
  `args_on_stack=0x7fff00000004` and `errtype=0x18e4c1f50000000e`, two
  32-bit values read as one. *So in any acid stack here, trust the CALL
  CHAIN and the `regs()` dump, and treat `lstk()`'s values as a hint.*
  `regs()` is reliable, and **BP holds argument one at a function's
  entry**, which is how the clisp GC crash was read correctly.
- **A bisect that narrows to nothing is evidence** -- of a cumulative
  cause -- not a failed bisect.
- **When upstream does something from an event, ask what the event costs
  in time before reimplementing it as a call**, and the reverse. Copying
  upstream's mechanism is not copying its timing.
- **A fix that makes a process reach code it never reached before can
  expose anything on that path.**

**Writing the code**

- **A stub that answers "failure" is not the same as one that answers
  "nothing to do"**, and a stub that does nothing is not the same as a
  platform with nothing to do. This family (`XLoadFont`, `wm title`,
  `testembed`, `TkUnixSetMenubar`, `shutdown`, an errno naming the wrong
  category) is the single most common bug in this tree.
- **A platform having nothing to *display* is no reason for a value not
  to read back.**
- **The condition is not the operating system, it is that there is no X
  server** -- so `PLAN9` belongs in upstream's own `_WIN32 || MAC_OSX_TK`
  lists, not in a forked copy of a generic file.
- **Do not invent semantics to make a test pass.** No `bind()` fallback
  to `*`, no error on an empty `/dev/snarf`, no unmapping of
  descendants, no fabricated install paths.
- **When a struct is recycled, reset every field that means something**,
  not just the ones about the data.
- **A table keyed on a descriptor NUMBER needs invalidating when the
  number is retired, and there is no single place that happens.**
  `dup2()` and raw `_CLOSE()` retire one without going through
  `close()`. Key on something the file itself carries (`dev`/`ino`), or
  a stale entry will be believed -- one SIGKILL'd the wrong process and
  froze a suite.
- **Append to a shared global struct, never insert** -- and see the
  `HFILES` rule below.
- **Err towards more damage** when repairing pixels: too much costs a
  repaint, too little cannot be corrected.

**Build system**

- **A header not in `HFILES` is a header `mk` does not rebuild for.** A
  logically inert change followed by broad, unattributable breakage is a
  layout problem; ask which objects were actually recompiled.
- **A binary that `clean` removes and `install` does not rebuild is a
  measurement waiting to be lost.** `cmd/tclsh/tcltest` and
  `cmd/wish/tktest` were both `V:` targets reachable from nothing while
  each mkfile's `CLEANFILES`/`clean:V:` names them, so `mk distclean`
  deleted them and the next suite run used the ordinary shell -- where
  Tcl's suite skips 5317 extra tests and reports **27 FEWER
  failures**. Grep a mkfile's clean rule against what `install`
  actually builds; in Plan 9 mk every `V:` rule for a target runs, so
  `install:V: <thing>` costs one line.
- **A subdirectory called `test` is a mk directory, whether or not it
  has an mkfile.** `mkone`, `mkmany`, `mkelf`, `mkelves`, `mklib` and
  `mksyslib` all carry `test -d ./test && @{cd test && mk $MKFLAGS
  clean}` and the matching `test:QV:`. `cmd2/vts/test` had the name and
  no mkfile, so `mk distclean` stopped there -- and because mk
  propagates the failure up through every enclosing directory, **one
  missing file failed the whole tree's distclean**. The sweep (a `test`
  dir beside an mkfile, without one of its own) found exactly that one.
- **`farith: double fp to single fp overflow` while building
  `sys/src/cmd` means the HOST's `6l`, not APExp's, and there is
  NOTHING TO FIX.** It comes with `ctime:` on the next line, out of
  `ieeedtof` in `*l/obj.c`, and `sys/src/cmd/ki` is byte-identical to
  upstream -- *the input is not the variable, the linker is*. APExp's
  own `-0.0` guard is committed in **all ten** linkers
  (`(e->h & ~0x80000000L) == 0`), so ours cannot print it. **The same
  directory builds inside a working `apexp-sh`**; `docs/notes/kencc.md`
  files it under *A free control for the `ieeedtof` -0.0 fix*, which is
  not a heading anyone hunting the error would look under, which is why
  it is repeated here. *Check which `6l` answers before reading
  anything into it*, and see the bind rule immediately below for how a
  window quietly acquires the host's.
- **A command name inside `apexp-sh` is whatever the UNION resolves it
  to, and Plan 9's own flags are the ones most likely to be missing.**
  `cmd/php/mkfile` used `` `{basename -d $target} `` -- the Plan 9
  idiom for a dirname -- and got `basename: invalid option -- d`,
  because the union puts APExp's `/bin` first and that `basename` is
  **GNU coreutils'**. *mk then reported the failure of the compile,
  not of the `mkdir`*, so the message named the victim again. Same
  family as "check which `6l` answers". A recipe that needs a Plan 9
  flag should not assume it is reachable; the php mkfile dropped the
  external command entirely and uses a static directory list.
- **`rm -rf` on a directory something has BOUND does not unbind it.**
  The bind still names the removed directory, a recreated one has a new
  qid, and the union component silently falls through to whatever is
  next. That is why `distclean` empties `./$arch/bin` and `./$arch/lib`
  instead of removing them, and why a fresh `apexp-sh` fixes a build
  that suddenly cannot compile `bool`.
- **An ABI change needs `mk distclean` before `mk install`**; no mkfile
  here lists a system header as a dependency. **The same goes for a
  library change that has to reach an existing binary**: `mk install`
  rebuilds `libap.a` without relinking programs already built against
  it, so a libap fix can sit unused for rounds. Prefer `distclean` to
  `nuke` (see the Build System section).
- **A symbol `_apemain` references is in EVERY APE binary, and so is
  the whole OBJECT that defines it.** `plan9/callmain.c` names exactly
  two, `_envsetup` and `_malloc_watchinit` -- and while the second
  lived in `malloc/malloc.c`, that reference pulled libap's ALLOCATOR
  into every program in the tree. **f2c supplies its own `malloc`**
  (upstream's optional replacement, off by default in `makefile.u`, on
  in `mkfile.plan9`) and stopped linking: `redefinition: malloc`. So an
  object on that path must define nothing a program might reasonably
  replace; the watchdog's state and init are in `malloc/mallocwatch.c`
  for that reason alone. *The dependency has to run malloc.$O ->
  mallocwatch.$O and never back.*
- **And only `mk distclean` could ever have shown it.** `mk install`
  rebuilds `libap.a` without relinking existing binaries, so a libap
  change that breaks a LINK sits invisible until something forces the
  relink -- rounds later, with nothing nearby to blame. *The rule that
  a library fix can sit unused for rounds has a second edge: so can a
  library BREAKAGE.*
- **RENAMING a source file in a library directory leaves its OBJECT in
  the archive, and `clean` does not remove it.** `mksyslib`'s `clean`
  is `rm -f *.[$OS] ...`, which touches the directory and never
  `$LIB`; only `nuke` removes the archive, and `ar vu` replaces
  members by NAME, so an object whose source no longer exists is
  simply never revisited. *Renaming `mcontext.s` to `ucontext.s` left
  `mcontext.6` defining `_ctxreturn` beside the new `ucontext.6`
  defining it too*, and the next build said `duplicate text symbol:
  _ctxreturn`. **The loud case is the lucky one**: when the stale
  object does NOT collide, its code stays linked into every program
  in the tree for ever with no diagnostic from anyone. One
  `ar d <lib> <stale>.$O` fixes it; `mk distclean` fixes it at the
  cost of a full rebuild. *There is no instrument for "a member of
  `libap.a` whose source is gone" and it would be cheap* -- `ar t`
  against the directory -- but the archive exists only on the VM.
- **Check every object built against a library for the flags that library
  was built with**, not just the ones the linker complained about.
  `nm -g --defined-only x.o | wc -l` is a one-second check.
- **Prefer the link over the patch** when missing symbols live in a file
  the upstream tree already ships.
- **When the library already does the thing you are adding, copy the
  whole idiom, not the call.** `_closebuf` was cited for `SIGKILL`; the
  signal was taken and the loop that waits for the death was left
  behind, which cost two rounds.
- **Put a test binary in the directory whose flags it shares** -- but it
  does not follow that every object in it takes the same flags.
- **A macro's identity includes whether there is white space.** Copy an
  upstream spelling character for character, and guard it; and grep the
  mkfiles for `-D<name>=` before adding a name to an APE header.
- **A hand-answered `config.h` macro whose body is an EXPRESSION over a
  free variable is coupled to the VARIABLE NAME at its expansion site,
  and that site is invisible from the `config.h`.** Almost every
  autoconf macro is a type name or a constant, which is self-contained;
  the exception is a PREDICATE spliced into a function body. clisp's
  `VALID_FILENAME_CHAR` was written here as `(c != '/' && c != '\0')`
  and upstream expands it inside `legal_namebyte (uintB ch)`, giving
  `pathname.d:825 name not declared: c`. ***The warning beside it is
  the tell***: `set and not used: ch`, a parameter reported unused in a
  one-line function that exists to test it, which means the test never
  mentioned it. **Grep for the macro's own name in the package before
  writing its body** -- there was exactly one expansion site. This
  tree hand-maintains four such files (perl, bash, clisp, chicken), so
  the shape can recur; a sweep of clisp's found this the only `#define`
  of that kind.
- **Before adding ANY name to a public APE header, grep `external/`
  for the BARE WORD** -- not for `name(`, not for `extern int name`.
  A public header's blast radius is every package in the tree, and
  `apehdr-sweep` cannot see it: that sweep compiles APE headers
  against each other, while the collision arrives from a package's
  own header. Declaring `reject` in `libnet.h` -- which
  `<sys/socket.h>` includes -- broke flex, whose `flexdef.h:366` has
  `extern int reject;`, a VARIABLE. **A function-shaped grep cannot
  match a variable**, which is the same miss that let `optind`,
  `opterr`, `optarg` and `stdin` through one round earlier.
- **Syntax-check vendored backends on the host with gcc before shipping**
  (the command is in `docs/notes/tk-plan9.md`); gcc is stricter than pcc
  and a round trip to the VM costs a full rebuild.
- **A Tcl list literal has to survive rc first.** `{}` is a block, `()`
  is a list, only `''` quotes.
  ***AND THAT RULE IS NOT ABOUT TCL***, which is how it was filed and
  how it got misread. **rc does NOT word-split a quoted string**, so
  `CDEFS='-D_PLAN9_SOURCE -D_POSIX_SOURCE -D_BSD_EXTENSION'` is ONE
  word, and `pcc $CDEFS` hands cpp a single `-D` argument holding all
  three: `cpp: <cmdarg>:1 Illegal -D or -U argument -D_POSIX_SOURCE
  -D_BSD_EXTENSION`. A list of flags built in a recipe takes `()`, and
  `'-I'^$srcroot^/src` is the way to get ONE word with a path in it.
  *The sh habit is the trap*: there `"$CDEFS"` quotes and bare
  `$CDEFS` splits, so the quoting reflex is backwards for rc. **Not
  swept for and deliberately**: after the two in `cmd/clisp` were
  fixed the shape occurs 0 times in 253 mkfiles, so a standing sweep
  would have no positive control and nothing to find. `rc/bin/ape/
  install:34`'s `*=($1 $2)` is the working precedent for the `()`
  form.
- **And `=` is a SYNTAX CHARACTER in rc**, legal only as an assignment
  at the start of a command or inside quotes. `awk -v name=$name` is
  not an argument, it is a parse error -- `token '=': syntax error` --
  and so is any `key=value` passed to any program. Write
  `'name='^$name`, or build the whole thing by concatenation. This
  cost a round on `fdwatch` *after* the `{}`/`()`/`''` rule above was
  already written down, which is why it is its own line.
  **But rc DOES allow white space around it in an assignment** --
  `LC_ALL = C.UTF-8` in `apexp-sh` is valid and always has been, so
  "no spaces" is a sh rule, not an rc one. A checker written from the
  sh habit flags those eight lines and is wrong.
  ***AND THE SWEEP READS rc SCRIPTS NOW, NOT ONLY MKFILE RECIPES.***
  Its own header named that limit, and the limit then cost a SECOND
  round: `archive-roundtrip`'s `xz -T0 --block-size=65536` answered
  `token '=': syntax error` after section 1 had run, *in a file whose
  header quotes this rule.* **A limit named in a comment is still a
  limit.** A file is taken for rc by its SHEBANG — a directory name
  cannot say it and nor can an extension, this tree's rc scripts
  mostly having none. ***Three lexing gaps the recipe arm never had
  to face, 102 findings of which ~100 were false***: rc's own
  `>[1=2]` redirection, `*=(...)` and `if(! ifs=() ...)` (both legal
  and both the notes' own precedents), and above all **a single quote
  that SPANS LINES**, so every embedded `awk`/`acid` program read as
  rc source. ***And the last fix was an ORDER, not a rule***: comments
  were stripped in a second pass, where rc's lexer drops them BEFORE
  any quote begins — `fdwatch:2`'s `a process's` opened a quote that
  desynchronised the whole file. *Each pass was right and their order
  was the bug.* 0 findings over 8026 lines and 61 scripts; the
  control carries all six legal shapes **and derives its own line
  numbers from the control text**, having twice reported its own
  staleness after the comment above them grew.
  **IT IS MEASURED NOW AND IT IS SWEPT FOR: `sys/lib/tests/rceq-sweep.py`,
  and it GATES.** clisp's `if (test $name = lispbibl)` answered
  `/rc/lib/rcmain:24 *eval*:4: token '=': syntax error` on the VM, which
  closes the question `cmd/clisp/mkfile.runtime` had carried as unmeasured
  -- *there is no rc on the build host*, so until that run the rule was a
  recollection. **Three live breaks and one latent**: both clisp mkfiles,
  the whole `--prefix=`/`--srcdir=` family on its configure line, and
  `lib/ap/mkfile:63`'s `mk objtype=$objtype install`, which sits in an
  `installall:V:` a normal build never reaches -- *an untriggered rule
  gets no diagnostic from anyone*, for the second time after the
  transpiler rules. 693 recipe lines, 0 now, and the control fires.
  **AND mk NAMES THE WRONG LINE**, which is why this is a sweep and not
  a reading: the failure was reported as
  `mk: mkdir -p build-amd64 ...: exit status=rc: syntax error` -- mk
  names a recipe by its FIRST line, and the fault was four lines down in
  a file the message never mentions. *The message names the victim*, a
  third time after the `lock.h` shadow and `cmd/mkfile:96`.
  **`if (cond) NAME=value` IS LEGAL and is the sweep's discriminator**:
  `libc/9syscall/mkfile`'s `if(~ $i seek) j=_seek` is a working
  precedent, so a naive grep reports 16 lines of which 11 are that shape.
  *And the sweep's own first run reported its own comments* -- rc treats
  `#` as a comment too -- which is the cry-wolf failure caught before it
  shipped. **Its root guard fired on the first run as well**, for
  `ishadow-sweep`'s exact miss: `sys/lib/tests` is THREE levels below the
  root and the file said two.
  **AND IT CAME BACK A SECOND TIME WITH THE SWEEP AT 0, WHICH IS WHY
  THE RULE NOW HAS A SECOND HALF: a comment inside a recipe is rc's,
  not mk's.** `mkfile.rebuild` answered
  `/rc/lib/rcmain:24 *eval*:13: token '=': syntax error` after the
  bare-`=` line had been replaced by `~` -- and **the only `=`
  characters left in that recipe were the two inside the COMMENT that
  explained the fix**, plus one leading assignment rc allows. mk hands a
  recipe to rc verbatim, so every tab-indented `#` line is rc source.
  *Writing the rule down inside the recipe is what broke the recipe.*
  **MEASURED NOW, AND THE COMMENTS WERE INNOCENT: THE CONSTRUCT IS
  `} if not {` ON ONE LINE.** `mk -k all` in
  `sys/lib/tests/mkrecipe-probe` answers `ok 1`, `ok 2`, `ok 3`,
  **case 4 `token if: syntax error`**, `ok 5`, `ok 6` -- so a plain
  recipe comment is fine, *a comment holding a bare `=` is fine*, and
  one holding backquotes and apostrophes is fine. rc wants a command
  separator after the closing brace; `}` followed on the same line by
  `if not` is not one, and the fix is a newline.
  ***SO MY DIAGNOSIS OF `mkfile.rebuild` WAS WRONG AND THE FIX WAS
  RIGHT BY ACCIDENT.*** I read `*eval*:13: token '=': syntax error`,
  found the only `=` left inside a COMMENT, and concluded that mk hands
  comments to rc as source -- then rewrote BOTH clisp mkfiles to remove
  every recipe comment *and* to put `if not` on its own line. The
  second edit is what fixed them. *Two changes in one commit and the
  wrong one got the credit*, which is the plainest form of the rule
  this file already carries about experiments that isolate nothing.
  **The sweep is clean**: `} if not` on one line now appears nowhere in
  the tree but inside the probe itself and inside a comment describing
  it. The clisp mkfiles' comment-free recipes can be relaxed whenever
  anyone wants; they cost nothing and are no longer required by
  anything measured.

**Testing**

- Check a new test against gcc or a Linux `tclsh` *first*: it tells you
  whether the test or the tree is wrong, and it has caught both. It
  caught a *third* thing in `tz-test.c`: that POSIX lets `localtime_r`
  skip the `tzset()` a `localtime` must do, and glibc takes it
  literally. The test asserted otherwise and the library was about to
  match the test.
- **Better still, link the code under test into a host program beside
  the reference implementation.** A test run on glibc passes by asking
  glibc for the answers; it says nothing about your parser until it
  reaches the VM. `tz-xcheck.c` linked `tzone.c` into a glibc program
  and swept 1.4M instants -- two bugs, two recompiles, no rebuilds.
  Applies to anything that is a pure function of its input.
- **Reproduce the CALL the failing code makes, not the outcome it
  wants.** `socket_inet-2.11` wants a connection accepted and gets there
  through `select()`; a reduction that used a blocking `accept()` passed
  three rounds and proved nothing, because `accept()` reads the pipe
  itself while `select()` goes through a copy process.
- **An instrument built for one question goes where the SECOND question
  can reach it.** `$APEXP_LISTENDEBUG` lived in `_sock_listenpid.c` and
  the next question arrived in `_buf.c`; `plan9/_apdbg.c` now serves
  both. There is always a second question.
- Anything asking about one operating system's own behaviour is a probe,
  not a library rule -- report it, do not assert it.
- Write the prediction down before the run, including what would refute
  it. The honest tally in these notes runs about one in eight for
  mechanisms guessed from code alone.

## Known invariants, one line each

The reasoning for all of these is in `docs/notes/invariants.md`; this is
the index, so that nothing here is a surprise.

- `size_t`/`ssize_t` are 64-bit on amd64 and `long` is not.
- **`fconv.h` must be included BEFORE `<float.h>`**: `float_arch.h`
  defines `IEEE_8087` only under `_RESEARCH_SOURCE`, which fconv.h
  defines just before pulling `<float.h>` -- include them the other way
  round and fconv.h reaches its own deliberate syntax error.
- **amd64 underflow is GRADUAL**: **`main9.s`** loads MXCSR `0x1f80`,
  FTZ and DAZ both clear, so `Sudden_Underflow` is not defined for it
  any more. The other seven architectures still claim it, unchecked.
  **This line used to say `fenv.s` and that was the wrong file** —
  which mattered, because *every* `arch/*/fenv.s` turns out to define
  no symbols at all (see below). The startup load is `main9.s:43` and
  is real; the API is the stub.
- **The fenv API is a STUB on every architecture.** `grep -c '^TEXT'` over
  all six `arch/*/fenv.s` is 0: `as` turned musl's `.globl`/`.type`
  into comments and left a bare `name:`, which Plan 9 asm reads as a
  LOCAL label. `lib/ap/fenv/fenv.c` — musl's fallback for archs with no
  fenv — answers instead, so `fetestexcept()` reports nothing ever
  raised and `fesetround()` does nothing. `fenv.$O` is out of the six
  mkfiles; the entry in 0.6's inventory has the mechanism.
- `sizeof` is 32-bit, so a call with **no prototype in scope** corrupts
  the argument. An argument that arrives half right means a missing
  prototype. **And the RETURN value is the half that bites hardest**:
  an undeclared function returns implicit `int`, so a `char *`, a
  `double`, a `size_t` or a `long long` arrives truncated or
  sign-extended with no diagnostic. `strtoumax` calling `strtoull`
  without `<stdlib.h>` is what made bash print `FFFFFFFF9B3A59A5`;
  `sys/lib/tests/apdecl-sweep.py` sweeps libap for the shape.
  ***AND THE ARGUMENT IS ONLY HALF OF IT: `sizeof` BREAKS ARITHMETIC
  TOO, WITH NO MISSING PROTOTYPE AND NO DIAGNOSTIC.*** C requires
  `sizeof` to yield `size_t`, which is 64 bits here; `cc/com.c:894`
  gives it TULONG, which is 32. So `sizeof(T) * (n - 1)` with `n == 0`
  -- php's `zend_object_properties_size`, ordinary correct C that
  relies on the wraparound -- multiplies in 32 bits and then
  **ZERO-extends**: `SUBL` / `SALL $4` / `MOVLQZX`, 4294967280 where
  gcc gives 2**64-16. **Every `exit()` in every php script then asked
  the allocator for 4GB.**
  ***AND NEGATING IT GIVES A WRONG ADDRESS, WHICH IS THE THIRD SYMPTOM
  AND THE WORST-LOOKING***: `-sizeof(T)` is C's 64-bit
  `0xFFFFFFFFFFFFFFF8`, which as a subscript wraps to `p-8`; kencc
  negates in 32 bits, gets `0xFFFFFFF8` and **ZERO-extends** it, so
  `p[-sizeof(T)]` reads `p + 4294967288`. ocaml's `Tag_val` is that
  macro and `boot/ocamlc` faulted at `addr=0x100b77bc8`, **whose LOW 32
  BITS are exactly the byte it meant to read** -- *that shape is the
  family's signature and is what to recognise, not the arithmetic.*
  Fixed in the package (`[- (intnat) sizeof(value)]`), and ***`hostkencc`
  cannot see any of it***, its `long` being 64 bits, which is that
  harness's own stated limit biting where it was written down.
  ***AND THE FOURTH SYMPTOM PROVED THE FAMILY IS WIDER THAN THE
  PATTERN: `-sizeof` IS ONLY ONE SPELLING.*** A grep for unary minus on
  `sizeof` answered **one occurrence in the whole tree**, so
  `sizeofneg-test.c` was made the guard instead of a sweep -- and the
  NEXT ocaml crash was the same root with no minus sign anywhere near
  `sizeof`: `interp.c:591`'s `accu = env + *pc++ * sizeof(value)`,
  where `opcode_t` is `int32_t` and the operand is NEGATIVE for a
  closure pointing back at an earlier infix block. `int32 * (32-bit
  unsigned)` multiplies in 32 bits, so `-1 * 8` is `0xFFFFFFF8` and
  zero-extends. *The family is "a negative value meets `sizeof` in an
  expression", and a pattern narrow enough to give a clean sweep is
  narrow enough to miss the next member.* **The re-sweep on the wider
  shape is still one site and is measured**: every other product of
  `sizeof` under `byterun` has a count, length, dimension, pointer
  difference or shift width on the other side. Sections **6b and 6c**
  are that spelling and its workaround; the signature held a third
  time, `0x10065a3a8` low 32 bits being `env-8` to the digit.
  The conformant fix is one line and is NOT
  taken, because a 64-bit `sizeof` hands a variadic `%d` eight bytes;
  `docs/notes/kencc.md` has the measurement, the trade and the control
  set to run if anyone takes it.
- A variadic sentinel must be a pointer, never `0`.
- **An enum-typed bit-field is SIGNED under kencc** (every enum is the
  shared `int` type) and unsigned under gcc when no enumerator is
  negative, so `E f : 3` over 0..7 reads 4..7 back negative. It was
  QuickTS's every-script `abort()`; declare such a field `uint8_t`.
- `free()` needs exactly the pointer `malloc()` returned.
- `longjmp` must never write to the stack; `main9.s` must use only
  caller-saved registers.
- Any startup path bypassing `main9.s` must set the POSIX FP environment.
- `/$objtype/include/ape` is searched **before** `/sys/include/ape`, so
  stock APE's per-architecture `float.h`, `stdarg.h` and `stdint.h`
  shadow this tree unless a real file shadows them back.
- Adding an entry to `_errno.c`'s table changes control flow, because
  `bind()` gates its fallback on `EPLAN9`.
- `RFCENVG`, `RFCNAMEG` and `RFCFDG` create **empty** groups; the `C` is
  *clear*. `RFENVG`, `RFNAMEG` and `RFFDG` are the ones that copy. So
  `execve` has no environment at all after its first line.
- **A THREAD DOES NOT SHARE THE CREATOR'S STACK**, measured
  (`pthread-stack-test`): `pthread_create` rforks `RFMEM`, which
  shares data, bss and the heap, while `dupseg()` gives `SG_STACK` a
  NEW segment whatever RFMEM says. POSIX requires the whole address
  space, so **`&local` is the one kind of address that silently means
  a different object in the two threads** -- and handing a worker
  `&result` is the ordinary way to get an answer out of one. The
  symptom is a value that keeps its initial contents with no error
  from anywhere: lz4's `lastStatus` stayed 1 and its `filesize` stayed
  0 while the decompressed bytes were perfect. *Nothing diagnoses
  this; sections 1 and 2 of the test are the controls that make the
  stack the finding rather than "threads are broken".* Fixing it means
  every thread INCLUDING main running on a stack allocated from the
  shared segment; in 0.6's inventory, not attempted.
- **NATIVE kencc rounds EVERY struct's size up to 8, and aligns a
  nested struct member to 8 too** (`6c/swt.c`'s `align()`, cases
  `Asu2` and `Ael1`), so `sizeof(struct{char a[500];})` is **504**.
  Field offsets are still right, so a `memcpy` into a local is fine --
  **what breaks is `sizeof` used as a STRIDE or a LENGTH**: `p + 1` on
  a pointer to the type, or writing it as an on-disk record. This made
  `union block` 520 and every archive GNU tar wrote malformed.
  `#pragma pack on`/`off` is the per-struct override (both cases read
  `packflg`), spelled `on` and not `1`.
  **APE IS NOT ON THAT RULE ANY MORE**: `pcc` passes `-J`
  (`conformalign`, not `-P` -- that is the peephole debug flag) on
  every compile, so tail padding is the struct's own alignment and a
  nested struct member takes its own. `pcc -9` is the way back and is
  for the instruments only; `6c` keeps the 9front rule, which is what
  `cmd2/vts` and `vtwin` need against the host's `libc.a`. The switch
  moves sixteen APE structs, all sockets and locks (`sockaddr_in`
  24 -> 16, `pthread_mutex_t` 56 -> 40) plus `termios` -- **and NOT
  `FILE`, `struct stat`, `DIR`, `jmp_buf` or `fd_set`, which the
  earlier warning here asserted and the acid diff refuted.**
- **kencc's type signatures follow POINTERS into the struct they point
  at**, and 9front's `CFLAGS=-FTVw` turns them on for every native
  build. So a struct that is opaque in a public header and completed in
  one `.c` makes that one file disagree with every other about every
  function that can *reach* it, transitively through members. The fix is
  `#pragma incomplete` on the opaque types; it is read only by
  `signat()`, and completing the struct afterwards does not clear it.
  Fifteen link errors in `libvterm` were this one thing.
- **`FD_BUFFERED`/`FD_BUFFEREDX` are facts about a PROCESS IMAGE, not
  about a descriptor**, and `sfdinit` scrubs them on exec for the same
  reason it scrubs `FD_ISTTY` and `FD_ISREG`. `FD_BUFFEREDX` is poison:
  `read()` and `select()` both answer EIO for it without touching the
  fd.
- **kencc amd64 has NO callee-saved registers, measured.** A host
  `6c -S` on a function that computes three values, calls through a
  function pointer and then uses them spills all three to the stack and
  touches BX and R12-R15 not at all. *So nothing may be kept in a
  register across a call into arbitrary code* — which is why libap's
  `ucontext` puts its bookkeeping pointer on the new stack. `main9.s:7`
  calls R12-R15 "callee-saved REGEXT registers" and both can be true: a
  register the allocator never hands out is trivially preserved.
- **A process gets FIVE spare segment slots, measured twice and the
  second time at 64KB**, so `mmap` cannot be backed by `segattach` in
  general. `mmaptrim-probe` section 0b got 5 at 2MB and 5 at 16MB
  through `mmap`; **section 0c calls `_SEGATTACH` directly and gets 5
  at 64KB**. *Five, over a 256-fold range of sizes and a total of
  320KB* -- so memory and address space are excluded outright, and the
  number is the kernel's rather than the library's. `SEG_THRESHOLD` is
  64MB for that reason and anything below it is `malloc`-backed,
  page-aligned by hand since `malloc` is not. **0c is the one that
  still asks**: every size 0b uses is now under the threshold, so it
  answers 64/64/64 and can only confirm that `mmap` spends no slot.
- `/dev/snarf` is the clipboard and has no concept of ownership.
- Plan 9 has no loopback unless `ip/ipconfig loopback /dev/null 127.1`
  has been run -- and that belongs in the machine's startup, not in
  `apexp-sh`.

## Where things stand

**The campaigns that produced these numbers are in
`docs/notes/tcl-suite.md`, `docs/notes/bash.md`, `docs/notes/vts.md`,
`docs/notes/libap.md` and `docs/notes/ports.md`.** What follows is the
state and the open list; every claim here was measured, and where it was
not the entry says so.

**Tcl's suite**: `Total 68118 Passed 62160 Skipped 5916 Failed 42`, 167
files, marker, exit 0, four minutes — re-measured on the tree that
carries this release's whole ABI move (`-J`, 64-bit `ino_t`/`dev_t`,
`struct stat` 88 → 104). **`Total` and `Skipped` are identical to the
digit** against the 43-failure baseline, so the arithmetic is a
statement about the same population: **one fixed, nothing broken, and
the name is `io-52.22.1`** — one of the eleven unattributed singletons,
and still unattributed, since nothing this round was aimed at it. Both
lists are BY NAME in `docs/notes/tcl-suite.md` with the extraction
command; the log is `tmp/tcl-all.out`. *That a change of this size moved
exactly one test is the result the re-run existed to get.*

**Tk's suite** (*the retired `plan9/` backend's; Tk is on xshim now
and this needs re-measuring*): 97 files, `Total 10027 Passed 8926 Skipped 924 Failed
177`, marker, exit 0 — **restored, and `Failed` is identical to the
pre-regression run.** It had been a white window frozen on `bell.test`,
the first of the 97, and the cause was libap's: `select()`'s new
regular-file arm reported readable *without buffering*, `_dirtostat`
calls rio's `/dev/mouse` regular (every file reached through a 9P mount
is), and `PollP9Events` polls it with a zero timeout and then does a
**blocking read**, so the first poll of the first window never returned.
`_selregular` narrows the predicate by LENGTH and **`devreg-probe`
confirmed the whole mechanism**: `/dev/mouse` and `/dev/cons` come back
`REG size 0 / not ready` while `/dev/winname` and `/dev/snarf`, also
`REG size 0`, come back READABLE — the copy process answering
truthfully for the two that have data and the two that block. The 177's
own share is `focus-6.1`, `geometry-4.7`, `event-9.13`/`9.14` and
`visual-3.1`.
***AND `/dev/cons` ANSWERED `REG`, NOT `chr`***, so `FD_ISTTY` is not
set on a freshly opened one. Not a bug on its own, but it means GNU
grep's "am I writing to the file I am reading" check (`SAME_INODE`
against stdout) now actually RUNS against the terminal instead of being
skipped as a non-regular file. Recorded, not measured.

**bash's suite**: `PASS 49 / REAL 36 / WARNONLY 1` of 86 files, from 0
passing. ~950 of the 1015 remaining differing lines are platform limits —
JOB_CONTROL (no `tcsetpgrp`/`tcgetpgrp`, no foreground process group),
process substitution (`/dev/fd` absent and `/fd` has the wrong semantics
for a child), no dlopen, `/etc` absent, whole-second mtimes, `/dev/tty`,
`mkfifo`, symlinks, hard links, and a `/bin/p` name collision.
**What is NOT attributed is about seven files and ~65 lines**, and that
list is the place for the next bash round to start rather than
re-deriving: `run-invocation` 6 (almost certainly `TRANSLATABLE_STRINGS`,
the capability-present-and-not-declared shape a seventh time),
`run-intl` 5 (`LC_NUMERIC` not taking effect — possibly ours),
`run-posixpat` 15 (every line is expected output ABSENT, which is what a
missing capability looks like), `run-nquote` 16, `run-lastpipe` 14,
`run-heredoc` 8, `run-attr` 2 (a variable marked exported that should not
be), and `wait: usage` in two files.

**vts**: the session works end to end — bash on a real `cons`, raw mode,
readline, tab completion, arrow keys, `$TERM=vt100`, LNM for the `\n`
translation, and no keystroke theft. **The one thing left is a feature
rather than a bug**: `session_init(s, name, 24, 80)` is hardcoded, so a
window that is not 80 wide gets a correct-looking wrong answer.
`cellbuf_resize()` exists and nothing calls it from a window-size path.

**Closed this release, each confirmed behaviourally rather than by a
build completing**: GNU tar (the 520-byte `union block` — reader and
writer were one bug); gnulib's self-recursive `strerror`, which had been
killing every GNU program in the tree; `isblank('\t')` and the bash
allocation storm; `getcwd(NULL,n)`; `mktemp`'s 26 names; `printf`'s
`%td`/`%jd`/`%hhd`/`%F`; fifteen missing `strftime` conversions; 40 wrong
`strerror` entries; `dup`/`dup2`/`F_DUPFD` on a buffered descriptor;
`.`/`..` in `readdir`; collating symbols in `regcomp`; `umask`;
**`st_rdev` being 0 for every file, which made APE's `cmp` compare two
different files in SILENCE** (it believed its own stdout was
`/dev/null`) and made `diff -r` call every pair of special files
identical; **16-bit `ino_t`/`dev_t`**, against a tree of 64799 files;
**`pthread_create` never running the thread it created** — the child
waited on a rendezvous the parent never answered, which was both
archiver hangs; **lz4's decoder returning `invalid frame` on a
perfectly good stream, because a worker thread wrote its completion
status into the CREATOR'S STACK** — `archive-roundtrip` is
`COMPLETE, 0 failure(s)` with the threaded decoder off, and
`pthread-stack-test` says why in its own right; **`fsync` answering
FAILURE, so `xz` deleted every file it wrote**; **a partial `munmap` destroying the whole segment, by two
different routes** — a head trim matched the table on its start address
and detached the segment the caller was about to use, and a tail trim's
interior address fell through to `_SEGDETACH(addr)`, which detaches the
segment that address is in; *the idiom both of those break is how every
POSIX program gets an ALIGNED allocation*, php's Zend allocator
included, and the unknown-address `_SEGDETACH` fallback is gone
deliberately, because destroying a stranger's segment to free a mapping
we are not sure we made is worse than leaking; **`mmap` spending a
SEGMENT SLOT on every mapping over 1MB when a process has only five**
— the prose above the constant already said "Plan9 allows only ~8
segments (NSEG)" and the threshold was set to 1MB anyway, *the limit
known and the constant chosen as though it were not*; 64MB now, which
exposed the deviation it had been hiding, namely that the
`malloc`-backed arm returned a pointer that was **not page-aligned**
as POSIX requires; **`ctime_r` declared in
`<time.h>` and implemented nowhere**, found by `apfunc-sweep.py` while
answering php's `config.h` and already the composition of two functions
that were there — ***and writing a caller for it found `asctime_r`
declared by NO header at all***, defined 120 lines down its own file
and returning implicit `int` to everyone, which `apdecl-sweep.py`
cannot report because it compares a call against a DECLARED return
type and there was none (*the inverse question — what does libap define
that no header declares — has no instrument*); `poll()`'s three POSIX violations and `select()` on a
regular file; itcl's
four `sfbug`s; kencc's `false` keyword, the `L`-suffix width cap, the
wide case label, the compound-literal zero fill, and both bit-field
rules with the static initialiser underneath them; **cpp's missing
hideset INTERSECTION, which stopped a macro expanding inside the body
of any macro whose name was built by `##`** — and the hash-interning
underneath it, which made cpp 27x faster on clisp's biggest file;
**`cc/cc.h`'s `Node.xoffset` being `long`, so `6c` silently dropped the
top half of any address offset above 2^31** — `xcom` folds
`ADD(CONST, ADDR(NAME))' into the NAME, and clisp's `L(name)` puts its
type tag at bit 48, so every CLISP SUBR object arrived untyped.
`vlong` now, with `sconst`'s own 32-bit `v` in `6c`/`8c` beside it
(a wide constant came through as 0 and was called *small*).
***The control is the thing to copy***: a gcc-built host `6c` has a
64-bit `long` and cannot reproduce the fault, so the field was
NARROWED on purpose and the host then printed the VM's answer to the
digit. `tagconst-probe.c` is the five-line case and is a regression
test now; `agree.c` is identical before and after.
***AND IT EXPOSED ITS OWN SECOND HALF, WHICH IS THE PART TO REMEMBER***:
x86-64 has `MOV r64, imm64` and **no `CMP r64, imm64`**, and `6l`'s
`oclass` returned `Yi32` for `$sym+off(SB)` whatever the offset, so
`CMPQ BP,$sym+(1<<50)(SB)` was encoded with `put4`. clisp's `nullp()`
is that shape, so every list looked dotted. *The two bugs CANCELLED* —
while `xoffset` was 32 bits both sides of the comparison were equally
wrong — so fixing the compiler alone moved the failure EARLIER.
`6c`'s `hardconst` now loads such a constant into a register
(**2001 such compares in clisp's 31 TUs, 0 after**) and `6l` returns
`Yi64`, which `MOVQ` can encode and `CMPQ` cannot, so the next one
fails loudly in `asmins` instead of silently.
***AND THE ONE UNDERNEATH BOTH OF THEM IS `reg.c`'s `mkvar`, WHICH
KEYED A VARIABLE ON ITS OFFSET.*** `x+0(SP)` and `x+6(SP)` were two
UNRELATED variables, so an ordinary type pun — write the object, read
part of it through a cast pointer — left the store with no readers and
`regopt` excised it, in either direction and with no diagnostic. **Not
a `REGARG` bug**: a plain local loses its store too, and the amd64
parameter case is only the sharpest form, since `REGARG = D_BP` means
the frame copy exists solely because `cc/pgen.c` spills it. clisp's
`mtypecode(obj)` is `(*((tint*)&(obj)+3))`, so `mconsp` answered "not
a cons" for a slot that provably held one. `varalias()` marks
overlapping accesses in `addrs`; `agree.c` is identical before and
after, which is what says ordinary code does not move. **6c only** —
all ten carry the keying but their `mkvar` signatures differ, so the
other nine are in 0.6's inventory with the mechanism, 8c first.
***AND THE THIRD WIDE-CONSTANT ONE WAS `LEAQ`.*** `6c/cgen.c:346`
folds `(x<<k) + C` into `genmuladd`, an
`LEAQ C(base)(index*2^k)`, and refused only a SMALL `C` — so
`((u64)3<<48) + ((n<<1)+1)` compiled to
`LEAQ 844424930131969(NONE)(BP*2)`, correct arithmetic and **not an
instruction**, which `6l` wrote with `put4`. clisp's
`make_small_read_label` is that shape, so every `#n#` reader label
lost its TYPE TAG and became oint 3. `immconst` guards the fold now,
and `6l`'s `asmandsz` **diags** instead of truncating — *making the
linker loud FIRST is what named the two sites*, and the host count
agrees from the other end: 2 wide `LEAQ` displacements in clisp's 31
TUs before, 0 after. ***AND THE OBJECT WAS MISIDENTIFIED FOR FOUR
ROUNDS***: `#<ADDRESS #x3>` matches `make_small_read_label(1)`'s
arithmetic, so four instruments were built hunting a substitution
failure that never existed. A read label prints `#<READ-LABEL n>`;
`#<ADDRESS ...>` is `pr_machine`, a different type. **An object's
value matching a constructor's arithmetic is not that object — ask
what PRINTS it.**

**The ABI move of this release is `-J`, conforming struct layout, on by
default in `pcc`.** `pcc -9` is the way back and exists for the
instruments only; `6c` keeps the 9front rule, which is what `cmd2/vts`
and `vtwin` need against the host's own `libc.a`. **The measured cost in
the public headers is sockets, locks and `termios`** — `sockaddr_in`
24 -> 16, `pthread_mutex_t` 56 -> 40 — and **not** `FILE`, `struct stat`,
`DIR`, `jmp_buf` or `fd_set`, which the flag's own warning had named and
the acid diff refuted. *The feared cost and the measured cost were
different sizes, and only the probe could have said so.*

**`ino_t` AND `dev_t` ARE 64 BITS NOW, and `struct stat` is 104 bytes
where it was 88** — so this release carries a SECOND ABI change beside
`-J`, and `mk distclean` before `mk install` covers both. They were
`unsigned short`, and `_dirtostat` assigns `st_ino = d->qid.path`: a
64-bit qid truncated to sixteen bits, so two unrelated files were "the
same file" to anything keyed on dev+ino once a server held more than
65536. ***The APExp tree is 64799 files***, about one percent short of
guaranteeing a collision inside itself.
***Widening a typedef only reaches the copies DECLARED with it***:
`include/priv.h`'s `Rock` held `unsigned long dev, inode` — 32 bits
here — and would have gone on truncating. `acidlib`'s `stat` aggregate
was **already stale by several ABIs** (28 bytes, no `st_rdev`) and is
regenerated from the compiler's own `pcc -c -a` output rather than by
hand; it carries no comment explaining that, because **no acid file in
this tree has ever had one** and the syntax cannot be checked here —
the `<termios.h>` glob rule. The reasoning is in `docs/notes/libap.md`.
*Two things it fixes rather than costs*: musl's `<sys/sysmacros.h>`
already assumed a 64-bit `dev_t` and becomes correct untouched, and
perl's hand-maintained `config.h` already declared `ST_INO_SIZE 8` —
the first hand-maintained capability file in this tree that was right
while the library was not.

**Smaller open items**: `strtol`/`strtoul` have the same
one-limit-for-both-signs shape as `strtoll` had, so `strtol(LONG_MIN)`
is likely ERANGE too -- **unmeasurable by cross-check**, because kencc's
`long` is 32-bit and the host's is 64, so the two sides would disagree
about the right answer by construction; untouched for that reason. `unlink()` of a directory reports `EPLAN9`
where POSIX allows EPERM or EISDIR. *(The `strerror(EBADF)` item is
CLOSED -- it was 40 entries, not one; `docs/notes/bash.md`.)*

**Open hazards recorded but not measured**: the lost wakeup in
`select()`'s rendezvous (a copy process reaching EOF before the parent
sets `selwait`). *(The `_closebuf` "kills ten times without waiting"
entry was withdrawn: the loop IS the wait -- it ends when `kill` fails
-- and misreading it is what left `_sock_killlisten` without one.)* *(The third -- a closed `socket -server`
leaving its `listenproc` for ever -- was measured and fixed; see
`docs/notes/tcl-suite.md`. It had sat here unmeasured while it silently
decided the result of two tests.)*
