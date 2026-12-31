# The instruments

Every test, probe, sweep, model and cross-check in `sys/lib/tests` and
`rc/bin`, with what each one came from and what it cost.  `CLAUDE.md`
carries the LIST -- the name of each and the one question it answers --
because that is what you need to pick one; this file carries the
history, because that is what you need before changing one.

**The convention**, repeated here because it governs everything below:
print `PASS`/`FAIL` per case, exit with the number of failures, and open
with a comment saying which bug the test came from and what it cost.
Anything testing a language or library rule should be correct on gcc
too -- checking a new test against gcc first is how you find out whether
the test or the tree is wrong, and it has caught both.


---

## The instruments, one by one

*Moved verbatim out of `CLAUDE.md` when that file
was split for 0.6.  Only the one-line consequence stayed behind there;
this is the whole record, including the wrong turns.*

## Testing

`sys/lib/tests/` holds standalone programs, each built and run by hand:

```
cd sys/lib/tests && pcc -o bool-test bool-test.c && ./bool-test
```

The convention: print `PASS`/`FAIL` per case, exit with the number of
failures, and open with a comment saying which bug the test came from
and what it cost. `tk-childproc-test.tcl` is the exception to the C
convention -- it is a Tcl script, run with `wish`, because the thing it
reproduces is Tk spawning a second Tk. Anything testing a language or library rule should be
correct on gcc too — checking a new test against gcc first is how you
find out whether the test or the tree is wrong, and it has caught both.

Every test named in `docs/notes/` sits here; the ones for kencc
itself are `bool-test.c`, `bitfield-test.c`, `compound-assign-test.c`,
`compound-literal-test.c`, `designated-init-test.c`, `charptr-test.c`,
`rol64-test.c` and `u64float-test.c`, and for libap `locale-test.c`,
`sigset-test.c`, `posix-spawn-test.c`, `limits-test.c`,
`format-arg-test.c`, `unget-pipe-test.c`, `isatty-test.c`,
`execve-env-test.c`, `tz-test.c`, `rename-test.c`, `listenleak-test.c`,
`asyncconnect-test.c`, `nbread-test.c`, `epipe-test.c`,
`ldexp-test.c`, `binfloat-test.c`, `rawmode-test.c`,
`execfail-test.c`, `append-test.c`, `strerror-test.c`,
`sincos-test.c`, `explog-test.c`, `fparith-test.c`,
`float-overflow-test.c`, `malloc-reuse-test.c`,
`socket-server-test.c`, `dup-fdinfo-test.c`, `rmdir-test.c`,
`copyfile-test.c`, `deeppath-test.c`, `bufexec-test.c`,
`mkstemp-test.c`, `printfmod-test.c`, `umask-test.c`,
`dupbuf-test.c`, `dotdir-test.c` and
`stdio-test.c`.
**`ctype-xcheck.c` is a HOST program** like `tz-xcheck.c`: it links
libap's own `_ctype[]` into a glibc program and sweeps **256 values
by 12 classifications**, printing every disagreement. It needs TWO
compiles (the command is in the file) because `ctype.c` wants
APExp's `<ctype.h>` for the `_IS*` bits while the checker wants
glibc's headers, and one `-I` cannot serve both.
**`bash-fdloop-test.sh` is a SHELL script rather than a C program**,
and has to be: it asks whether *bash* leaks a descriptor per fork,
so the thing under test is the shell itself. Run it with
`/bin/bash bash-fdloop-test.sh`; it is correct on glibc too, where
it reports 5 descriptors flat.
**`bash-comsub-test.sh` is the second, and is a BISECT rather than a
test**: ten sections of bash's own `run-all` lines 17-27, each
writing a durable marker to `/tmp/comsub.log` before the statement it
runs, so the log's last line names the statement that did not return.
It asserts nothing and has no failure count -- *read the log, not the
exit status*. All ten return on glibc in 13ms.
**`truefalse-test.c` is the one NATIVE test in this directory** --
`6c`/`6l`, not `pcc` -- and it has to be, because APE's `<stdbool.h>`
`#define`s `true`/`false` to 1 and 0, so an APE build never reaches
kencc's own C23 keywords. *A test here measures the APE dialect; a
bug in the native dialect needs a native test.* The twenty-five `tk-*.tcl` scripts there are Tcl, run
with `wish` -- except `tk-menubar-test.tcl`, which needs `tktest` and
skips itself under `wish`, and `tk-transient-test.tcl`, whose last
section alone does; see `docs/notes/tk-plan9.md`. `tk-runall.tcl` is the harness for
Tk's own suite rather than a test of its own, and `tk-runtest.tcl` runs
a single file from it. `tcl-runall.tcl` is the same thing for Tcl's own
suite, run under `tcltest`; both harnesses exist because a fault, a
kill and a clean finish are indistinguishable from the shell, so a run
without a completion marker cannot be read at all.
`itcl-runall.tcl` is the third, for itcl's 26 `.test` files, and it
**must be run under `itclsh` rather than `tclsh`** -- it says so itself
and reports whether `package require Itcl` worked before running
anything, because a suite failing every test for a missing package and
one failing because the port is broken give the same count.
`tarhdr-probe.c` is a PROBE rather than a test -- it prints a tar
file block by block and asserts nothing; the host reference output to
compare it against is in `docs/notes/libap.md`. `tarblock-probe.c` is
its companion and **must be built with tar's own `-I` flags**, which
are in the file: it measures `sizeof(union block)` against the host's
512, and with a different include order it would measure a different
`tar.h` and say nothing.
`tcl-stdchan-test.tcl` asks what buffering the three standard
channels get, and is a PROBE rather than a rule -- report what it
prints. `tcl-machexp-probe.tcl` is the same kind of thing for
Tcl's own float parser, and needs `$APEXP_STRTOD_DEBUG` set or it
says nothing. **It paid for itself in one run**: it named
`scalbn`'s `2^1023`. `ldexp-test.c` is the regression test that came
out of it, and it walks the WHOLE exponent range because the host
cross-check that had passed `scalbn` used a window that never reached
the broken branch. `tcl-fileevent-test.tcl` is a test rather than a harness -- it runs
under plain `tclsh` and isolates the `chan-io-44.1` and `event-11.5`
hangs, with a timeout on every section so it reports where the suite
would wait; `select-test.c` takes the two bugs it found down to the
`select()` call underneath them.
`tty-xcheck.c` is a host program too: it links `ap/plan9/tty.c`
with counting fakes for open/write/close and asserts the raw/cooked
contract, which is awkward to provoke on a live console. It needs
`-I ttystub`.
`strtod-xcheck.c`, `strtof-xcheck.c` and `dtoa-xcheck.c` are the same
idea for `strtod`, `strtof` and `_dtoa`, and are likewise HOST programs, not Plan 9 tests. The
second checks the two against each other -- the shortest string that
reads back -- which is a real test of both. `tz-xcheck.c` is not a Plan 9 test at all: it links
`lib/ap/time/tzone.c` into a **glibc** program on the build host and
sweeps ~1.4 million instants against `localtime_r`, so libap's own
parser can be checked without a VM round. It found two bugs that way.
That pattern -- link the unit under test into a host program beside the
reference implementation -- is worth reaching for whenever the thing
being written is a pure function of its input.
`strftime-xcheck.c` is the newest of them and needs **two compiles**,
like `ctype-xcheck`: the `-D` that renames libap's `strftime` out of
glibc's way applies to the checker too if both are in one command,
and the sweep then compares libap against itself and reports a clean
number. *Break the unit on purpose and check that the instrument
notices* -- that is what caught it.
**`apdecl-sweep.py` is a host SWEEP rather than a test**: it asks
every `.c` under `lib/ap` whether it calls a non-`int`-returning
function that nothing in its include closure declares -- the missing
prototype invariant in its RETURN-value form. Run it after adding
files to libap; its limits are in its own header and it is a lower
bound.
**`rceq-sweep.py` is a host SWEEP and it GATES**: which mkfile RECIPE
line hands rc a bare `=` that is not a leading assignment, and so
cannot parse. Every hit is a recipe that cannot run -- unlike
`ishadow-sweep`, there is no intent case. Run it after editing any
mkfile recipe; its discriminator (a leading assignment is legal, and
`if (cond) NAME=value` is a working precedent) is what keeps it from
reporting 16 lines of which 11 are fine.
**`execfd-test.sh` is a SHELL script for the `bash-fdloop-test` reason**
-- the thing under test is the shell's own `exec N>file` redirection.
clisp's `configure` printed `line NNNN: 5: Bad file descriptor` on
hundreds of lines, and **autoconf keeps `config.log` on fd 5**, so the
run's closing `C compiler cannot create executables` is downstream of a
lost descriptor rather than a statement about pcc. Sections 1-7
separate a low fd from fd 5, append from truncate, a reopened NUMBER, a
high fd (bash's `move_to_high_fd` territory), `<>` and a child writing
the parent's descriptor; **section 0 is the control**, an ordinary
`> file`, so an all-fail run names the filesystem instead. *Section 5 is
`redir.tests:83` verbatim*, the `exec 6<>` hunk CLAUDE.md records as
having moved for an unidentified reason -- so this asks one question
where there were two.
**ALL EIGHT CAME BACK 0 ON 9front, so the CONSTRUCT IS CLEARED and
three sections were added for the axes that run could not cover.**
8 is a child that forks AND EXECS (where `/env/_fdinfo` has to carry
the descriptor, and where one arrived poisoned before); 9 is the shell
**re-execing ITSELF**, which is literally configure's first act
(`exec $CONFIG_SHELL "$as_myself"`); 10 holds fd 5 across 300 forks and
**reports the iteration it first fails at**, because every other
section runs in a shell that has just started while configure's failure
arrives thousands of lines in, immediately after the kernel's
100/200-descriptor warning. 0 failures on glibc, 11 sections.
**`mkrecipe-probe/mkfile` is a PROBE and is a whole mk DIRECTORY**,
which it has to be: the question is what `mk` hands `rc`, so the
instrument is an mkfile rather than a program. `mk -k all` in it runs
six recipes -- a plain comment, a comment holding a bare `=`, a comment
holding backquotes and apostrophes, `} if not {` on one line, a `#`
inside a quoted sed argument, and a leading assignment inside `@{ }` --
and each prints `ok N` or an rc syntax error. **`-k` is not optional**:
mk stops at the first failing recipe and the point is one run rather
than one round each. **Case 1 is the control** (a plain recipe comment
must work -- `external/perl/plan9/mkfile:88` is one and perl builds)
and **case 5 has a known answer** (`cmd/tar/mkfile:126` echoes a
literal `#ifndef` and tar's header comes out right), so a failure there
says the probe is measuring something other than rc.
**IT ANSWERED IN ONE RUN: 1, 2, 3, 5 and 6 pass and CASE 4 FAILS** --
`} if not {` on one line, `token if: syntax error`. *Comments in
recipes are not the hazard; the brace-if-not is*, and the control
(case 1) and the known answer (case 5) both held, which is what makes
the one failure readable.
**`initzero-test.c` asks whether a compound literal ZEROES the members
its initialiser list leaves out** -- muon's crash, `*sb = (struct
tstr){.flags=..,.buf=..,.cap=..}` with `.len` omitted and then used as
a `memset` length. **Its storage is dirtied with 0xAA first and section
0 checks that the poison arrived**, because against a zero destination
every check passes for the wrong reason. Section 7 is muon's own
reduction and is the one whose failure names a program rather than a
rule. **Section 5 is the CONTROL**: a declaration rather than a
literal, so it exercises `contig()` and must pass under both compilers.
**`clitzero-model.py` is a host MODEL rather than a test**, beside
`sualign-model.py` and for the same reason -- kencc's sources need
Plan 9's `<u.h>`, so the first build of any `cc/` change is the VM's.
It extracts `clitzero()` from `cc/dcl.c` verbatim and asks which BYTES
it stores zero into, over six layouts by seven negative FRAME OFFSETS.
**It has no external oracle**, so its control is a deliberate break: a
copy with the tail loop removed must report a gap. Re-run it after any
edit to that function.
**`strerror-xcheck.py` is the second host SWEEP**, and it is a
script for a reason the other xchecks do not have: **APE's errno
NUMBERS are its own**, so libap's table and glibc's cannot be lined
up by index at all -- only by NAME. It parses `errno.h` and
`strerror.c`, asks glibc for each name, and reports every
disagreement. Re-run it after touching either file; one inserted row
shifts every entry after it and nothing else would say so.
`strtoint-xcheck.c` is the same idea for `strtoll` and `strtoull`,
and needs THREE compiles: libap's prototypes take `char *` where
glibc's take `const char *`, so even a `-D` rename collides with the
header -- it renames the SOURCE with `sed` into a temporary instead.
`strtol`/`strtoul` cannot be swept at all here, because kencc's
`long` is 32-bit and the host's is 64.
`apeabi-probe.c` is a PROBE and is never run: it is compiled TWICE,
`pcc -c -a` and `pcc -9 -c -a`, and the DIFF of the two acid dumps
names every APE struct whose layout `-J` moves. Take it before any
tree-wide rebuild. **Running it prints NOTHING and that is correct** --
the output is the acid dump on stdout, not the program. **It now
carries a BIT-FIELD section too**, for the second axis: there the two
sides are two COMPILERS (HEAD's `pcc` against a patched one) with the
same flags, and the `before` dump must be taken and kept first,
because no flag asks for the old allocation afterwards. The baseline
is committed at `tmp/abi-bf-before.acid`.
**`bfmove-sweep.py` is the companion SWEEP and exists because of the
probe's own limit**: an acid dump covers only the structs its one
translation unit lays out, i.e. the public headers, while the change
reaches every APE compile. It asks which bit-field groups anywhere in
`lib/ap` and `external/` are followed by a member small enough to
share the container's tail -- the only shape that moves. It **gates
nothing**: EDG's 266 hits are the change's purpose, not its cost.
**Its second column is a LOWER bound and its third says by how much.**
`sharer` matches a type NAME, so a package spelling its small types as
TYPEDEFS is invisible to it -- **perl's `op.h:55` is `BASEOP`, eight
`PERL_BITFIELD16` fields followed by `U8 op_flags; U8 op_private;`, and
the 268 did not include it.** *The pointer false positive one round
earlier was the same mistake from the other side: a regex over type
names is not a regex over types, and it can be wrong in both
directions.* A typedef cannot be resolved textually, so there is now an
UNKNOWN column (978 under `external/`) reported rather than counted --
read each hit, since `U32 arena_size` is in it and cannot share a
4-byte tail.
`structalign-test.c` measures `pcc -J`, conforming struct layout, and
**needs three runs** -- gcc, then `pcc -9 -DPLAN9`, the control, which
must FAIL (**30** of its 48 checks -- 22 measured, plus eight for the
SECOND bit-field rule, named in the file), then plain `pcc`, which
must pass. *The middle run is the
control*: a pass under `-J` alone cannot distinguish a working flag
from a compiler that never had the bug. **Section 9 carries nine
bit-field shapes, and the two that must NOT move are the valuable
half** -- `bf_aligned` and `bf_trailing` agree with gcc under both
rules, so either failing means a change did more than share a
container's tail.
**`bitinit-model.py` is a host MODEL with an EXTERNAL ORACLE**, which
the other two models have not got: it runs `cc/dcl.c`'s `gbitagg()`
byte loop over seven shapes and compares with the bytes **gcc** puts
in a real object for the same initialiser. **It tracks a written-mask
and reports OVERLAP**, so it reproduces `6l`'s `multiple
initialization` rather than only the final image -- *a model comparing
only the finished bytes scores the old code as correct*. `--old` is
the control: the replaced code reports 6 of 7 shapes, `ftab`
overlapping at 16/17/18, the bytes the real linker named, with the
no-bit-field shape clean in both modes. `bitinit-test.c` is its
regression test and reads back every member, ordinary ones included.
**`sualign-model.py` is a host MODEL rather than a test**, and exists
because kencc's own sources need Plan 9's `<u.h>`, so the first build
of any `cc/` change is the VM's. It transcribes `sualign()`'s TSTRUCT
arm under both rules and checks it against gcc. **Its control is
`__res_state`**: it must reproduce `tmp/abi-bf-before.acid` -- the
real pcc's real answer -- or it refuses to print anything, since a
transcription that cannot reproduce the known answer is modelling some
other compiler.
`edgtuoff-probe.c` is a PROBE and asks ONE question: does the struct
offset EDG folded into its generated C match the offset the compiler
building that C computes? It is a **reduction** of
`a_translation_unit` (pointers to `void *`, scalars as written), and
**its gcc control is what makes the reduction admissible** -- the host
must print 424/440, the numbers `gdb` reads from the DWARF of a real
`gcc -g -c mem_manage.c`. Run it with plain `pcc`, which is the rule
the whole APE world is built under; exit status is the mismatch count.
`edgbaked-xcheck.sh` asks that same question of the WHOLE corpus and
is a host CROSS-CHECK rather than a probe: 91 folded `sizeof` sites,
named by the one shape that carries its own type
(`((T *)(alloc_fe(NULL)))`), each compared against the DWARF of a real
`gcc -g -c`. **83 agree, 4 are array allocations, 4 disagree -- `+8`,
`+8`, `+24`, `+8`.** *One direction and one modulus is the finding, not
the four names*: the corpus is baked for a `long`-is-4 target, so it is
right for kencc and wrong for gcc, and the host-built cpfe therefore
cannot be trusted for anything observed at RUN time. **Its `array`
column is a HEURISTIC and is reported rather than counted as
agreement**, because from a literal alone `n * sizeof(T)` and a wrong
size are indistinguishable and exact divisibility is the only
discriminator -- a real disagreement could be divisible by accident,
and scoring those as agreement is the quiet direction to be wrong in.
**Its control has two halves and one alone proves nothing**: a broken
pattern must report nothing, *and* the real pattern must still find the
recorded 440 -- the first half alone passes for a regex that matches
everything, which is the shape `rceq-sweep` paid for. It cost about 35
seconds and replaced the reading that the host crash was the
static-init gap.
***AND ITS FIRST SHIPPED VERSION WAS RUN ON THE VM AND PRINTED A
RESULT-SHAPED NON-RESULT.*** There is no gcc and no gdb there, so
every compile failed, every row read `UNREADABLE`, and the summary
was `agree 0  array 0  disagree 0  unreadable 91` -- **with the zero
that matters sitting in the `disagree` column.** The header said HOST
cross-check in three places and *nothing enforced it*. It refuses now
if `gcc` or `gdb` is absent, and refuses again if 0 of N files
compiled, because a per-file `WARNING` followed by a summary of zeros
is the same failure in a second costume. **The rule it broke is this
tree's own**: a check whose negative result has two explanations is
not a check, and "0 disagreements" there meant "no compiler".
***AND IT CAME OUT OF A WRONG NUMBER THAT gdb GAVE CONFIDENTLY***:
`sizeof(an_il_header)` over the merged 56MB binary answers **160**,
against the corpus's 184 and this tree's own recorded 208 -- 75
translation units each carrying a type entry and gdb taking one.
**Read a size out of ONE object, never out of a link of many**, and a
size that disagrees with a number already written down is the
instrument's bug until proved otherwise.
**Since 0.8 amd64 and 386 have `asm` statements** (`asm-test.c`), so `asmout-probe` compiles there
and is refused on the others.

`asmout-sweep.py` is the companion to `asmout-probe`/`asmok-probe` and
answers the question making the compiler STRICTER creates: *where
would the next full build now stop?* 403 GNU extended asm sites with
an OUTPUT operand under `sys/src/external`, each classified by its
enclosing `#if`. **278 are guarded by `__GNUC__`/`_MSC_VER` and are
therefore correct as written**; 97 are other-arch; **28 are the
dangerous class** -- an x86 guard with no compiler guard, which is
exactly libwebp's shape -- *and not one of the 28 is compiled by this
tree*. **It does NOT gate**, because nothing here reads a mkfile, so
only a build settles reachability and a gate would demand changes to
code nobody compiles.
**Two of the 28 were opened by hand and both were already solved**:
`zstd/lib/common/cpu.h` reads `!defined(Plan9)` and `lib/zstd/mkfile`
passes `-DPlan9` -- *somebody met this class before and fixed it the
same way, which is corroboration the shape is real* -- and php's
`zend_float.h` needs a `config.h` macro left `#undef` **and**
`!__x86_64__`, excluded twice, with `php-mirror --compile` at 581/0 as
the whole-package confirmation rather than the two files anyone read.
***THE PREDICTION HELD WHERE IT COUNTS: A FULL `mk install'
COMPLETED*** on the VM afterwards, and the sweep was written before
that run.
**Its positive control is EXTERNAL and has to be**, since the one real
finding is fixed: `--control` stages libwebp's pre-fix
`endian_inl_utils.h` out of git, requires it to classify
X86-REACHABLE, *and* requires the current file not to -- two halves,
because the first alone passes for a classifier that says
X86-REACHABLE to everything.
**Its root guard fired on the first run**, for the fifth time in this
directory: `sys/lib/tests` is three levels below the root and the file
said two. *The guard is the instrument that works.*
`random-xcheck.c` is the same idea for `random`/`srandom`/
`initstate`/`setstate`, and needs TWO compiles for the
`strftime-xcheck` reason. Its **section 0 is a control of the
instrument**: it asks whether `random` and `ap_random` are the same
address, and whether the comparison reports anything at all for two
different seeds.
`regcoll-xcheck.c` links libap's `regcomp`/`regexec`/`tre-mem` into a
glibc program and sweeps collating symbols and equivalence classes
against glibc's engine. It needs TWO compiles **and a staged
`regex.h`**: the two libraries disagree about `regex_t`'s layout *and*
about the REG_* numbers, so one translation unit cannot hold both --
a SHIM half is built with APE's header and answers in `int` and
`const char *`. Errors are compared by NAME, as `strerror-xcheck`
does and for the same reason. `regerror.c` is left out (it pulls
Plan 9's `u.h`), which is why the shim names the codes itself.
Its **section 3 is a control of the instrument**, not of the library:
ordinary brackets with no collation in them, which must stay at 0
when the collation code changes.
`sys/src/ape/lib/libressl/test/` is separate: it is
upstream's own ML-KEM and SHA-3 vectors, run by `mk test` there.

Beyond that, testing is still mostly ad-hoc — compile a program under
APExp and see whether it builds and runs.


---

## `rdev-test.c`

Came from `cmp` printing nothing for two files that differ at byte 17,
while Plan 9's own `cmp` one window over answered correctly.

**It transcribes `diffutils/src/system.c`'s `same_file()` verbatim
rather than describing it.** The whole question is what *that* function
answers about two files on this system; a paraphrase would be a
different test, and a test of a paraphrase would have passed.

- **Section 0 is the control and a second measurement at once.** Two
  ordinary files must have different `st_ino` — POSIX requires it, and
  if it fails nothing below means anything, since `same_file` would be
  answering on the dev+ino arm before reaching the one under test. It
  also prints `sizeof(ino_t)` and both inodes, which is where APE's
  **16-bit `ino_t`** shows.
- **Section 1** asserts that two distinct character devices are not one
  file. It finds them rather than naming a pair, since the names differ
  between systems, and SKIPS rather than failing if fewer than two
  exist — *a section that cannot run must say so rather than pass*.
- **Section 2 is a PROBE**: the exact question `cmp` asks about its own
  stdout. It asserts nothing, because the right answer depends on where
  stdout goes — on a terminal it must be "no", and redirected to a file
  the question is moot, since cmp's test requires stdout to be a char
  device. *That dependence is why it is a probe and not a check.*

0 failures on gcc. **The control fires**: the old behaviour replicated
beside it (st_rdev constant) gives **exactly 1**, section 1, with
section 0 still passing — which is what says the instrument isolates the
right arm of `same_file` rather than merely noticing something is wrong.

`_rdevmark()` is the version marker, the eighth use of the idiom and the
one it matters most for: *the bug it guards against is one whose entire
symptom is that nothing is printed*, so a test silently measuring a
stale libap would be indistinguishable from a pass.

## `devreg-probe.c`

**A probe, not a test, and the only instrument here with NO HOST
FORM.** Every other cross-check in this tree exists because the host
can answer the question more cheaply; this one asks what *rio* serves
and over which protocol, so a gcc build would measure a machine that
has neither rio nor `/dev/mouse`. The build line is `pcc` alone, and it
has to be run inside a rio window with no wish running.

**Where it came from.** `select()` was given an arm that reports a
regular file readable at once, which is what POSIX requires and what
`poll-test` had just measured as broken. The predicate was
`_isregular`, i.e. `S_ISREG` -- and on Plan 9 `S_IFREG` is
`_dirtostat`'s FALLBACK for "reached through a 9P mount" rather than a
fact about the file. rio serves `/dev/mouse` that way. The same rebuild
that put `poll-test` at 0 left Tk showing a **white window**, frozen on
the first of 97 files.

**What it prints**: for an ordinary file with bytes in it, an empty
one, rio's four (`mouse`, `cons`, `winname`, `snarf`) and three kernel
devices -- the `S_IS*` kind, the length, and what a zero-timeout
`select` answers. **It never reads any of them**, which is the one
thing it must not do: reading `/dev/mouse` is exactly the call that
hangs, and a probe that hangs measures nothing.

- **Section 0 is the control** -- a file with five bytes in it must be
  `REG` and must select readable. It says so in the output if it is
  not.
- **Section 1 is the deliberate fallback** and is printed only so that
  nobody reads it as a fault: an empty regular file does not take the
  fast arm, because the discriminator is a positive length.
- **Section 2 is the question**, and the header writes down what would
  refute the whole story: `/dev/mouse` reported `chr`, or reported
  `REG` and *not ready*, means the freeze is something else.

`_selregmark()` is the version marker, the ninth use of the idiom, and
the one with the shortest fuse -- the two states it separates are "wish
draws" and "wish freezes with a white window", which look identical
from the prompt for the first second.

**It has not been run yet.** The mechanism above is argued from source,
and this file's own tally for that is about one in eight.

## `pthread-test.c`

**The first instrument in this tree that can HANG, and so the first
that arms an alarm.** `SIGALRM` turns a freeze into a named failure:
the handler prints which section was running and what call it was about
to make, then exits 99. Every section flushes a marker *before* the
call, in file order, so the last line printed names the statement that
did not return. *A frozen test and a failing one are identical from the
prompt* -- this file's own rule -- and the alarm is what separates
them.

**Where it came from.** xz's hang, after two rounds spent on poll(),
select() and O_NONBLOCK, all three of which xz does use and none of
which was the fault. `ps` plus two `acid` stacks named it in one run:
xz is multithreaded, and libap's `pthread_create` had three bugs --
a child rendezvous with no partner, an unwritten `*t`, and an `attr !=
NULL` rejection that `pthread_cond_timedwait` tripped over on every
call. `docs/notes/libap.md` has the stacks.

**Five sections, and the split matters**: 0-2 ask whether a thread ever
*runs*, 3-4 whether `pthread_cond_timedwait` ever *waits*. They are two
bugs that look like one hang -- fixing the spin alone gives a program
that waits patiently for work nobody will do, and fixing the handshake
alone gives one that does the work at 100% of a core.

- **Section 0 is the control**: the bare claim that `pthread_create`
  creates a thread. It returns early if that fails, since nothing below
  would mean anything.
- **Section 4 does the arithmetic the reader would**: ten 100ms waits
  must take about a second. The instant-return bug makes them take
  none, and the loop containing them is what pinned the system figure.

**The control fires.** A `-D` rename substitutes a `pthread_cond_timedwait`
returning EAGAIN at once -- the replaced behaviour exactly -- and the
test reports **3 failures**, with `returned 11 (EAGAIN) after 0 ms` and
`ten 100ms waits took 0 ms`. *xz's spin, reproduced on the build host
in one compile.* 0 failures on glibc.

`_pthreadmark()` is the version marker, the tenth use of the idiom.

## `fsync-test.c`

**Three sections, and section 2 exists because section 0 can pass for
the wrong reason.** The bug was `fsync` returning `EINVAL` always; the
obvious test is "fsync of an open file returns 0", and an `fsync` that
returned 0 to *everything* would pass it. So section 2 requires EBADF
for a closed descriptor and for `-1`: **a function that cannot fail is
its own kind of lie.**

Section 1 reads the bytes back after the call. It cannot fail on either
system, and that is what it is for -- it says the call is a no-op
rather than something that quietly did harm.

**Where it came from**: `unxz` decompressing correctly, printing
`Synchronizing the file failed: Invalid argument`, and **deleting its
own output** -- xz turns a nonzero `fsync` into `success = false` and
then removes the destination, with `opt_synchronous` on by default.
`docs/notes/libap.md` has the chain.

0 on gcc; the control, a one-line `sed` putting the replaced
`errno = EINVAL; return -1` back, reports 1. `_syncmark()` is the
version marker, the eleventh use.

### fsync-test's first run printed nothing, and that is a finding

`pcc -o fsync-test fsync-test.c && ./fsync-test` on 9front produced
**no output at all** -- no header, no PASS, no failure count, no
diagnostic -- and the prompt came back. **That is not a pass**, and it
is the failure mode this file's own rule names: *a fault, a kill and a
clean finish all just give the shell prompt back.*

What settled the direction was a line in the same screenshot rather
than anything about the test: `unxz /tmp/t.xz` still answered
`Synchronizing the file failed: Invalid argument` and `cat /tmp/t`
still said no such file. **So that build did not contain the fix**, and
this tree already carries the reason twice over -- `mk install`
rebuilds `libap.a` without relinking binaries already built against it,
so `xz` keeps the old `fsync` until something forces the relink, and a
`pcc`-built test links fresh against whatever libap is installed.

Three changes so that it can never be ambiguous again, and each one is
a different reading:

- **`setvbuf(stdout, NULL, _IOLBF, 0)` as the first statement.** A
  fully buffered stdout loses every line a process printed if it dies
  before exit -- and `devreg-probe` had just measured `/dev/cons`
  answering `S_ISREG` with `FD_ISTTY` unset, so "stdout is a terminal,
  therefore line buffered" is not safe to assume here.
- **A first line printed and flushed before any work**, so "nothing
  ran" and "stopped at the first call" stop being the same output.
- **`_syncmark()` was already there**, and it is what makes the silence
  worth chasing rather than shrugging at: against an old libap this
  cannot link. So a silent run has to be told apart from a build that
  never happened -- `echo $?`, or `pcc` on its own.

*`pthread-test` had the first two from the start, for the same reason
written down before the fact. `fsync-test` did not, and the round it
cost is the argument for making it the default.*

## `regpair-probe.c`

**The second NATIVE file in this directory**, after `truefalse-test.c`,
and for a related reason: the question is about a *backend*, so it has
to be asked of that backend directly. `8c`/`8l`, not `pcc`. To ask it
of 386 from an amd64 machine, that is `8c` either way -- 8c is the 386
compiler and it runs on the host.

***Its result is whether it COMPILES, not what it prints.*** If it
links it prints its own sums, so that the code cannot be dismissed as
dead, but the measurement is the compile.

**Where it came from.** `objtype=386 mk install`, the first cross build
this tree has attempted, stopped on the fourth command with `ar.c:586
bad in naddr: REGPAIR` -- `as->offset = ap->size;`, both members
`vlong`. A plain 64-bit member-to-member assignment, in a file with one
commit in this repo.

**Why no previous build could have found it**: `OREGPAIR` appears in
`8c/` and `cc/pswt.c` and nowhere else, and `8c/cgen64.c` -- the entire
64-bit code generator -- is 8c's alone, because a vlong is a single
amd64 register and 6c needs no such file. *The 386 backend's 64-bit
path is precisely the part of kencc every build here has been unable to
reach.*

**Six cases, each in its own function so a diagnostic names a line and
therefore a construct**: ar.c's exact shape (two pointers, member to
member), the same between locals, a 32-bit widening into a 64-bit
member, a 64-bit member read with no 64-bit destination, the
single-pointer shape, and a 64-bit member passed as an argument. The
split between "store" and "load" is the one that pays first: if case 1
fails and case 4 passes, the store side is where to look.

***BUT THE HEADER SENDS THE READER AWAY FIRST***, and that is the point
of it. Which construct breaks does not matter until it is known whose
bug it is, and one command settles that: `8c -FTVw /sys/src/cmd/ar.c`
in a plain `term%` window, where `8c` is 9front's own rather than
APExp's. The same message means upstream's; a clean compile means ours,
and `git log --oneline sys/src/cmd/cc/` is a thirteen-commit bisect.
*An instrument that would be read before the question it answers is
worth a paragraph telling the reader not to.*

### The A/B fired, and it also refuted the bisect plan

**Stock `8c` compiles `ar.c` and APExp's does not**, with the same
input file, and the whole of `/sys/src` cross compiles to 386 on the
host. So the fault is the compiler, and it is ours.

***And then the next step as written was wrong.*** The probe's header
said to bisect `git log --oneline sys/src/cmd/cc/` -- thirteen
commits -- and that cannot work: **this repository's root commit
already contains `isbool`, `vlasizevar`, `alignas_req`, `_Generic` and
VLA**, so the import is APExp's compilers at an advanced state and not
9front's. Every kencc patch older than the repository is invisible to
the history.

*A bisect would have run to the root and reported "it was always
broken"* -- which is a wrong answer wearing the shape of a result, and
the most expensive kind, because each step is a compiler rebuild on the
VM. **The git history is not the delta from stock, and nothing in this
tree had ever needed it to be until a second compiler existed to
compare against.**

So the instrument is a source diff against the running system,
`diff -r /sys/src/cmd/cc $home/APExp/sys/src/cmd/cc`, which only the VM
can take -- and which is trustworthy now in a way it was not a month
ago, since `st_rdev` is what stopped `diff` calling two different files
identical.

**And one build halves the search before any reading.** APExp's `8c/`
references names only APExp's `cc.h` defines (`conformalign`, `talign`,
`dupokall`), so stock-`cc` with APExp-`8c` will not compile; the other
pairing will, because stock `8c/` asks for nothing new. Build `8c` from
APExp's `cc/` and stock `8c/`: a failure puts the fault in the shared
front end, a pass puts it in `8c/` -- and the latter would be a surprise
worth having, since the only changes this repository made there are
`-J`'s and `-C`'s and both are behind flags that compile does not pass.

### The ten-backend run: the split is by WORD SIZE, and it is three bugs

`regpair-probe.c` compiled by every kencc backend APExp ships:

```
6c amd64   COMPILES     7c arm64   COMPILES
9c power64 COMPILES     kc sparc64 COMPILES

8c 386     case 1
5c arm     case 2's parameter, case 2's return
qc power   case 2's return
1c 68000   cases 1,2,3,4,5,6 -- and `too many errors'
2c 68020   the same set
```

**Every 64-bit backend passes and every 32-bit backend fails**, which
is what a path only a register PAIR can reach looks like -- and it says
the four that pass prove nothing about the four that fail.

***They are not one bug.*** 5c and qc fail on RETURNING a vlong, which
8c compiles. 8c fails on case 1, which 5c and qc compile. 1c and 2c
fail on everything, which reads as no vlong support rather than a
defect in it. *So "the 32-bit backends are broken" is a summary, not a
diagnosis*, and the cross-compilation item is at least three pieces of
work rather than one.

**8c's result is the sharpest thing in the run: case 1 and nothing
else.** Not the parameter, not the return, not the 32-to-64 widening,
not `d->offset = d->offset + 1`, not the vararg. Its 64-bit support is
broadly working and exactly one shape is not -- *the shape `ar.c:586`
uses*. Cases 7 to 11 were added to split that shape along its three
seams (how many indirections, whether the two structs share a TYPE, and
whether load and store are one expression). **If case 8 -- the same
work in two statements through a local -- compiles where case 1 does
not, the fault is holding two register pairs live at once, which is the
register allocator rather than the shared front end.**

#### And the file demonstrated a reporting trap on itself

**A compile-time result can only name a LINE, so it rots the moment the
file is edited above it.** Cases 7 to 11 were appended *below* case6
for exactly that reason -- and then writing the results table into the
header pushed every measured line down 48 anyway. *Appending to the
code is not enough when the prose is at the top.*

The table is keyed on CASE now, with both the run's line numbers and
the current ones, and the header says to re-key rather than renumber.
It is the same family as the stale-log rule already in CLAUDE.md:
*anything measured from outside the file in front of you should say
where it came from*, and a line number is measured from outside.

#### Still missing

**Stock `8c` on this file.** The `ar.c` A/B says APExp's compiler is at
fault; this file says which construct; *only the two together say the
construct is a regression rather than something kencc never had.* And
if stock 8c also fails on case 1, then case 1 differs from `ar.c:586`
in some way that matters and the reduction is not yet faithful.

### Stock 8c compiles the probe: it is a regression, with a three-line repro

```
term% cd APExp/sys/lib/tests
term% 8c regpair-probe.c
term% lc regpair-probe*
regpair-probe.6  regpair-probe.8  regpair-probe.c
regpair-probe.7  regpair-probe.9  regpair-probe.k
```

A `regpair-probe.8` where APExp's own `8c` produced a diagnostic.
**Both halves of the A/B now agree**: stock compiles `ar.c` and the
probe, APExp's fails on both, same inputs. *So the probe is a faithful
reduction and the thing to look for is a change that breaks
`d->offset = s->size` on a 32-bit target and nothing else.*

**That is the whole value of a reduction**, and it is worth saying what
it bought: the search went from "something in a compiler, against a
946-line `ar.c`" to three lines, two structs and one statement, with
eleven neighbouring constructs that all compile and bound it on every
side.

The prediction for cases 7 to 11 is written down **in
`docs/notes/0.7-log.md` and deliberately not in the probe's header**,
because editing that header is what moved the measured line numbers
last time. *An instrument's results table and the speculation about the
next run do not belong in the same file.*

### Prediction A refuted: the discriminator is that the two structs DIFFER

```
bash-5.3$ 8c regpair-probe.c
regpair-probe.c:181 bad in naddr: REGPAIR
regpair-probe.c:181 bad in naddr: REGPAIR
```

181 is case 1 and nothing else is named, so **cases 7 to 11 all
compile.** Written down before the run: **A** -- two register pairs
live at once, i.e. the allocator -- predicted **case 7 would fail**.
**It compiles.** Case 7 is `d->offset = e->offset` through two `Dst *`:
two indirections, two base pointers, one pair. *Register pressure is
identical to case 1.* A is dead.

**B holds: the two structs being DIFFERENT TYPES is the whole
discriminator.** `Dst *` to `Dst *` is fine; `Dst *` to `Src *` is not.
That is a far smaller target than "the 64-bit path", and it moves the
search from the register allocator to the type machinery in the shared
front end -- which is where this tree's patches actually are.

**`tcopy` was the first guess and reading ruled it out rather than a
run**: it is untouched here, and returns `t` unchanged for a scalar
whose link has not moved, so `Dst.offset` and `Src.size` are the *same*
`types[TVLONG]`. The member types are identical; only the enclosing
ones differ. *A hypothesis that can be killed by opening the function
should be killed that way.*

**And the original reduction had a fault worth naming**: `Src` differs
from `Dst` in THREE ways at once -- no self-pointer, eight bytes
shorter, differently named member. A case that varies three things
cannot say which one matters, which is the same defect as a test with
no control. Cases 12 to 14 hold two constant at a time.

### The tree printed; hypothesis B died too; and I repeated my own mistake

```
 == naddr ==
REGPAIR <11> VLONG regpair-probe.c:181
   REGISTER R9 <11> LONG <eof>
   REGISTER R10 <11> ULONG <eof>
```

The uncommented `prtree` works, and the shape is unremarkable: an
ordinary VLONG register pair reaching a function that can only take an
address, twice.

**Only 181 is named, so cases 12, 13 and 14 compile** -- and **case 14
is `s->size = d->offset`, the SAME two types as case 1 merely
reversed.** So "the two structs are different types" is dead, as
`case 7` killed "two register pairs live at once".

***AND CASES 12 TO 14 EACH VARIED THREE THINGS FROM CASE 1*** -- tag,
layout and member name. That is precisely the fault written down one
entry above them, about the original reduction varying three things.
*Writing a rule down is not the same as following it*, and the cost was
a round: three cases that narrow the space less than one well-chosen
one would have.

What the round does establish is the narrowness:

	d->offset = s->size     case 1   FAILS
	s->size   = d->offset   case 14  passes   same two types
	gdst      = s->size     case 10  passes   same source
	d->offset = gsrc        case 11  passes   same destination
	d->offset = p->offset   case 13  passes   Src's LAYOUT
	return s->size          case 4   passes

`Src.size` loads fine, `Dst.offset` stores fine, and only the two
together fail -- while `Plain`, which has `Src`'s layout, stores into
`Dst.offset` happily.

**Case 15 is one variable**: `Named` is `Plain` with the member renamed
`size`. Fails -> the member NAME, which would point at `dotsearch` and
the Sym. Passes -> `Src` itself, tag or position, and separating those
needs a struct declared early, which moves line 181 and is therefore a
separate round.

### Case 15 passes, and the probe ran out -- `regpair-min.c`

`Named` is `Plain` with its member renamed `size`, and it compiles, so
**the member name is innocent**. Three hypotheses are now dead:
register pressure (case 7), the two struct types differing (case 14),
and the member name (case 15).

*The run was verified with a `grep` for `case15` before being
believed.* Output identical to the previous run is exactly what a file
that never got saved produces, and that check belongs in the same
family as the stale-log rule.

***AND THE PROBE IMPOSED A VARIABLE IT COULD NEVER TEST***: `case1` is
the **first function in the translation unit**, and every case that
passes comes after it. No case added to that file could show this,
because every one of them was added to the same file. **A harness can
hold something constant so thoroughly that it stops looking like a
variable at all.**

So `regpair-min.c`: case 1 and nothing else, ten lines, native `8c`.

- **Fails** -> the construct is self-contained and this is the
  reproduction a bug report carries.
- **Compiles** -> the construct is innocent and the surrounding file is
  the variable, with per-function backend state (`regsalloc`'s stack
  offsets, `maxargsafe`, the register tables) as the live candidate --
  initial for the first function, accumulated for every later one.
  *That would explain why the probe's other fourteen are unanimous.*

**Either answer is worth more than a sixteenth case.** When a reduction
stops narrowing, stop adding to it and ask whether the harness has
become part of the measurement.

### `regpair-min.c` fails: two structs and one assignment

```
regpair-min.c:69 bad in naddr: REGPAIR   (twice, with the tree)
```

**Ten lines reproduce it.** No other cases, no 450-line harness --
`regpair-probe.c` did its job and is now superseded for this question.
*The reduction that matters is the one somebody else can paste into a
bug report.*

**And `8c/cgen.c` is cleared by reading too**: against upstream HEAD its
only non-rename, non-comment difference is the `OALLOCA` case, a new
`case` label unreachable without a VLA. All five of our 8c deltas hold
as inert, which leaves `cc/`.

**The one hypothesis a minimal file cannot kill by being minimal** is
the one the probe imposed: `case1` is the first function here too.
`-DLEADER` puts a trivial function ahead of it, so two compiles of one
file settle it -- and `cpp` keeps line numbering through an `#ifdef`,
so the assignment is on the same line in both builds and the
diagnostics compare directly.

*A toggle inside the file beats a second file*, because the two builds
then differ in exactly the thing being tested and in nothing else --
not in struct layout, not in line numbers, not in what else happens to
be present.

### The -DLEADER run measured nothing, and the LINE NUMBER is what said so

```
bash-5.3$ 8c -DLEADER regpair-min.c
regpair-min.c:69 bad in naddr: REGPAIR
```

**69 is the PRE-LEADER file.** With the `#ifdef LEADER` block present
the assignment is on line **101**, and the header said so in advance:
*"the assignment is line 101 in both"*. So that copy had no `#ifdef
LEADER` for `-DLEADER` to switch, the flag defined a macro nothing
reads, and the compile was the previous one repeated.

***A `-D` that names nothing is silent***, which is the same shape as
the APE header rule about `pcc` dropping an unnamed flag: a switch that
does nothing and a switch that worked and changed nothing produce
identical output. The only thing separating them here was a line number
written down before the run.

**That is the whole value of predicting the OBSERVATION rather than the
conclusion**, and it is worth noting that it cost nothing: one clause
in a comment, which then caught a void measurement the same day. *The
rule this tree already carries -- a measurement of a build that does
not contain the change measures nothing -- usually needs
`git merge-base` to enforce. For a compiler diagnostic, the line number
enforces it for free.*

**Re-run after pulling `d3602728`.** Line 101 in the diagnostic means
the file under test is the right one; 69 means it is not.

### The second void run, and why the diagnostic lost its flag

```
bash-5.3$ 8c regpair-min.c
regpair-min.c:101 bad in naddr: REGPAIR
bash-5.3$ 8cu regpair-min.c
regpair-min.c:101 bad in naddr: REGPAIR
```

The new "assignment target not addable" notice did not appear -- and
**that measured nothing**, because it was a `warn`, and `warn` is gated
on `debug['w']`. `'w'` has no named case in `cc/lex.c`'s `ARGBEGIN`, so
`-FTVw` and `pcc`'s `-Fw` set it and **a bare `8c file.c` does not.**
So "the condition is false" and "the diagnostic could not speak" looked
identical, which is the shape this file keeps a rule about.

***Second void run of this investigation from a flag nobody passed***,
after `-DLEADER` against a copy with no `#ifdef LEADER` in it. Both
were my instruction being incomplete rather than the run being wrong,
and the fix is the same both times: **take the flag out of the
instrument** rather than add it to the instruction.

So the notice is unconditional now, with a `static` guard that caps it
at **one line per translation unit**. That is what makes unconditional
affordable: a tree build gets one line per file, loud enough to notice
and quiet enough to live with -- and one line answers the question,
which is *does this ever happen*, not *how often*.

*A diagnostic that needs a flag is a diagnostic that will be missed on
the run that mattered.*

### And the answer was no, so both instruments are gone

The notice **never fired**. The lvalue bypass is innocent, and the
cause was `typesuvinit[]` having lost `TVLONG`/`TUVLONG` — a type
table, not a check that was skipped. The notice is removed and a short
comment at the bypass records what it measured, so the same suspicion
is not raised a second time.

`8cu` is removed too, having answered the one question it was built
for: it FAILED, which put the fault in `cc/` and cleared all five of
APExp's 8c deltas by measurement where reading had only cleared them
by argument. Its README said to delete it once it had answered.

**Three instruments from that hunt stay**, and the difference is worth
naming. `regpair-min.c` and `regpair-probe.c` stay because they are
**regression tests now** — the fix moved a type table every backend
reads, and these are the only things in the tree that ask a
non-amd64 backend anything. `8c/txt.c`'s `prtree(n, "naddr")` stays
because it costs nothing: that arm runs only after the compile has
already failed.

*An instrument that answers a question about ONE BUG is scaffolding;
one that asks a question the tree will keep having is a test. `8cu`
was the first kind and `regpair-min` turned out to be the second.*

## `cpp-xcheck/` — the real preprocessor, on the build host

**The cheapest instrument in this tree, and it should have existed from
the first cpp question rather than the fourth.**

`sys/lib/tests/cpp-xcheck/cpp-xcheck.sh` builds `sys/src/cmd/cpp` with
gcc and diffs it against `gcc -E`. Everything else about kencc needs the
VM — `cc/` and the ten backends want Plan 9's `<u.h>`, which is why
`clitzero-model.py`, `sualign-model.py`, `bitinit-model.py` and
`specbits-model.py` transcribe or extract functions instead of compiling
them. **`cpp` is the exception.** A survey of every Plan 9-ism in its
nine source files finds eleven names — `uchar`/`ushort`/`uint`/`ulong`/
`vlong`/`uvlong`, `nil`, `exits`, `ARGBEGIN`/`ARGC`, `chartorune`,
`create`, `getwd`, a Plan 9 `dup(old,new)`, Plan 9's `ctime(long)` and
`dirfstat` — and `p9/u.h`, `p9/libc.h` and `p9/shim.c` are about sixty
lines in total. *The only thing standing between this tree and a local
preprocessor was nobody checking which sources actually needed `<u.h>`.*

**What it is not.** The binary is gcc's, so it is ILP64 where kencc is
LLP64. Sound for TOKEN questions; **not** for `#if` arithmetic or the
width of an integer constant, which stay the VM's. The `uvlong` cast in
`hideset.c`'s hash is commented for exactly this reason.

**The reference is gcc and a case gcc REJECTS cannot discriminate
anything.** The first `R7` in `hideset-cases.c` was
`f(1 paren(2)` with the closing `)` arriving from a macro — which closes
nothing, because `gatherargs` reads raw tokens — and gcc answered
`unterminated argument list invoking macro "id2"` and swallowed the rest
of the file. The harness prints a warning of its own when gcc writes to
stderr, and says not to read anything below it.

**The comparison is by TOKEN, not by line**, and that was not foresight:
the first run reported eight differences and every one was a space
(`V1((7)+1)` against `V1 ((7)+1)`, `{1,23,` against `{ 1, 23,`). The
standard fixes the token sequence and leaves inter-token white space to
the implementation, so a line comparison is *a check that can FAIL for
the wrong reason*. Stripping all white space is the opposite error —
`int i` becomes `inti` — so the normaliser keeps one space exactly where
removing it would merge two identifier characters.

**`hideset-cases.c` holds the cases and `R8`–`R11` are C99 6.10.3.5
EXAMPLE 3 verbatim**, which is here rather than invented because the
standard writes its expected output down. The one line the standard
leaves UNSPECIFIED is deliberately left out: a case where two conforming
implementations may differ would report a fault that is not one.

***AND ITS ROOT GUARD FIRED ON ITS OWN FIRST RUN, FOR THE FOURTH
TIME.*** `cpp-xcheck` is FOUR levels below the root and I wrote three,
copying the count from `ishadow-sweep`, `rceq-sweep` and `apfunc-sweep`
— which are one level shallower and each of which shipped with that same
count wrong. *A wrong root makes every answer a confident one about
nothing*, which is why the guard is the first thing in the file.

**`--regress A B` is the mode that found something**: it builds cpp from
two source directories and diffs them over real files, which is the
question "did this change anything else" that a case file cannot ask.
The corpus was clisp's 31 translation units — generated locally, since
`utils/comment5`, `gctrigger` and `varbrace` all build with gcc — plus
every `.c` under `sys/src/ape/lib/ap`. One header has to be shadowed:
`$objtype/include/ape/stddef_arch.h` includes
`"/sys/include/ape/stddef.h"` by absolute path, so a copy with that one
line made relative goes earlier on `-I`. Nothing else in APExp's headers
needed help.

`cppclisp-probe.c` is the PROBE that reproduced the bug and is now a
regression case: `GEN_F_op2`, `floatcase`, `GEN_LF_op2_0/_1`, `LFlen0/1`
and `TO_F_0/1/2` copied out of `flo_rest.d` character for character with
only the leaves stubbed. **It reproduced on the first run, after
`cppaste-probe` (7 cases), `cpplimit-probe` series A (token count) and
series B (line length) had each come back negative** — three probes built
*upward* from guesses against one built *downward* from the real text.
`docs/notes/kencc.md`'s *The hideset* has the bug, the fix, the hang the
first half of the fix caused, and the 27x speedup that came out of the
cost it exposed.

## `hostkencc/` — all ten C compilers, on the build host

`sys/lib/tests/hostkencc/hostkencc.sh` builds APExp's own `cc/` and all
ten `[1-9kqv]c` backends with gcc and leaves them in `out/bin`. **It is
`cpp-xcheck`'s conclusion carried the rest of the way**, and the thing
that made it cheap was already vendored: go1.4's `lib9`, `libbio` and
`include` at `sys/src/external/go1.4`, which is plan9port's Plan 9 API on
Unix and **compiled with gcc on the first attempt, 89 objects, no
diagnostics.**

Modes: no arguments builds all ten; naming backends builds those;
`--probe` runs the ten-backend construct sweep; `--clean` removes `out`.

**`--probe` is the mode that earns the harness.** This tree's rule after
any change to `cc/`'s type tables is to run `regpair-probe` and
`regpair-min` against all ten backends, which has meant a VM build and
ten compiles. Locally it reproduces the recorded answer **exactly**: ten
compile `regpair-min`, eight compile `regpair-probe`, failures `kc` and
`vc` at `regpair-probe.c:242`, `unknown op in lcgen: CAST`.

***ITS FIRST VERSION REPORTED ALL TEN PASSING.*** kencc's `diag()`
writes to **stdout** (`Bprint(&diagbuf, ...)` is fd 1), and the sweep
captured `2>&1 >/dev/null`. *A check that passes for the wrong reason*,
caught only because the tree had already written down that the answer is
eight of ten — so the recorded number was doing the work a control
normally does. A harness for a Plan 9 compiler captures stdout.

**And globbing the backend's `*.c` is wrong**: six of ten failed to link
that way, because `1c`/`2c` do not use `cc/pgen.c`, `9c` has its own
`bits.c`, and `1c` has no `1.out.h` at all — it sets `T=2` and shares
`2c`'s object format. `ofiles()` reads `OFILES` out of the mkfile and
`T` out of it too, which is what `mkfile.port` does. *Reading the build
file is the difference between six failures and the truth.*

Three host flags and no source forks: `-fcommon` (every `gc.h` has bare
tentative definitions that Plan 9's linkers merge and gcc 10+ refuses),
`-include prelude.h` (three name collisions), and bison with its
conflict counts printed so a `cc.y` change that moves them shows up
here. `plan9/{u.h,libc.h}` are a deliberately minimal stand-in for
9front's native headers — this tree vendors only `sys/include/ape` — and
are sized to what the native probes actually reference, so a pass means
the construct compiles and **not** that it would compile against the
real header.

**The fidelity limits are in the script and in `docs/notes/kencc.md`,
and they are the point**: LP64 host against an LLP64 target, so sound for
"does it compile / crash / diagnose" and for A/B between two builds of
the same sources, unsound for anything keyed on `long` being 32 bits.
`agree.c` is the one control the harness cannot run — `6c -S agree.c` on
each side — and until it has been run, codegen output from here is
indicative rather than the compiler's answer. **The linkers are
deliberately not built**: `[1-9]l/pass.c` uses `sizeof(long)` to size
*target* data, which is the emitted image rather than a host allocation.

### `hostkencc` standing in for `pcc`: pass `-J`

**`pcc` passes `-J` on every compile and bare `6c` does not**, so a host
`6c` used to compile APE sources sees the 9front layout rule — every
struct's size rounded up to 8 — where the real build sees conforming
layout. Every struct size in the translation unit is then wrong.

*Measured, and it cost a false accusation*: clisp's `stream.d:17311`
switches on `sizeof(ffloatjanus)` and `sizeof(dfloatjanus)`, 4 and 8
under `-J` and both 8 without it, and answered `duplicate cases in
switch 8`. **That was written down as a clisp bug before the flag was
checked.** The false positive is the visible half; the half that
matters more is that a genuine size-dependent fault would be hidden the
same way.

Use `6c -J -p` for anything that `pcc` would build, and plain `6c` only
for what `6c` would build (`cmd2/vts`, `vtwin`).

## `tagconst-probe.c` — a wide link-time constant, three outcomes

**From**: clisp's `lisp.run` dying in `init_reader`, because
`funcall(L(make_hash_table),4)` got something it did not recognise as a
function. `L(name)` is `&subr_tab_data.D_name + (subr_type << 48)`, so
the type tag is a link-time constant with bit 48 set.

**What it is**: five lines, no headers and no libc — which is deliberate,
so that `6l -l -a` can link it and the LINKER's encoding can be read as
well as the compiler's. Two commands, and **three** named outcomes:
both right; the linker truncated; the object file truncated. *A probe
whose negative result would have had two explanations was written with
three lines of output instead.*

**What it cost, and what it bought**: it was written after a round spent
reading `6l` — `zaddr`'s reader and writer, `vaddr`, `oclass`, `optab` —
all of which a host-built toolchain gets right end to end, so the
reading cleared each of them and named no cause. The probe's FIRST
command on the VM printed the truncated constant out of `6c -S`, which
cleared the object file and the linker together and moved the hunt into
the compiler. **The file's own header said the next thing to find was a
`long` inside `6l`; the field was `cc/cc.h`'s `Node.xoffset`.**

**The visible fault**: yes. `cc/cc.h`'s `Node.xoffset` was `long`, 32
bits under kencc, and `6c/sgen.c:122`'s `xcom` folds
`ADD(CONST, ADDR(NAME))` into the NAME through it.

**Its companion instrument is a CONTROL, not a probe**, and it is the
part that is worth reusing: a gcc-built host compiler has a 64-bit
`long` and therefore cannot reproduce the VM's truncation, so the field
was narrowed to `int` on purpose and the host `6c` then printed the VM's
answer to the digit. The same control refuted two other candidates —
`naddr`'s local `v` and `zaddr`'s `l` — by narrowing them and finding
the output unchanged. *Reproduce the fault by narrowing the suspect
field; widening it and re-measuring cannot tell a fix that was needed
from one that was not.*

**Now a regression test**: the right answer is
`MOVQ $subr_tab_data+281474976716536(SB)` from both commands.

### `tagcmp`, the probe's second function

Added when `tagconst` had already been answered, because **producing a
wide link-time constant and comparing against one are two questions**:
x86-64 has `MOV r64, imm64` and no `CMP r64, imm64`, so a correct
`MOVQ` says nothing about the `CMPQ` beside it. clisp needed both —
`L(name)` is the first shape and `nullp(obj)` is the second — and the
second was found only after the first was fixed, because until then
both sides of every such comparison were truncated and agreed.

*Its answer is in the LINKER line, not the compiler line.* The compiler
is entitled to write the constant; what matters is whether `6l` encodes
seven bytes (`48 81 FD` + imm32, truncated) or the compiler has already
split it into a register load. A run that reads only `6c -S` for this
case has measured the wrong half.

## `punoffset-test.c` — the store that was excised

**From**: clisp printing its banner and then dying on an empty
namestring, three rounds after the wide-constant family was closed.

**The visible fault**: yes, and the biggest one in this tree —
`[1-9]c/reg.c`'s `mkvar` keying a variable on its OFFSET, so an
ordinary type pun lost its store with no diagnostic.

**What it cost**: four rounds, and three of them were reading errors
rather than wrong mechanisms. The generated code for the exact failing
function was read and *cleared* — `MOVWQZX directory+-10(SP),SI` was
taken as proof the local was "in memory and written", when only the
READ had been checked. The instrument dump showed the data was fine, so
the search kept moving upstream; the data was innocent and the test on
it was not.

**Its controls are the point.** Sections 3, 6, 7 and 8 pass against a
broken compiler, because an address kept in a pointer variable compiles
to a `LEAQ`, which is a `D_ADDR`, which `mkvar` already marked in
`addrs`. A test written only in that form reports a clean run. *The
bug was never "the address was taken", it was "the address was taken
and FOLDED INTO the memory reference".*

**And it cannot be written with a union**, which is the portable way to
pun and also makes the compiler keep the object in memory for its own
reasons — testing the path that already worked. It has to replicate the
cast real code writes, which is why the gcc check wants
`-fno-strict-aliasing`: the question is what kencc does with the shape,
not whether the shape conforms.

**Its name is a correction.** The first draft was `regargaddr-test.c`,
after the parameter case found first; sections 1 and 2 show a plain
local losing its store with no parameter involved. *Naming an
instrument after the first example found hides the rest of the family.*

## `leawide-test.c` — the wide constant that became a displacement

**From**: clisp's `GETHASH: argument #<ADDRESS #x000000000003> is not
a hash table`, four rounds after the `mkvar` fix.

**The visible fault**: yes — `6c/cgen.c:346` folding a wide constant
into an `LEAQ` displacement, which x86-64 cannot encode.

**What it cost: four rounds of instrumenting the wrong thing.**
`#<ADDRESS #x3>` matches `make_small_read_label(1)` arithmetically, so
the object was identified from that coincidence and four instruments
were built on it — a table-size print, a label-visit counter, a
recursion counter, and a batch of host constant checks — all hunting a
`subst_circ` failure that never existed. **A read label prints
`#<READ-LABEL n>`** (`io.d:8551`); `#<ADDRESS ...>` is `pr_machine`,
a different type. *An object's value matching a constructor's
arithmetic is not that object: ask what prints it.*

**But the instruments were not wasted**, and that matters or the
lesson reads as "do not instrument". The recursion counter is what
established that the walk ran 630 times and visited **zero** labels,
and it was that pair — a working walk and no labels — that made the
identification untenable and sent me to the printer.

**The sequencing lesson is the reusable one.** `6l` was made to DIAG
on an unencodable displacement *before* the generator was fixed, and
the diagnostic then named both sites (`lookup_label`,
`prod_ungerade`) in one build. The host count agrees from the other
end: 2 before, 0 after. *Make it loud, then fix what it names, rather
than guessing which sites exist.*

**Its controls** are sections 4 and 5: a constant that fits, and an
unshifted variable that never reaches the fold. Both pass against a
broken compiler.

## `php-mirror.sh` — php's whole build, compiled on the host

`sys/lib/tests/hostkencc/php-mirror.sh`. `--flags` prints the compile
line, `--compile` builds all 579 translation units and **gates**.
Depends on `hostkencc.sh` having run.

***ITS `--undefined` MODE SAVED EMPTY DIAGNOSTICS FOR A YEAR OF ITS
SHORT LIFE, AND THE REASON IS THE ONE `hostkencc.sh --probe` ALREADY
CARRIES: kencc's `diag()` WRITES TO STDOUT.*** Under `-S` stdout is
where the assembly goes, so a failing unit's errors land at the END OF
THE .s FILE and the `2>` capture holds nothing but cpp's `#warning`
line. A real finding -- LibreSSL's missing `sk_X509_new_reserve` --
read as **exit 1 with no message**, which is indistinguishable from a
compiler crash and was nearly filed as one. The arm now recompiles a
failing unit to an OBJECT, where stdout is the diagnostics and nothing
else. *The same trap, in the same directory, found twice by two
different people-shaped mistakes.*

**`--undefined` needs a `--root` for every library an extension
links**, and this is not optional bookkeeping: with only libap known,
241 of 539 names came back `absent` and the real findings were
invisible among them. Nine roots now. **Its `absent` column has three
standing caveats and the script prints all of them**: DATA symbols
(`stdin`, `environ`, `h_errno`, `xmlParserVersion`, ...), readline's 16
`rl_*` **variables**, and the 10 `BZ2_*`, which are *functions that
are present* -- `bzlib.c` spells every definition
`int BZ_API(BZ2_bzopen)`, so **the name is inside a macro** and no
regex over definition sites can see it. *A sweep that reads source
text cannot see through the preprocessor, and the failure mode is a
confident `absent` naming a function that is right there.*

**What it came from**: eight consecutive rounds, each costing a VM
rebuild to learn about one compile error, because the error in the next
file is invisible until the first is fixed. Its first run returned all
eight at once, in six files, and all six were fixed and re-measured
without the VM. `docs/notes/php.md` has the list.

***UNLIKE `clisp-mirror.sh` THERE IS NOTHING TO STAGE.*** clisp needs
its `.d` files converted, three `configure` probes run and an
`intparam.h` patched, and that staging is most of its mirror. php's
sources compile where they lie — the generated parsers, scanners and
`zend_vm_execute.h` all ship in the tarball — so this file is the FLAG
SET and the source list and almost nothing else, which is precisely
what the round trips were being spent on.

**Both of those are DERIVED from `cmd/php/mkfile` with sed**, not
transcribed: `DEFS`, `INCS`, `PCRE2FLAGS`, `KECCAKFLAGS` and the
514-entry `OFILES`, with a gate of its own if a variable comes back
unexpanded. *A mirror whose flags have drifted from the build reports
failures the build does not have and misses the ones it does*, which
this tree has paid for twice — clisp's `intparam.h` and the missing
`-J`.

**Its own two faults, both in the first run and both recorded in its
header.** It matched the Keccak flags on the DIRECTORY, which reads
like the mkfile's rule but is not it — there are four explicit Keccak
rules and one of them is `ext/hash/hash_sha3.c`, in `ext/hash` itself
— and it duly reported `Could not find include file "KeccakHash.h"`,
a finding that was the instrument's. And it passed the mkfile's
`CFLAGS` straight through, whose leading **`-c` means "compile only"
to `pcc` and "print `const if`" to `6c`** (`cc/lex.c:40`), which
`pcc` does not forward: dozens of lines per file that read exactly
like diagnostics. *A flag one letter from another flag is checked
rather than recalled, and these two meanings are in two different
programs.*

***AND `--undefined` ASKS THE LINK'S QUESTION WITHOUT A LINKER, WHICH
THIS ENTRY FIRST SAID WAS IMPOSSIBLE.*** The original wording was
"the host has no libap and `hostkencc` deliberately does not build
the linkers — so the undefined-symbol class stays the VM's", and
neither fact is the obstacle it looks like. `6c -S` prints every
symbol a unit DEFINES (`TEXT`/`GLOBL`, `<>` marking a file-local one)
and every symbol it REFERENCES; across all 515 units, references
minus global definitions minus each unit's own statics is exactly
what `6l` would complain about. The result is handed to
`apfunc-sweep.py`, which says whether libap has each name.

**Read that answer, do not gate on it.** The sweep looks for C
function definitions, so ten of the 283 come back wrong in two
predictable ways — `getcontext` and `swapcontext` are ASSEMBLY and
read as `declared`; `stdin`, `stdout`, `stderr`, `environ`,
`h_errno`, `_ctype` and `_errnoloc` are DATA and read as `absent`;
and `signal`, spelled `(*signal(int, void (*)(int)))(int)`, matches no
definition-shaped regex. All ten are present. *A sweep over function
names, asked about a variable, answers `absent` confidently* — the
caveat CLAUDE.md already carried for `HAVE_TM_ZONE`, arriving in its
other form.

**Its positive control is a real failure and costs one command**:
`--undefined ext/lexbor/lexbor/dom/interfaces/node.c` narrows the
program to one unit and names `lxb_dom_collection_create`, `_init`
and `_destroy` among its 37 — *the three the VM's `6l` named*. A mode
that reports an empty set is indistinguishable from one that cannot
see, which is why the number is written down.

## `boolptr-test` — a pointer converted to `bool`

`sys/lib/tests/boolptr-test.c`, 0 failures on gcc. The four sites that
CONVERT rather than cast — return, initialiser, assignment, argument —
plus the cast, at three pointer values.

From `Zend/zend_lazy_objects.c:117`, a `void *` returned from a `bool`
function, which kencc refused; `docs/notes/kencc.md` has the mechanism.

***SECTIONS 1 AND 2 ARE WHY IT IS A TEST AND NOT A COMPILE.*** The
plausible wrong fix lets the pointer through as a NUMBER, which keeps
the low byte — so section 2 uses `0x0000555500000000`, non-null and
zero in every byte a `char`, `short` or `int` conversion would keep.
*That is the shape of the perl `cBOOL` bug `boolnorm` was written for,
arriving by a different route.*

## `gd-test.c` and `gd-xcheck.sh` — libgd, and a cross-check with no oracle

`sys/lib/tests/gd-test.c` runs on the VM under `pcc`;
`sys/lib/tests/gd-xcheck.sh` builds the **same vendored sources** with
gcc on the build host and runs the **same test file** against them.
`--control` breaks the library on purpose and must fail.

**What it came from**: libgd was vendored (2.3.3, at
`sys/src/external/libgd`, built by `sys/src/ape/lib/gd`) largely as an
exercise — 47 files of integer-heavy pixel arithmetic are good ground
for a compiler whose `long` is 32 bits and whose `sizeof` is 32-bit,
and gd needs no display, no X11 and no platform integration at all.

***AND ALL 47 COMPILED CLEAN UNDER kencc ON THE FIRST ATTEMPT***,
which is the whole reason the test exists. A library that builds has
not been shown to compute, so **every bug this exercise can still find
is a runtime bug** — and a runtime bug needs a run on each side to
localise.

### The shape: an A/B of two compilers, not a comparison with an oracle

There is no reference implementation of libgd to link beside it, which
is what every other cross-check here does. So the comparison is
gcc-built libgd against kencc-built libgd: one test file, one
hand-answered `config.h` shared by both sides, two compilers. **A
failure on the VM that passes on the host is a kencc or libap bug and
nothing else; a failure on both is the test's bug.**

Its fidelity limits are the usual ones and they are what make a
difference meaningful rather than noise: the host is LP64 where kencc
is LLP64, which is the most likely source of a difference and is the
finding rather than a flaw; and gcc's codegen is not kencc's, so
**nothing here asserts an inexact value**.

### Every assertion is exactly checkable without a golden image

That constraint shaped the sections, because *a test that needs a
stored reference image cannot say whether the library or the image is
wrong*:

* **rotate 90 four times is the identity**, whichever way gd turns it,
  so the check needs no knowledge of the rotation's direction;
* a **PNG round trip** must return the pixels it was given — which
  exercises gd, libpng and libz together;
* **scaling a FLAT image must leave it flat**, whatever the filter
  does, since every input to every weighted sum is the same value;
* crop is exact; truecolour packing is pure bit work with two cases
  (`0x00ffffff`, `0x7f000000`) that a type one bit too narrow fails.

### Both of its first two drafts were the TEST's bug, and gcc found both

***(1) `gdImageRotate90` IS INTERNAL.*** It is declared in
`gd_intern.h`, which is not installed, so the call was an implicit
`int`, the returned `gdImagePtr` was truncated and the test
**segfaulted on the host**. That is this tree's own
undeclared-function invariant, met inside a test written to hunt that
exact class of bug. The public call is `gdImageRotateInterpolated`,
which special-cases exact multiples of 90 — and it converts a palette
image to truecolour on the way out, so the section feeds it a
truecolour image and compares colours rather than indices. **The
harness now builds the test with
`-Werror=implicit-function-declaration`**, because a warning buried in
gcc's output is not how that should announce itself.

***(2) THE PALETTE SECTION ASSERTED SOMETHING FALSE.*** It claimed an
image using fewer distinct colours than the palette holds must survive
conversion exactly — "the quantiser has no reason to merge anything".
gcc reported **1024 of 1024 pixels changed while the palette held
exactly the right 128 entries**, which is the signature of a wrong
assertion rather than a wrong library: `gd_topal.c` builds a colour
cube and takes each bucket's **centroid**, so every colour returns
offset by half a bucket and `(0,0,0)` came back `(4,2,4)`. *Checking a
new test against gcc first is what the convention is for, and here it
caught the test twice.* What is exact, and is what the section asserts
now, is that the mapping is a **function of colour** — two pixels that
were the same colour must get the same palette index — with the drift
measured, reported and bounded instead of assumed away.

### The control

No external oracle, so the control is a deliberate break:
`gdImageGetPixel` off by one column, which leaves the library
linkable and is the shape a miscompiled index would have. It fires
with **4 failures across three sections**. The harness **gates if its
own `sed` matches nothing**, because a control that cannot break is
not a control — the `munmaptrim-xcheck` lesson.

It also gates if `Makefile.am` stops yielding exactly 47 library
sources, since `lib/gd/mkfile` derives its object list the same way
and the two disagreeing means one of them is wrong. *`ls *.c` gives
70: the other 23 are upstream's own demo programs, each with its own
`main`.*

## `cxx-wstring-test.cpp` — the first instrument in this tree whose subject is a *coincidence*

**Came from**: the user's "do `to_wstring` first", which looked like six
wrappers over machinery the library already had, and was.

**What it cost**: the wrappers were half an hour. What they *uncovered* was
six sites in `basic_string` and its storage that pass an element count where
`memcpy`/`memmove`/`memset` want bytes — **all six correct for `char` and
wrong for every wider character type**. `docs/notes/cxx-library.md` has the
table and the mechanism.

**Why nothing had found it.** `sizeof(char)` is 1, so the bug is unreachable
through `std::string`, and `std::string` is what every existing instrument
touches: `cxx-library-test` has one string section, `cxxlib-host.sh
--headers` compiles declarations, and `--instantiate` instantiates
`basic_string<char>`. *A library can be green over a whole class of bug
because the only type anybody tests makes the arithmetic come out right.*

**Three arms, and each answers a question the others cannot:**

* **Subject** — APExp's library under `g++ -nostdinc++`: 0 failures.
* **Reference** — `-DREFERENCE`, i.e. libstdc++: 0 failures. Every assertion
  is a standard-library rule, so a reference implementation answers the same
  questions and the whole control costs **one flag**. *This is the cheapest
  form the cross-check idiom has taken here.*
* **Control** — the pre-fix headers staged out of git: **21 failures**, with
  all ten `char` cases passing.

**The sizing rule is the half worth copying.** The SSO buffer is 23 **bytes**,
so it holds 23 `char` and **5** `wchar_t`, and only a case that crosses that
boundary reaches the reallocating path. A case sized to look reasonable for
`char` never reallocates — the first draft's `append` case passed against the
broken library for that reason while `+=` on the same data failed. Both are
kept: *the case that passes is what made the rule visible.*

**And its header first counted eight bugs, not six.** Two of the eight are in
`short_object_optimization.h`'s `sizeof(value_type) == 1` **specialisation**,
where a scaled index and an unscaled width are both right. They were changed
to match the primary template and are **not findings**. *A fact about the
code was read as a conclusion about it; the specialisation condition is one
line above the class.*

**What a mechanical sweep can and cannot see here.** "A `mem*` call with no
`sizeof` in its statement" finds seven of the eight sites in one `awk` and
**cannot see the eighth**, which says `sizeof` — on the index rather than the
width. That is also the one that was never a bug, so the sweep's blind spot
and its false-positive risk happen to coincide; a standing sweep was not
added, because after the fix the shape occurs nowhere and it would have no
positive control.

## `cxx-stdexcept-test.cpp` — whose control is a COMPILE FAILURE

**Came from**: unrar's `rar.cpp:95`, `catch (std::length_error &)`.

**What it covers**: the nine `<stdexcept>` classes by their standard names,
the derivations [stdexcept.syn] fixes, and that `what()` answers.

**Three things about it are worth copying.**

***(1) THE FILE INCLUDES ONLY `<stdexcept>`, AND THAT IS A REGRESSION TEST
THAT CANNOT BE WRITTEN AS AN ASSERTION.*** EDG ships that header empty, so
the names used to arrive only because `<vector>` drags
`language_support/length_error.h` in by another route. If `<stdexcept>`
alone does not declare them, the file does not compile. Hence `strcmp`
rather than `std::string` in section 3 — *pulling in `<string>` would
reintroduce the very route that hid the bug.*

***(2) SECTION 2 CONSTRAINS THE DESIGN RATHER THAN CHECKING IT.*** The
cheap way to write ten exception classes is one template and ten aliases,
which gives ten **siblings**: it passes every line of section 1 and fails
every line of section 2, because `catch (std::logic_error &)` must catch a
thrown `std::length_error`. *A test section whose job is to rule out the
implementation you would otherwise have written.*

***(3) ITS CONTROL IS A COMPILE FAILURE AND THE FILE SAYS SO.*** Against
the pre-fix headers out of git it does not build — 42 errors, the first
`'logic_error' is not a member of 'std'`. So the control is not a failure
count, and **a run that prints nothing is the expected result rather than a
lost measurement**, which is the opposite of this tree's usual rule and has
to be written down where the next reader will see it.

**And its `MK` macro is a recorded deviation, not a convenience.** The
standard gives these a `(char const *)` constructor and **no** default
constructor; portable_stl's have only a default one. So the reference arm
says `T("message")` where the subject says `T()` — the two arms ask the
same question about the **names and the hierarchy** and deliberately not
about construction. *A macro that papers over a difference is a bug; one
that names the difference and keeps the rest of the comparison honest is
the point.*

## `cxx-striter-test.cpp` — the one whose control had to be SPLIT

**Came from**: unrar's last failing object, `std::string Src(v.begin(),
v.end())` over a `vector<unsigned char>`.

**What it covers**: `basic_string`'s iterator-pair constructor,
`make_string`, `append`, `assign` and `insert`, over three kinds of range.

**Three sections, three questions, and the third one is load-bearing.** A
converting `value_type`; a non-contiguous `list` range; and a hand-written
**single-pass** iterator with no `operator->` and no `operator-`, so
`to_address` cannot be applied to it and a two-pass implementation cannot
compile against it at all. *Without the third section the fix's tag
dispatch on `has_forward_iterator_category` would be dead code nothing
ever took* — the obvious implementation measures the range to reserve and
then loops, which reads it twice, and an input iterator cannot be read
twice.

***ITS CONTROL IS SPLIT AND THAT IS THE POINT.*** Against the pre-fix
headers the whole file **does not compile** — 19 errors — because sections
1 and 3 need the fix in order to build. A control that can only say "it
did not build" cannot tell the loud half of this bug from the silent half,
and the silent half is the one that matters: `to_address` on a `list`
iterator answers an address inside one node, and the copy then read 66
bytes of the wrong memory at the right length. So the file takes
`-DCONTROL_SECTION2_ONLY`, which drops the two sections that cannot
compile and leaves the non-contiguous one — and that **compiles and
reports 3 failures**, with the garbage printed beside the expected string.
*The finding is the output, not the count.*

**Subject 0, reference (libstdc++) 0.** Every assertion is a
standard-library rule — [string.cons], [string.append], [string.assign]
and [string.insert] all take an InputIterator pair — so the reference arm
asks the same questions for one flag.

**It is the second test in a row whose subject was invisible to every
existing instrument**, after `cxx-wstring-test`: nothing in this tree had
ever handed a string a non-contiguous range, so there was no symptom, and
`cxxapp-host.sh` could only ever have seen fault (a), the one that
produces a diagnostic. *A package that compiles has not been shown to
run.*

## `cxxapp-host.sh`, fault five: the object list is in the LINK RULE

Worth its own entry because it is the **fifth** fault in one harness, all
of the same shape — *a reading of a package's build files that looked like
the answer and was a subset of it* — and because it invalidated a number
that four rounds of work had been measured against.

It read `OBJECTS=`. unrar's makefile link rule is

    unrar:	$(OBJECTS) $(UNRAR_OBJ)

so `filestr recvol rs scantree qopen` were **never compiled**, and
`-DUNRAR` was never passed either, because that arrives as `-D$(WHAT)` in
the `.cpp.o` rule rather than through `DEFINES=`. All five compile and the
define changes nothing here, so what was wrong was the harness — **but a
clean "44 objects, 0 failed" had been read as "the package builds", and 44
was not the package.**

*A variable named `OBJECTS` in a makefile that has a second object
variable is a trap the name itself sets.* The only place that cannot lie
is the rule that builds the program, so the rule is found by the
package's own name, every `$(VAR)` in its prerequisites is expanded, and
**`OBJECTS` alone is the fallback, announced on stderr when taken** —
a silent fallback to the old behaviour is the bug coming back. Measured
with the `unrar:` rule renamed: it prints the fallback line and reports
44, which is the old answer, visibly.

**And the two readings of that list are now required to agree.**
`sys/src/ape/c++/unrar/mkfile` writes `OFILES` by hand, so it and the
harness are two derivations of one thing and a disagreement means one is
wrong without saying which — the shape `gd-xcheck.sh` already gates on
(`Makefile.am` against `lib/gd/mkfile`). `--control` fails on drift;
controlled by planting one extra entry, which fires and names the
difference in both directions. **The marker is a FILE and not a variable**,
because `compile_pkg` runs inside `$(...)` and every assignment it makes
dies with the subshell — the same boundary that had already cost this
harness an `exit 2` nobody saw.

*The DEFINE sets are deliberately not required to agree*: the harness
takes upstream's own, because its question is "does the library have what
the package asks for", while the mkfile builds the subset that is one
thing at a time. Saying which is authoritative for what is the point —
**a harness and a build that quietly differ are two results wearing one
number.**

## `cxx-stdarg-probe.cpp` — when every reading says it cannot happen

**Came from**: the first `mk install` of `sys/src/ape/c++/unrar`, which
compiled two files and stopped on `strfn.cpp:538` with
`identifier "va_copy" is undefined`.

**Why it is a probe and not a fix.** `va_list` one line above it is fine,
and so are `va_start`, `va_arg` and `va_end` elsewhere in the same file —
so a `<stdarg.h>` was found and read, and the one read defines everything
except `va_copy`. And **every reading of the tree says that cannot
happen**: `amd64/include/ape/stdarg_arch.h` defines `va_copy`, both
wrappers chain to it, `mount-include` binds them and `apexp-sh` runs it,
nothing else defines `__STDARG` or ships a second `stdarg.h`, and unrar
reaches the header through the `_UNIX` arm that `raros.hpp` turns on by
default. *The recorded tally for mechanisms guessed from code alone is
about one in eight, and this is exactly the position that rule is for.*

**It is built to answer in one command, three ways.**
`--trace_includes` names the file cpfe actually opened, which separates
"read somebody else's header" from "read none and used builtins" outright;
`--list_macros` says what is defined rather than what ought to be; and the
`PROBE_` dump lines show each subject bracketed, so expanded and
unexpanded cannot be confused.

***AND THE C SIDE IS THE HALF THAT MAKES IT WORTH KEEPING.*** `pcc`
searches the same two header roots in the same order as `eccp` passes
them, so running both gives a split a single run cannot: **C right and
C++ wrong** is cpfe's include search or its builtins; **both wrong** is
the header or the bind, and would have been true for every C program all
along, since nothing in this tree has needed `va_copy` before. *A probe
that can only ask one of two toolchains answers half a question.*

***AND THE WHOLE DUMP DESIGN WAS WRONG, WHICH THE FIRST VM RUN
SHOWED.***  The `PROBE_x [subject]` lines were to be read after the
preprocessor and were guarded behind a `-D` so a compile would not see
them -- and the instruction said to pass that `-D` with `eccp -F`.
**`-F` is not a preprocess**: it is cpfe doing a FULL TRANSLATION that
stops before `cc`, so the guarded lines were compiled after all and the
run reported the probe's own syntax. *`eccp` had no `-E` at all* -- a
C++ driver without a preprocess-only mode cannot be asked what a header
expanded to, which is the only question this probe has. It has one now.

**And the dump had a third weakness the same run demonstrated**: the
second question was lost to a PARSE CASCADE. Line 115 answered
`__STDARG`, line 116 came back as `expected a ";"` and said nothing --
and that was the question separating "the wrapper ran and the arch
header was not found" from "nothing was read". *A probe that asks
several questions in one file must not let the first answer destroy the
rest.*

So it is a **runnable program**: every question an `#ifdef` inside
`main` printing its own line, all reached in one run, and the file
compiles whether or not `va_copy` exists. The one case that must fail
without it is behind `-DCXX_STDARG_PROBE_USE`, opt-in, because the point
of the rest is to REPORT the absence rather than die of it. Checked on
the host in both languages first: `g++` and `gcc -std=c89 -x c` each
reach all three sections.

***AND IT ANSWERED*** -- `__STDARG` undefined, so neither APExp's
`stdarg_arch.h` nor stock 9front's (same guard) was read, while
`va_list` is a type cpfe enters itself (`symbol_tbl.c:33309`) and
`va_start`/`va_arg`/`va_end` are its builtins. *Four of the five names
work with no header at all*, which is why only the fifth failed.

**And it is `cxxapp-host.sh`'s stated limit biting for the first time.**
That harness compiles against the **host's** C headers — its own header
says so — and glibc's `<stdarg.h>` has `va_copy`, so all 49 unrar files
compiled clean there and always will. *A harness that compiles a package
against a different C library has measured the C++ and nothing else.*
The limit was written down a round before it cost anything, which is the
only reason this was one line to recognise rather than a round to find.

***AND THE LINE THAT NAMED THE MECHANISM WAS `va_start IS A MACRO`.***
With no header read, a macro can only be cpfe's -- and a BUILTIN is not
a macro, which is exactly what an `#ifdef` separates and what the
previous paragraph's "cpfe supplies them" did not. `preproc.c:15496`
intercepts `#include <stdarg.h>` and sets
`actual_include_was_suppressed`: **no file is opened and the search
never happens**, so the search order, the binds, the wrapper and the
header were all innocent. `va_copy` is then gated on
`va_copy_macro_allowed`, which has no C++ arm and no option.

***AND SECTION 3 WAS THE FINDING.*** `sizeof(va_list)` is 24 -- cpfe's
own, folded -- against APExp's `char *`, which is 8; a disagreement
that bites only in a `...` function DEFINED in C++, which nothing built
through `eccp` had run. **So section 4 exists**: vararg functions
defined and called here, `int` and `double` interleaved because the two
travel differently on amd64, and a `va_copy` arm behind `#ifdef` so the
file still builds without it. *The prediction is written down* --
`__STDARG` defined, five macros, `sizeof` 8, section 4 unchanged -- and
**section 4 being right both ways would mean the 24-byte `va_list` was
never reached**, which is a result rather than a disappointment.

**The C89 host arm is a free control for the new `#ifdef`**: glibc's
`va_copy` is C99, so `gcc -std=c89` does not define it and the
`probe_twice` arm reports itself skipped -- the same shape the VM
showed, from a compiler that is known good. Both arms reach all four
sections with 0 diagnostics under `-Wall -Wextra`.

**Two instrument faults in the one run.** `eccp` had **no `-H`**, while
the comment above its own `-E` block said `-H` was passed through by
the `--*` case -- false, since `-H` does not begin with `--`, so the
catch-all answered `unrecognised argument` and the one command that can
name the files a header search opened could not be given. *A claim in a
comment about which arm handles something is a claim like any other.*
And **`pcc` will not compile a `.cpp`**: it dispatches on the suffix
and answers `cc: no files to compile or load`, exiting having done
nothing, with a message that reads like an empty argument list rather
than a refusal -- so the C half needs `cp ... /tmp/sp.c` first. *A run
that compiled nothing and a run that found nothing wrong both print
almost nothing.*

### `cxxapp-host.sh --cnames`: which APE header declares each C name

**The question `apfunc-sweep.py` cannot ask.** That sweep has three
states -- defined, declared-only, absent -- and `getpass` is
**defined**, naming `lib/ap/plan9/getpass.c`, which is the all-clear.
unrar's `consio.cpp:203` failed on it all the same, because the only
declaration was in `<libv.h>`, the Plan 9 / V10 header no portable
program includes. ***A capability can be present, implemented and
declared and still be unreachable***, and the three states have no way
to say so -- the fifth blind spot, after the fourth (`lchown`,
`towlower`, `towupper`: declared and then `#define`d over).

*A sixth turned up in the same pass*: `signal` reads `declared`, and
`signal.c:61` defines it as
`(*signal(int sig, void (*func)(int)))(int)` -- **a function returning
a function pointer has its name inside the declarator rather than at
the start of it**, so the definition pattern misses it. All three
blind spots report a name as LESS available than it is, which is the
safe direction for a sweep that does not gate.

So `--cnames` compiles the package's objects for real (not
`-fsyntax-only`), takes `nm -u` minus their own definitions, and for
each plain-C name asks which header under `sys/include/ape` or the
arch root declares it: `NONE`, `ELSEWHERE` (declared, but only where a
portable program will not look), or silent. **Reports, does not
gate** -- `hosthelper-sweep`'s reason, since an `ELSEWHERE` may be a
deliberate Plan 9 extension.

unrar: **95 plain-C names, 0 `NONE`, 0 `ELSEWHERE`.** One measurement
in place of one VM round per missing name, which is what
`php-mirror --undefined` was worth eight times over.

**Limit, and it is the harness's own**: the names come from a g++
build against the HOST's C library, so a function glibc renames
(`__isoc23_wcstol`, `__errno_location`) appears under a name APExp
never has, and one glibc defines as a macro does not appear at all.
`__`-prefixed names are dropped for that reason. *Sound for "is this
name reachable from an APE header", not for "is this the complete
set".*

***ITS FIRST RUN HAD TWO FAULTS AND BOTH REPORTED THE RIGHT ANSWER AS
A FINDING.*** `POSIXH` is written across several lines, so its
separators are **newlines** and the `*" $h "*` membership test never
matched -- `string.h`, `time.h`, `wctype.h` and `pwd.h` all came back
`ELSEWHERE`. And glibc's LFS aliases (`lseek64`, `stat64`, `open64`,
`readdir64`, `statvfs64`) came back `NONE`, though APExp's `off_t` is
already 64-bit and no such name exists or is wanted. **Nine missing
names and eleven unreachable ones, every one of them the
instrument's** -- and *a clean first run would have been believed on
sight*. The LFS case is recognised by the STEM resolving rather than
by the suffix, so a real name ending in `64` is still reported.

**Control is EXTERNAL**, like `truefalse-sweep`'s and for the same
reason: the finding it was built on is fixed, so `HEAD` cannot show
it. Staging the pre-fix `sys/include/ape/unistd.h` and re-running
answers `ELSEWHERE getpass -> libv.h`, `1 only elsewhere`, against `0`
on the current tree. Run and recorded.

### `apconst-xcheck.py`: does an APE prototype drop a `const` glibc has

**A host cross-check, not a sweep, and it REPORTS.** It came from
unrar's `find.cpp:122`, where `lstat(FindMaskA.c_str(), &st)` failed
because `<sys/stat.h>` declared `lstat(char *, struct stat *)` while
`stat`, `chmod`, `mkdir`, `unlink` and `access` in the same two
headers all say `const char *` -- which is POSIX for all six.

***A C++ ERROR AND NOTHING ELSE.*** C converts `const char *` to
`char *` with at most a warning, so every C caller in the tree
compiled and ran; C++ refuses outright. *The port that first reaches a
header is the one that measures it*, the same shape as `<wchar.h>`
having no `extern "C"` guard.

**A bare grep cannot ask this.** There are 30 `char *` parameters in
these headers and nearly all are CORRECT: `fgets`, `setvbuf`,
`getpwuid_r`, `strerror_r`, `ctime_r`, `mktemp`, `mkdtemp` and
`putenv` all take a non-const `char *` in POSIX itself, because the
buffer is an output or the string is retained. *A list that cannot
tell those from `lstat` is a list nobody reads twice.*

So it needs an oracle, and **`gcc -aux-info` is one** -- it dumps
every declaration a translation unit saw, with the real types. **The
comparison is CONST-NESS ONLY, position by position**, never the types
themselves, which sidesteps `mode_t` against `__mode_t` and every
typedef difference between the two libraries at once. Both directions
are reported and they are different findings: **22 drop a const glibc
has** (the class that breaks C++ callers) and **5 are stricter than
glibc** (`execv`, `execve`, `execvp`, `getopt`), which is almost
always fine.

**unrar reaches only one of the 22**, `utimensat`, and there it passes
a non-const array into a const parameter, which always converts -- so
`lstat` was the only one blocking anything. The other 21 are a round
of their own: each needs its implementation moved too, and *a header
change that cannot be compiled on the host is not a change to make
beside a fix someone is waiting for.*

**It does not gate because glibc is not POSIX**, and `basename` proves
that limit is real rather than a hedge: glibc has **two**, POSIX/XPG's
`char *basename(char *)` in `<libgen.h>` (non-const, because it may
modify in place) and GNU's `const char *basename(const char *)` in
`<string.h>`, and `-aux-info` reported the GNU one. **APExp's
non-const declaration is the POSIX one and is correct; the oracle is
what is wrong there.** One `EXEMPT` entry, named with its reason --
*an exemption with no reason is indistinguishable from a bug someone
got tired of.*

Other limits, in its own header: only names declared by BOTH are
compared, so most of `<libv.h>` is invisible; a differing parameter
COUNT makes a prototype not comparable and it is counted, never
guessed at; a function-pointer parameter refuses the whole prototype
rather than mis-splitting on its commas; and it reads the generic
header root only. Comments and string literals are blanked before
parsing -- `truefalse-sweep`'s lesson, paid for a third time.

**Control is EXTERNAL**, like `truefalse-sweep`'s and `--cnames`': the
finding is fixed, so the tree cannot show it. `--control` re-reads the
header, **refuses to run if `lstat` is not currently const** -- since
then it could not distinguish anything -- and compares the pre-fix
spelling against the oracle. It fires.

## `lzmacrc-xcheck.{c,sh}` — the one whose control printed the VM's own bytes

**From** the xz half of the archivers item: every correctly made `.xz`
file answered `Compressed data is corrupt` while APExp's own
round-tripped. The field had already been named by
`archive-roundtrip` section 5c — a FIXED 78-byte input compressed on
the VM, the bytes dumped, and the stream-header CRC32 came back
`00 00 ff ff` where it must be `e6 d6 b4 46` — so what this instrument
had to settle was the MECHANISM, and it did it on the build host in
one command.

**Why the host is sound here with no reservation.** A CRC is a pure
function of its input. No ABI, no `long` width, no struct layout, no
`sizeof` enters the answer, so the usual *sound for compile-time
questions, void at run time* bargain (`hostkencc`, `edgbaked-xcheck`)
does not apply: a wrong answer on the host is a wrong answer on the
VM. This is the shape the main notes mean by "reach for a cross-check
whenever the thing being tested is a pure function of its input", and
it is the clearest case in the tree.

**The subject is the real source, with nothing extracted.** The script
compiles `liblzma/check/crc32_small.c`, `crc64_small.c`,
`crc32_fast.c` and `crc64_fast.c` with gcc, and **derives
`INCLUDES`/`DEFS` from `sys/src/ape/lib/lzma/mkfile` with sed**, with
a gate if a variable comes back unexpanded — `php-mirror.sh`'s rule,
since a harness carrying its own copy of a flag set measures the copy.

	small (config as it was):  crc32=ffffffff  crc64=ffffffffffffffff
	fast:                      crc32=cbf43926  crc64=995dc9bbdf1939fa
	want:                      crc32=cbf43926  crc64=995dc9bbdf1939fa

**There IS an oracle and it is not a second liblzma.** `"123456789"`
is the published check vector for both algorithms, and the xz
stream-header constant is a third datum nobody here chose. Python's
`zlib.crc32` agrees with the first and third independently — which is
how section 5's longer cases were sized, and ***two of the three
values I wrote down by hand were wrong and the oracle refuted both
before the file shipped***: the 64- and 63-byte `0x01` cases. *That is
the "check a new test against gcc first" rule, one layer down: check
the expected VALUES against something that already knows them.*

**It gates on WHICH ARM the mkfile selects**, which is a different
question from the arithmetic. Upstream's `check/Makefile.inc` is an
either/or on `COND_SMALL`; this tree listed both, so `lzma_crc32` had
**two definitions in one archive** and the first member won the link.
Both listed is a FAIL in its own right, with no compiling at all.

**Its control replays the pre-fix build** — `HAVE_FUNC_ATTRIBUTE_CONSTRUCTOR`
forced back on over the `_small` sources, whose
`__attribute__((__constructor__))` is commented out in this tree — and
it reads the DIAGNOSTIC rather than the status, demanding sections 1a,
3a and 3b by name (`cxxlib-host.sh --instantiate`'s lesson: a control
that fires for the wrong reason is worse than one that does not fire).
***It prints `(got 0xffff0000; the bytes an xz file would carry are
00 00 ff ff)`*** — the VM's own four bytes, reproduced on the host.
**An absence of failures says only that something changed; a control
that reproduces the observed bytes identifies the bug.**

**Section 3 adds no coverage and that is deliberate.** Section 2
already fails for a zero table; section 3 names the SHAPE — a zero
table makes the answer `~(~0 >> 8n)`, a function of the LENGTH alone,
`0xFFFF0000` at two bytes and `0xFFFFFFFF` at four or more — so a
future regression reports *the table was never initialised* instead of
*CRC32 is wrong*. **Attribution, not detection.**

**The recorded control value is 11 failures, every assertion in the
file.** The prediction written down first was 7, on the reasoning that
section 4b's two-piece CRC64 identity would hold trivially for a
constant answer. It does not — the seed is folded in — and the number
here is the measured one.

## `hostkencc/ocaml-mirror.sh` — the one whose findings looked like its own limit

**From** ocaml 4.06.1 having never completed a build, where every round
cost a VM rebuild to learn about one compile error. byterun is the C
runtime — 48 translation units over `caml/*.h`, the plan9 overlay's
`m.h`/`s.h` and a short list of libc headers — so gcc can answer the
compile-time questions here.

**Cost**: it found four things and three of them were already found by
hand that same round. The fourth is the one that matters, and it is
`HAS_STDINT_H`: 48 of 48 files failing with `conflicting types for
'int64_t'`, which is **character for character what this family of
harness warns about as its own LP64/LLP64 limit**. Dismissing it would
have been the obvious reading. `caml/config.h:75` typedefs the C99 types
`#ifndef HAS_STDINT_H`, the overlay's `s.h` answers nine `HAS_*`
questions and never that one, and APE has a conforming `<stdint.h>` — so
ocaml defined `int64_t` itself. *The errors that look most like the
instrument's limit are the ones to read before dismissing.* One line took
it from 1 of 48 to 48 of 48.

**Derived, not transcribed.** The `jumptbl.h` sed comes out of
`cmd/ocaml/mkfile` by sed, so a change to that rule is a gate failure
here, and `version.h` is computed from `VERSION` the way
`make-version-header.rc` does — including the awk, which exists so a
minor of `08` or `09` is not written into C as an invalid octal
constant. It also asserts the three bogus `jumptbl.h` labels absent **by
name**, because they are valid C and no compile can see them.

**Its control is a staged `s.h` with the one `#define` removed**, since
the fix is in a tracked file and `HEAD` cannot show the finding. It
demands that every failure be on `conflicting types for 'int64_t'`
specifically — a control that accepts any failure would fire for a typo
in the staging.

***And its first run reported `CONTROL DID NOT FIRE`, which was the
instrument's own fault.*** `caml/config.h:23` is `#include "s.h"`, a
PLAIN include, so it resolves against config.h's own directory and then
the `-I` list; the staged copy had been put at `ctl/caml/s.h`, where
nothing looks. **A control placed where the compiler does not search
reports the finding as absent**, which is indistinguishable from the fix
being unnecessary. 47 files now.

**Sound for** whether a file compiles, for diagnostics, and for A/B of
two builds of one source. **Void for** anything keyed on `long` being 4
bytes, and void at run time — `m.h` answers the width questions for the
target, so a host run says whether the sources are consistent with those
answers, never whether the answers are right.

**Deliberately excludes** `otherlibs/unix` and `otherlibs/str`: socket,
termios, directory and signal glue written against APE's headers, so a
gcc compile of them measures glibc.

## `sizeofneg-test.c` — the one whose subject the host harness cannot see

**From** ocaml's `boot/ocamlc` dying at `fault read addr=0x100b77bc8`.
`caml/mlvalues.h:174` is `Tag_val(val)` = `p[-sizeof(value)]`, C's
64-bit `0xFFFFFFFFFFFFFFF8` wrapping to `p-8`; kencc negates in 32 bits
and zero-extends, giving `p + 4294967288`, and
`0xb77bd0 + 0xfffffff8 == 0x100b77bc8` exactly.

**Why a test rather than a note or a sweep.** It is the third symptom of
one root (`sizeof` is 32 bits here) after php's 4GB `exit()` and the
missing-prototype truncation, and the first that produces a wrong
*address*; it is silent, with the fault landing far from the macro; and
**the host harness is blind to it** — `hostkencc`'s `6c` has a 64-bit
`long`, so `sizeof` is 64 bits there and both spellings are correct.
`ocaml-mirror.sh` answers `compiled 48, errors 0` before and after the
fix. *That is the "UNSOUND for anything keyed on `long` being 32 bits"
limit biting in the exact place it was written down for, and it is why
this has to run on the VM.*

**The sweep was measured and declined.** A tight grep for unary minus on
`sizeof` — in a subscript, after `=`, or parenthesised — over every
`.c`/`.h` under `sys/` finds **one file in the tree**. The 536 loose
hits are binary `a - sizeof(b)`, which is fine: subtracting 8 is 8 at
any width. One occurrence is not a population, so the standing guard is
this test.

**Sections.** 1 is the bare upstream spelling and 2 negates into a
variable first, which separates "the index expression is 32-bit" from
"the subscript conversion is wrong" — two bugs that would both fail 1.
3 is the workaround every caller here must use. **4 checks it is still
an L-VALUE**, which is why the fix cannot be a helper function: ocaml
assigns through `Tag_val`. **5 is the control** — the non-negated
`p[sizeof(value)-1]`, which must pass, since if it failed the claim
would be about `sizeof` in subscripts generally rather than about the
negation. 6 states the arithmetic with no pointer in it, so the reader
sees `0xFFFFFFF8` directly.

**0 failures on gcc** with `-Wall -Wextra`; 1, 2 and 6 are expected to
fail on APExp until the compiler deviation is taken, and 3, 4 and 5 must
pass on both.

### `sizeofneg-test.c`: its first version passed for the wrong reason

Sections 1 and 2 read `(long)(&p[-sizeof(value)] - p)` and asserted
`-8`. **`long` is 32 bits on this target**, so a genuinely wrong
address `p + 4294967288` gives a 64-bit pointer difference of
4294967288, which truncates to `0xFFFFFFF8` and reads back as `-8` —
*the same number the correct address gives.* The test reported
`PASS 1`, `PASS 2`, `FAIL 6` on the VM, which reads as "the subscript
is fine and only the raw value is wrong", i.e. as a refutation of the
ocaml diagnosis. It was the width bug measuring itself.

**A pointer difference cannot measure a pointer bug on a target whose
`long` is narrower than its pointers.** Addresses are compared as
`unsigned long long` through a `size_t` cast now — 64 bits on both
compilers, which is the one width this file may rely on — and a new
section 2b writes a byte and READS IT BACK through the bare subscript,
which no arithmetic can disguise and which faults outright if the
address is 4GB out. Still 0 on gcc.

*The file's own header already carried the warning about checks that
pass for the wrong reason.*

### `sizeofneg-test.c`, sections 6b and 6c — when the pattern was narrower than the family

The file was built as a standing guard *instead of* a sweep, and the
reason was a number: a tight grep for unary minus on `sizeof` answered
**one occurrence in the whole tree**. One site is not a population, so a
sweep would have had nothing to find and no positive control.

That reasoning was sound and the pattern was too narrow. The next crash
in the same port was the same root with **no minus sign anywhere near
`sizeof`** — `interp.c:591`'s `accu = env + *pc++ * sizeof(value)`,
where the negative arrives in a *variable* and meets `sizeof` through a
multiply. No grep for `-sizeof` can match it.

**The lesson is about the pattern, not the bug.** *The family is "a
negative value meets `sizeof` in an expression"*, and a pattern narrow
enough to give a clean sweep is narrow enough to miss the next member.
The honest form of the earlier note would have been "one occurrence of
*this spelling*", which is a weaker claim than the one that got written
down.

**What the re-sweep did and did not settle.** Asked on the wider shape —
every product of `sizeof` under `byterun` — it is still one site, and
now measured rather than assumed: 30-odd hits across `alloc.c`,
`array.c`, `backtrace*.c`, `bigarray.c`, `compare.c`, `debugger.c`,
`finalise.c`, `fix_code.c`, `floats.c`, `freelist.c`, `globroots.c`,
`intern.c` and `ints.c`, every one with a count, a length, a dimension,
a pointer difference or a shift width on the other side. `interp.c:596`
and `:604` take the literal `2`, so their 32-bit product is 16 either
way and positive. *So the conclusion survived and the route to it did
not*, which is the shape to recognise rather than the one to be relieved
by.

**6c is the load-bearing half**, as section 3 is for the other
spelling: it asserts the workaround (`k * (long long)sizeof(value)`),
so a run that shows 6b failing and 6c passing says the fix applied to
ocaml is a fix. 6b carries the VM's own `env` (`0x65a3b0`) and prints
`0x65a3a8`, the fault address's low 32 bits, so the number in the
output is the number in the crash.

Neither section can go after 7, which dereferences and can kill the
process; both are pure integer arithmetic, so they sit between 6 and 7.


## The process and signal tests of 0.7

Each was written on the local 9front (`docs/notes/local-9front.md`) and
passes there; the head of each file says which bug it came from.  In short:

| test | the question |
|---|---|
| `faultsig-test` | does a fault reach a SIGSEGV/SIGFPE/SIGILL handler, and does `wait()` name it |
| `fork-thread-test` | can a program with threads `fork()`, and quickly |
| `pthread-exit-test` | do all threads end when the process does |
| `helperproc-test` | are the processes behind `select()` and `listen()` invisible, and gone afterwards |
| `getcbuf-test` | does `getc()` read ahead, and give back what was not used |
| `select-race-test` | does `select()` miss a writer that leaves at the same moment (argument: rounds) |
| `sigmask-test` | do blocked signals wait, and do `sigpending`, `sigsuspend`, `sigwait` see them |
| `pthread-fd-test` | does a descriptor that one thread opens or closes exist, or not, in the others |
| `fdleak-test` | does any of 26 kinds of call leave a descriptor open |

`helperproc-test` and `select-race-test` find races, so run several copies
at once: that is how the faults behind them were first seen.

Others of 0.7:

| test | the question |
|---|---|
| `inet6-test` | IPv6 callers of an IPv4 listener, `inet_ntop`'s short form, `getaddrinfo` without a host |
| `vla-test` | has a variable-length array storage of its own; also with `pcc -N` |
| `inline-test` | does an expanded `static inline` do what the call did (cases 22-25: a discarded result, `alloca`) |
| `zstd-lzip-test` | does what zstd and lzip compress come back |
| `chicken-test.scm` | compiled with `csc` and interpreted by `csi` |
| `ocaml-ladder`, `ocaml-suite` | eight rungs, and upstream's own tests |

Bit-fields (0.8):

| instrument | the question |
|---|---|
| `bitwide-test` | more than 32 bits, unnamed ones, the declared type as unit, values, promotions, enums |
| `bitrand-test` | 36 random functions with clang's answers; `bitrand-gen.py` makes others |
| `bitlayout-xcheck.py` | host, GATES: random structs, gcc against kencc and (`CPFE=`) EDG |

`sualign-model.py`, `bitinit-model.py` and `bfmove-sweep.py` ask about `sualign()` and
`gbitagg()` as they were before 0.8; that code is gone. `hostkencc.sh` kept its `y.tab.c`
when `cc.y` changed, so a grammar change seemed to do nothing.
