# kencc: compiler patch history and technical details

Split out of `CLAUDE.md` (2026-09). Everything the Plan 9 C compilers
(`sys/src/cmd/cc`, `[1-9]c`, `[1-9]l`, `cpp`) have been patched for, the bugs
behind each patch, and what each one cost. Read this before touching
`sys/src/cmd/`.

Cross-references to "the section above" or "below" may now point into a
sibling file under `docs/notes/`; `CLAUDE.md` has the index.

---

## Compiler Patch History and Technical Details

This section documents the patches applied to `sys/src/cmd/` during the
2025-2026 development cycle, the bugs they fix, and the principles behind them.
It is intended to help Claude Code continue this work without re-deriving
solutions from scratch.

### Critical Bug Fixes (already committed)

#### ABI: typesuvinit[] — TVLONG/TUVLONG removed (cc/sub.c)
`TVLONG`/`TUVLONG` were incorrectly in `typesuvinit[]`, causing all vlong-returning
functions to use the struct-return calling convention (hidden pointer parameter).
This corrupted the ABI of all binaries including 6l itself.
**Fix:** `int typesuvinit[] = { TSTRUCT, TUNION, TCFLOAT, TCDOUBLE, -1 };`

#### Register allocator: maxregion=600 (all *c/reg.c)
`maxregion` was set to 300 (reduced during a rebase), triggering an
`allocn()` crash when compiling large functions like `yyparse`.
**Fix:** Restore `maxregion = 600` in all arch `reg.c` files.

#### CLOCAL missing from naddr() (all *c/txt.c) — THREE locations per file
Function-local `static` variables get class `CLOCAL` (not `CSTATIC`) in `adecl()`.
All arch compiler `naddr()` functions only handled `CSTATIC`, so `CLOCAL` hit
the `bad:` label producing "bad in naddr: NAME" errors.
**Fix:** Add `|| n->class == CLOCAL` / `|| s->class == CLOCAL` at three spots
in each arch's `txt.c`:
1. Global emit loop: `s->class != CSTATIC && s->class != CLOCAL`
2. naddr ONAME case: `n->class == CSTATIC || n->class == CLOCAL`
3. gpseudo D_STATIC selection: `s->class == CSTATIC || s->class == CLOCAL`

#### ar duplicate-symbol abort (ar.c)
Plan9 `ar r` aborted the entire operation on the first duplicate text symbol,
leaving 150+ critical members missing from `libap.a`.
**Fix:** In `rcmd()`, reset `dupfound=0` per member and `continue` rather than
aborting. `libap.a` grew from ~3.5MB to ~6.2MB.

#### Compound literal lvalue (cc/dcl.c, cc/com.c)
`&(type){...}` produced "not an l-value" errors.
**Fix:**
- `dcl.c` `compoundlit()`: `if(!iscmplx(t->etype) && !typesu[t->etype]) seq->addable = 1`
- `com.c` OCOMMA case: same guard for `n->addable = r->addable`
The `iscmplx`/`typesu` guard is critical — without it, complex number OCOMMA
nodes get `addable=1` causing "unknown type in regalloc: UNION" errors.

That guard left `&(struct S){...}` still failing, because struct/union
literals are exactly the ones the guard excludes. **Fix (2026-08):** the
`OADDR` case in `com.c` `tcomo()` now hoists the comma first —
`&(a, b)` → `(a, &b)` — so the `OADDR` lands on the hidden temporary's
`ONAME`, which is addressable whatever its type, and the l-value test is
never reached. Only fires when `l->op == OCOMMA` and the right operand is
already addable and not a bit field. Covered by
`sys/lib/tests/compound-literal-test.c`. Found via gnulib `randperm.c`,
which passes `hash_remove(sv, &(struct sparse_ent_){i, 0})`.

### C99 Feature Status (complete)

All C99 items are implemented. Key patches in `sys/src/cmd/cc/`:

| Feature | Files | Notes |
|---------|-------|-------|
| `\uXXXX` universal chars | `lex.c` escchar() | Returns Rune, runetochar() encodes UTF-8 |
| Binary literals `0b` | `lex.c` tnum: | Already present |
| Digit separators `1'000` | `lex.c` all 8 numeric loops | incl. float: casedot/casee/casedothex/casep |
| `_Static_assert` | `lex.c` itab, `cc.y` prog+slist+edecl | 3 scopes: file, function, struct body |
| `nullptr` | `lex.c` LNULLPTR, `cc.y` pexpr | OCONST with types[TIND], vconst=0 |
| `typeof`/`__typeof__` | `lex.c` LTYPEOF, `cc.y`, `com.c`, `sub.c` | Was SILENTLY SWALLOWED before — corrupted all __typeof__ uses |
| `_Alignof`/`__alignof__` | `lex.c` LALIGNOF, `cc.y`, `com.c` | Was swallowed; now returns align(1,T,Ael1) |
| `[[attributes]]` | `lex.c` case '[' | Depth-counts [[ to ]] |
| `__builtin_*`, `__atomic_*`, `__sync_*`, `_Atomic` | `builtin.c` | See the last section |
| `_Generic` | `lex.c` LGENERIC, `cc.y` | See _Generic section below |
| `#elifdef`/`#elifndef` | `cpp/cpp.h`, `cpp/nlist.c`, `cpp/cpp.c` | Also fixed skipping-block dispatch |
| `static_assert` | `lex.c` | C23 alias for _Static_assert |
| `alignof` | `lex.c` | C23 alias for _Alignof |
| `typeof_unqual` | `lex.c` | C23 alias for typeof (qualifier stripping not yet implemented) |
| main() implicit return 0 | `cc/pgen.c` | C99 §5.1.2.2.3; synthesises gen(&ret) with zero |
| non-void fall-off warning | `cc/pgen.c` | Was error; now warn (use -B to suppress) |

**Named initializers for static aggregates (17b):** Works — the localeconv.c
error was caused by missing struct members in `locale.h`, not a compiler bug.
One real bug found later, in the *scope* a designator is resolved in: see
"Designators are relative to the enclosing brace list" below.

**Anonymous struct/union:** Fully implemented in existing `dcl.c`+`sub.c` —
`edecl()` accepts `sym==S`, `sualign()` assigns correct offsets, `dotsearch()`
recurses into anonymous members. No compiler changes needed.

### _Generic Implementation (C11 §6.5.1.1)

Location: `sys/src/cmd/cc/cc.y` (grammar + `generic_select()` helper function)

**Design:** Handled entirely in the grammar action, not in `tcom()`, to avoid
type-checking unselected branches (which may reference wrong-type functions).

Association list: OLIST of OCAST nodes where `->type` = association type
(T = null for `default:`), `->left` = value expression.

`generic_select()` at end of `cc.y` after the final `%%`:
1. Calls `generic_ctrl_type()` to apply lvalue conversion (array→ptr, func→ptr, strip qualifiers)
2. Walks OLIST using `sametype()` for matching
3. Returns matching `->left` node, or `default:` value, or Z on no match

**Token:** `LGENERIC` in `lex.c` itab and `cc.y` `%token`.

### typeof Implementation

**Critical:** `__typeof__` was previously in the swallow block alongside
`__attribute__` — the entire argument `(expr)` was consumed and discarded,
so `__typeof__(int) y;` became `y;` with no type. This silently corrupted
ALL declarations using `__typeof__`.

**Fix:** Remove `__typeof__`/`__typeof` from swallow block. Add `LTYPEOF`
token. Two grammar contexts:
- `uexpr: LTYPEOF '(' cexpr ')'` → OTYPEOF node (for `sizeof(typeof(x))`)
- `complex: LTYPEOF '(' cexpr ')'` → calls `complex($3)`, returns `$3->type`
- `complex: LTYPEOF '(' tlist abdecor ')'` → `dodecl(NODECL,...)`, returns `lastdcl`

`OTYPEOF` in `com.c`: evaluates child type, collapses to typed zero OCONST.
`OTYPEOF` in `sub.c`: added to no-side-effects list and opname table.

### C11/C23 Task List

**Done:** `_Static_assert`, `nullptr`, `[[attributes]]`, `#elifdef`/`#elifndef`,
`_Alignof`/`_Alignas`(query), `_Generic`, `typeof`, `static_assert`, `alignof`,
anonymous structs/unions, digit separators (all 8 loops), `__builtin_*`, `_Atomic`,
`auto` type deduction.

**Not yet done (priority order):**
1. `typeof_unqual` qualifier stripping (currently alias)
2. `_Alignas` in declarations (layout effect; `_Alignof` query works)
3. `_Atomic`: done in 0.8
4. `_Generic` is done; `tgmath.h` now exists using it
5. Digit separators in float exponent (casep loop) — verify
6. `constexpr` objects (C23)

### `auto` Type Deduction (C23 §6.7.10.2)

Location: `sys/src/cmd/cc/cc.y`

**Design:** New `autoadlist` non-terminal entered when LAUTO appears without an
accompanying explicit type specifier. Avoids the mid-rule action timing problem in
the existing `adlist` rule by parsing the full declarator and initializer before
calling `dodecl`.

**How it works:**
- `auto x = expr;` — `complex(expr)` is called to type-check the initializer, then
  `auto_deduct_type()` extracts the type and strips top-level const/volatile (§6.7.10.2).
  `dodecl(adecl, CAUTO, deduced_type, xdecor)` is called with the real type.
- `auto *p = ptr;` — `dcl_ind_depth()` counts OIND levels in the declarator;
  that many TIND layers are stripped from the initializer type before `dodecl` wraps
  them back. Net result: `p` gets the initializer's pointer type.
- `auto x;` (bare, no init) — backward compat: declares `int` (C89 §6.7.1).
- `auto x = e1, y = e2;` — multiple deductions in one declaration.
- `for(auto x = ...; ...)` — supported via `forexpr: LAUTO autoadlist`.

**LALR(1) conflicts:** LAUTO + LNAME/`*`/`(` creates a shift-reduce conflict with
the existing `ctlist adlist` path (where `LAUTO → cname → ...`). Yacc's default
shift-preference picks `autoadlist`, which is correct. For `;` after LAUTO, only
the cname reduce applies (no conflict), so `auto;` still parses normally.

**Limitation:** `auto int x = 5;` (bare auto with explicit type) now causes a parse
error — this syntax is invalid C23 anyway and was never written in practice.

---

### Build order for compiler changes
```
cd sys/src/cmd/cc && mk nuke && mk install   # regenerates y.tab.h
cd sys/src/cmd/6c && mk nuke && mk install   # (and all other *c dirs)
cd sys/src/cmd/cpp && mk nuke && mk install
```
`cc` must build first because `y.tab.h` (with token defines like `LTYPEOF`,
`LALIGNOF`, `LGENERIC`, `LNULLPTR`, `LSTATICASSERT`) is consumed by `lex.c`
in each arch compiler.

### CLOCAL vs CSTATIC
Inside a function, `static` variables get class `CLOCAL` (not `CSTATIC`).
Every arch's `txt.c` must handle both. There are three locations:
global emit loop, naddr ONAME case, gpseudo D_STATIC selection.

### ar duplicate-symbol handling
The `ar` tool's `rcmd()` must use per-member `dupfound` reset + `continue`
(not global abort). The arch/amd64 directory builds last specifically so
assembly implementations overwrite C port versions via the duplicate-skip mechanism.

### typesuvinit[] — do not add TVLONG/TUVLONG
Adding `TVLONG`/`TUVLONG` to `typesuvinit[]` in `cc/sub.c` breaks the entire
ABI by making vlong-returning functions use struct-return convention.
The correct content: `{ TSTRUCT, TUNION, TCFLOAT, TCDOUBLE, -1 }`.

### Integer rules applied to floating point (FIXED)

Three bugs of one shape, all found by musl's `asin()`, all silent. When
something floating-point is subtly wrong, ask whether an integer rule
has been applied to it.

**`double op float` was computed in FLOAT.** `cc/sub.c`'s promotion
table had `tab[TDOUBLE][TFLOAT] == TFLOAT`, so the common type of a
double and a float was the **smaller** of the two -- C99 6.3.1.8 gives
it to the greater rank. The `TFLOAT` row was right
(`tab[TFLOAT][TDOUBLE] == TDOUBLE`), so `float op double` always worked
and only this direction was wrong, which is how it survived.

`asin(1.0)` returns `x*pio2_hi + 0x1p-120f` -- a double plus a float
constant whose only job is to raise `inexact` -- and the answer came
back as **float** pi/2, `1.5707963705062866`, exactly 4.371e-08 above
the double value. **Every mixed-precision expression in the tree was
quietly rounded to 24 bits**, so anything built before this is suspect,
the same warning as the 6c spill and the `bool` fix.

**`0/x` was folded to 0 for floating point.** `cc/com.c`'s `ccom()`
`ODIV` case did `if(vconst(l) == 0 && !side(r)) *n = *l;`. True for
integers; in floating point `0.0/0.0` is NaN and `0.0/-1.0` is `-0.0`.
Worse, `*n = *l` replaces the node with the **integer** constant, so the
answer was a positive integer zero. The divisor-is-zero case two lines
below already carried a `typefd` guard; this one did not.

`asin(2.0)` reports its domain error with `return 0/(x-x);`, which
folded away and returned 0.0 instead of NaN.

**`INFINITY` was `DBL_MAX`.** `<math.h>` had
`#define HUGE_VAL 1.79769313486231e+308` with `INFINITY` on top of it --
a finite number, against C99 7.12p3/p4. `isinf(INFINITY)` was false,
`exp(1000) == INFINITY` was false, and `cos(INFINITY)` computed a real
cosine of a very large angle rather than NaN. It hid unusually well:
`exp(INFINITY)` *passed*, because `exp(1.8e308)` returns `1.0+x`, which
compares equal to that same 1.8e308. `HUGE_VAL` is `Inf(1)` now, as
`NAN` was already `NaN()` -- neither is the constant expression the
standard asks for, and there is no way to write one here.

Covered by `sys/lib/tests/fparith-test.c`.

### The sign of zero was dropped everywhere (FIXED)

The fourth of that family, and the widest: **seven** separate places,
each one a test of the form `x == 0` or `x < 0` written by someone who
did not have two zeros in mind. `-0.0` compares equal to `0.0` and is
not less than it, so every ordinary test misses it and every one of
these was silent.

**Negation was `0 - x`.** x86-64 has no scalar floating-point negate, and
`cc/com.c` rewrites `-x` as `0 - x` whenever the back end says it cannot
do the operation itself -- `machcap()`. 6c's `machcap()` answered for the
integer types only (`typechlv`), so **every** floating-point negation in
the tree went through the rewrite, and `0.0 - 0.0` is `+0.0`. Unary plus
is the same shape one line above, `0 + x`, so `+(-0.0)` was `+0.0` too;
that one is now simply the operand, since floating point has no
promotions to apply.

Negation is a sign-bit flip and `6c/cgen.c` generates one: `XORPS` or
`XORPD` against a mask of `-0.0`. The mask is loaded into a register
first -- the linker lays an `FCONST` literal out four or eight bytes
aligned and the memory form of those instructions wants sixteen.
`AXORPS` had to be added to `reg.c` and `peep.c`, which knew only
`AXORPD` (`gmove` uses it to make a zero); `reg.c`'s default arm is
`diag("reg: unknown op")`, so a missing entry is at least loud.

Five more places lost the sign on the way out, and they are the reason
fixing the negation alone was not enough:

| | |
|---|---|
| `cc/scon.c` | `evconst` folded `-x` with a runtime negation, so it inherited the bug from the compiler compiling it |
| `cc/pswt.c`, `1c`+`2c` `swt.c` | `ieeedtod` tested `native < 0` before `native == 0` |
| `cc/dcl.c` | `init1` skips a **zero** static initialiser, since BSS is already zero -- and `vconst()` answers 0 for `-0.0`, because it truncates to an `int` |
| `6c/txt.c` | `gmove` made any zero constant with `XORPD` of a register against itself, which is `+0.0` |
| every `*l/obj.c` | `ieeedtof` took `-0.0` for a denormal and said `double fp to single fp overflow` |

The `dcl.c` one is the one to remember, because it is the shape that
survives every fix upstream of it: the value was folded correctly, and
then **discarded as a zero** rather than written wrongly. `static double
negzero = -0.0;` was the last case still failing after the other six
were fixed, and it fails on its own -- a file-scope initialiser never
goes through `com.c` or `cgen.c` at all.

**`fpnegzero()` and `fpnegzeroval()` are in `cc/sub.c`**, so they are in
`cc.a` and every back end has them -- `1c` and `2c` do not build
`pswt.c`, which is where they were first put. Both read or write the
sign bit through a `union { double; uvlong; }` rather than writing
`-0.0`: **kencc compiles kencc**, so a `-0.0` in the compiler's own
source would have folded to `+0.0` and the fix would only have taken
effect on the second rebuild. `evconst` is written the same way for the
same reason.

The sign of zero is not decorative. It is what makes `1/x` tell the two
infinities apart, it is the sign of every underflowing product and
quotient, and `atan2`, `copysign` and `log` all branch on it -- so
**anything doing floating-point arithmetic near zero and built before
this is suspect**, the same warning as the 6c spill and the `bool` fix.

Covered by `sys/lib/tests/fparith-test.c`, which reaches a `-0.0` by
each of the routes above separately -- a constant, a static initialiser,
a runtime negation, unary plus and the library -- because they fail
independently.

### Hex floating constants were silently zero (FIXED)

`cc/lex.c` collected the whole literal into `symb` and finished with

```c
yylval.dval = strtod(symb, nil);
```

**Plan 9's `strtod` does not parse C99 hex floats.** It reads the leading
`0`, stops at the `x`, and returns 0.0. So every `0x1.921fb54442d18p-1`
in the tree was **zero**, with no diagnostic from anything -- and hex
floats were on the "implemented" list above, because the *lexer* work
(`casedothex`, `casep`) had been done and the conversion had not.

What it cost, all of it silent:

- musl's math tables are written entirely this way. `exp_data.c`,
  `log_data.c`, `log2_data.c` and `pow_data.c` are **597 constants**,
  every one zero. Nothing had noticed only because nothing used them
  yet -- see the math section.
- `__rem_pio2.c`'s `pio4` threshold and `__rem_pio2_large.c`'s `0x1p24`
  scaling, so the **large-argument** path of sin/cos/tan was still wrong
  after those were replaced with musl's.
- A `0x1p-120f` added to a result purely to raise `inexact` is harmless
  at zero, which is why the small-argument cases looked fine. That is
  the shape of it: harmless where the constant is decorative, fatal
  where it is data.

`hexfloat()` in `lex.c` does the conversion now: mantissa into a
`uvlong`, stopped at 60 bits with round-to-nearest on the first dropped
digit, then `ldexp` by the binary exponent. Checked against `strtod` on
the build host over **every one of the 1921 hex float literals in
`ap/math`** -- all 1921 bit-identical.

The tell for this class: a constant that is *decorative* (an inexact
flag, a threshold that only picks a slower path) hides the bug, and a
constant that is *data* exposes it. When a table-driven routine is
wildly wrong and a polynomial one is fine, suspect the constants before
the algorithm.

### Mixed-signedness compound assignment (FIXED)

`E1 op= E2` where E1 is signed and E2 unsigned does the operation
**signed**. C99 6.5.16.2p3 makes it equivalent to `E1 = E1 op (E2)`, so
the usual arithmetic conversions apply to the operation and only the
result is converted back to E1's type.

```c
vlong  rv1 = -1;
vlong  rv2 = 2;
rv1 /= (uvlong)rv2;     /* gives 0; should give 0x7fffffffffffffff */
rv1 %= (uvlong)rv2;     /* gives -1; should give 1                */
```

Confirmed by `sys/lib/tests/compound-assign-test.c`, which also shows
the fully-cast and simple-assignment forms are correct — so it is `op=`
alone, not the division.

Where: `cc/com.c` `case OASDIV:` (~line 243) and `case OASMOD:` (~line
310). `arith(n, 0)` correctly sets `n->type` to the promoted type, but
then

```c
if(!mixedasop(t, n->type)) {
        if(!sametype(t, n->type)) {
                r = new1(OCAST, n->right, Z);
                r->type = t;      /* casts the RHS back down to E1's type */
                n->right = r;
                n->type = t;
        }
}
if(typeu[n->type->etype]) {       /* n->type is now t, so this misses */
        if(n->op == OASDIV)
                n->op = OASLDIV;  /* ... and the unsigned opcode is never chosen */
```

`mixedasop` only detects an integer lvalue with a *floating* RHS
(`sub.c`: `!typefd[l->etype] && typefd[r->etype]`), so a signed/unsigned
pair takes the first branch. The opcode is selected from `n->type`
*after* it has been overwritten with `t`, so it is chosen from E1's type
rather than from the type the operation is performed in.

Fixed by reading the promoted type's signedness into a local, `uns`,
immediately after `arith(n, 0)` and before those branches overwrite
`n->type`, then selecting the opcode from `uns`. Both sites; `OASMUL`
and `OASLMUL` fall into the `OASDIV` case, so `*=` is covered too.

The shift case above it needs no change and must not get one: C99
6.5.7p3 gives `E1 << E2` the promoted type of the *left* operand, so
reading the lvalue's type there is already right.

Still wrong, and a separate problem: kencc performs a compound
assignment in the lvalue's own width, casting the right operand down
first. `long x; x /= (uvlong)y;` therefore divides in 32 bits on amd64
where C requires 64. Fixing that means rewriting `E1 op= E2` as
`E1 = (T1)(E1 op E2)`, far more than choosing an opcode.
`compound-assign-test.c` reports it without counting it as a failure.

Found via cpp's `#if` evaluator, which did `rv1 /= (uvlong)rv2` to
divide unsigned. `UINTMAX_MAX / 2` came out 0, so GNU tar's

    #if ! (INTMAX_MAX <= UINTMAX_MAX / 2)

fired its `#error`. cpp no longer relies on the implicit conversion.
Any other `signed_lvalue op= (unsigned)x` in the tree is still wrong.

### Spilling a fixed register saved only the operation's width (FIXED)

`6c/cgen.c` spills AX, CX or DX where the instruction it is about to emit
can only use that register — a divide or modulo needs AX and DX, a
variable shift needs CX. The save was

```c
if(nodreg(&nod, nn, D_AX)) {
        regsalloc(&nod2, n);      /* slot sized from n, the divide */
        gmove(&nod, &nod2);       /* ... so a 32-bit save */
```

`regsalloc` takes its size from the node handed to it, and `n` is the
divide or the shift. So a **32-bit** operation spilled **four** bytes of a
register that might be holding eight, and the top half was lost. What is
live in AX at that moment belongs to some earlier part of the
expression and has nothing to do with the type of the operation being
generated.

Found in LibreSSL's Keccak:

```c
t0 = bc[(i + 4) % 5] ^ crypto_rol_u64(bc[(i + 1) % 5], 1);
```

`cgen`'s `OXOR` case evaluates the call first, because `OFUNC` has
`complex == FNX`, and it lands in AX. Then `bc[(i + 4) % 5]` needs AX for
the 32-bit `% 5`, spills it four bytes wide, and `crypto_rol_u64`'s
`uint64_t` result comes back with bits 32..63 cleared. The *identical*
call two lines below, `st[j] = crypto_rol_u64(t0, rotc[i])`, is correct —
no division beside it.

The trigger is exactly `<expression containing / or %> op <64-bit
function call>`, and `%` has to be in the **other operand**, not in the
call's arguments: an argument is evaluated before the call, so nothing
64-bit is live yet.

Fixed with `regwide()`/`regspill()` at the head of `cgen.c`: the save
uses a full-width alias of the register and an 8-byte slot, and the
narrow node is left alone because callers still need it at the
operation's own type for the result. Six sites — AX and DX in
`ODIV`/`OMOD` and in the `OAS*` forms, CX in both shift cases.

Only `6c` has this. `8c` is 32-bit, so a one-register save cannot
truncate; the RISC back-ends need no fixed register for division, and
their one `regsalloc(&nod, n)` is `OFUNC` with a discarded result, where
`n` *is* the call and its type is right.

What it cost: every SHA-3 digest was wrong, so ML-KEM was wrong, so
every TLS 1.3 handshake offering X25519MLKEM768 failed at the first
encrypted record with `bad decrypt` — while TLS 1.2 and
`-groups X25519` worked, because nothing else in a handshake uses
Keccak. **Nothing about this is Keccak-specific.** A 64-bit value live
across a 32-bit `%` is ordinary C, so anything built before this fix is
suspect and wants rebuilding.

Covered by `sys/lib/tests/rol64-test.c`, which isolates the trigger
one variable at a time, and by the Keccak vectors in
`sys/src/ape/lib/libressl/test/`.

### #include nesting limit was 20

`cpp/include.c` had the depth guard written as a bare `20`. That is a guard
against a circular include, and it also stopped LibreSSL, which reaches 20 on
an ordinary chain with nothing repeated in it:

```
pthread.h compat/pthread.h signal.h time.h compat/time.h sys/stat.h
compat/sys/stat.h unistd.h compat/unistd.h stdio_impl.h stdio.h
compat/stdio.h utf.h wchar.h string.h compat/string.h netinet/in.h
compat/netinet/in.h sys/socket.h compat/sys/socket.h  ->  b_sock.c
```

LibreSSL ships a `compat/` header for most system headers, each ending in an
`#include_next` of the real one, so every step of a normal chain counts twice.

Now `NINCDEPTH` in `cpp.h`, set to 200, which is what gcc and clang use for
`-fmax-include-depth`. A genuine cycle passes 200 as fast as it passed 20.
`incdepth` is a depth and not a count — `cpp.c:52` decrements it at each
end-of-file — so this does not make a file with many includes any dearer.

`NIF`, the `#if` nesting limit, is still 32 and has not been a problem.

### Pointer signedness is a warning, not an error

`char *` and `unsigned char *` are distinct types, so passing one where the
other is declared is a constraint violation and C requires a diagnostic. gcc
and clang give a warning — `-Wpointer-sign`, not in `-Werror` by default — so
portable C is full of it, and there is no spelling that avoids a cast at every
call. kencc used to refuse:

```
a_object.c:185 argument prototype mismatch "IND CHAR" for "IND CONST UCHAR":
  CBB_add_bytes
```

from LibreSSL's `CBB_add_bytes(cbb, s, n)` with `char s[22]` against
`int CBB_add_bytes(CBB *, const uint8_t *, size_t)`.

`-Wpointer-sign` is not about `char`, and LibreSSL hit the `int` case next:

```
e_sm4.c:241 argument prototype mismatch "IND INT" for "IND UINT":
  CRYPTO_ctr128_encrypt
```

from `&ctx->num`, an `int *`, against `unsigned int *num`.

There are **two** sites, because static initializers do not go through
`stcompat()`. `cc/dcl.c` `init1()` has its own `sametype()` test and gave

```
s_client.c:540 initialization of incompatible pointers: s_client_options
  IND INT and IND UINT
```

for `.opt.value = &cfg.off` with `unsigned int off` against the union's
`int *value`. Both sites now call `ptrsignonly()` (declared in `cc.h`) and
warn instead.

`cc/sub.c` `stcompat()` calls it in the `BIND`/`TIND` branch. **One level only, and only when the two pointees are the
signed and unsigned spellings of the same type** — the five pairs are listed
in `pairs[]` there. Still errors: `int *` for `char *`; `int *` for
`unsigned long *`, which are the same width on amd64 but are not a
signed/unsigned pair, and which gcc calls incompatible pointer types rather
than a signedness difference; and `char **` for `unsigned char **`, which is
the case where the difference can actually be observed.

This cannot change code generation: a type and its opposite signedness have
the same representation, so the only thing that differs is whether a
diagnostic is fatal. `warn()` is gated on `debug['w']`, so it is quiet unless `-w` is passed.

Note `rsametype()` in `dcl.c` compares `etype` and the `GNORET` bit and
nothing else — it already ignores `const` and `volatile`, which is why
`char *` → `const char *` was never the problem here.

Covered by `sys/lib/tests/charptr-test.c`, whose real test is that it
compiles: every case in it is a constraint violation of that shape.

### Designators are relative to the enclosing brace list (FIXED)

C99 6.7.8p17: a designator is interpreted relative to the object of the
*enclosing brace list*. Reaching into a sub-object with a nested designator
does not leave the current object there, because no braces were opened:

```c
struct s x = { .inner.v = &n, .v = 1 };   /* .v is the OUTER v */
```

`init1()` in `dcl.c` restarted its member walk at whatever level it was in
(`goto again`), so having entered `inner` to satisfy `.inner.v`, the next
designator matched `inner`'s members first. Found via LibreSSL's
`apps/openssl/ciphers.c`, which has an `int *value` inside a named union and
a `const int value` beside it:

```
ciphers.c:55 initialize pointer to an integer: ciphers_options
```

Fixed by breaking out of the member loop instead of `goto again` when
`exflag` is set — `exflag` means "entered implicitly, without braces of our
own", so a designator seen at that point belongs to an enclosing level.
The existing code already returned without consuming when the designator
named *no* member here; this extends that to the case where it names one by
coincidence. The braced case keeps `exflag == 0` (via `doinit`) and so still
restarts, which is correct.

The union is incidental — two members of the same name at different depths
are enough. **When the two have the same type there is no diagnostic at
all**: the value simply lands at the wrong offset. `ciphers.c` was only
caught because `int *` and `const int` disagree.

Covered by `sys/lib/tests/designated-init-test.c`, whose case 3 is the silent
variety.

### Macro identity includes whether there is white space

C99 6.10.3p2: two definitions of the same macro are the same only if the
*presence* of white-space separation matches at every point (the amount does
not matter). `cpp/macro.c`'s `comparetokens()` implements exactly that:

```c
(tp1->wslen==0) != (tp2->wslen==0)
```

So a definition differing only in spacing is a **redefinition error**, not a
harmless repetition. This has now bitten twice, and both times the other
definition was unguarded, so APExp's spelling is the one that had to move:

- `weak_alias` — `<features.h>` said `(old, new)`, gnulib's `libc-config.h`
  says `(name, aliasname)`. Parameter names count as tokens.
- `S_IXUGO` — APE said `(S_IXUSR|S_IXGRP|S_IXOTH)`, and gnulib, gtar,
  diffutils, bison and readline all say `(S_IXUSR | S_IXGRP | S_IXOTH)`.
  readline's `posixstat.h:160` has no guard, so the two met on a full rebuild.

Only *interior* white space counts. `tokens.c` `normtokenrow()` ends with

```c
if (ntrp->lp > ntrp->bp)
        ntrp->bp->wslen = 0;
```

so the first body token's leading space is discarded for both `#define` and
`-D`. That is why `-DO_BINARY=0` on a command line coexists with
`#define O_BINARY	0` in `<fcntl.h>`, while `S_IXUGO`'s spacing *between*
its tokens did not.

**Rule:** when adding a macro to an APE header that portable code also
defines, copy the upstream spelling character for character, and guard it.
Guarding alone is not enough — it only helps when APExp's header is read
second.

**Corollary for `-D` workarounds.** A `-DNAME=VALUE` in a mkfile that exists
only because APE lacked `NAME` becomes a redefinition error the moment APE
gains it. `sys/src/ape/cmd/libtool/mkfile` carried `-DESTALE=EDEADLK` for
exactly that reason and had to lose it when `<errno.h>` gained `ESTALE`. When
adding a name to an APE header, grep the mkfiles for `-D<name>=`.

`/tmp`-style one-off check, if this is suspected again: compare token
sequences *with* leading-whitespace flags between APE's headers and unguarded
`#define`s under `sys/src/external`. The only other whitespace-only pairs
today are inert — `.in.h` templates that are never compiled, and per-package
vendored copies (bison's own `obstack.h`, tk's `MIN`/`MAX`) that never meet
APE's headers.

### Unsigned 64-bit to floating point (FIXED)

Both halves of this conversion were wrong, and neither mattered until
`SIZE_MAX` became a 64-bit constant.

**Constant folding, `cc/scon.c` `OCAST`.** A cast of a constant folds through
`n->vconst`, which is a `vlong`, so an unsigned source with the top bit set
came out negative: `(double)(uvlong)~0` gave `-1.0`. Fixed by reading it back
unsigned when `typeu[et]`.

**Runtime, `6c/txt.c` `CASE(TUVLONG, TDOUBLE)`.** The top-bit case is handled
correctly — halve, convert, double — and then the result was never stored:
the `gmove(&nod1, t)` that the `TULONG` case beside it has was missing.
`regalloc(&nod1, t, t)` reuses `t`'s register when `t` is one, so this was
invisible whenever the destination was a register and silent nonsense when it
was memory.

What it cost: gnulib's `hash.c` has

```c
float new_candidate = candidate / tuning->growth_threshold;
if (SIZE_MAX <= new_candidate)
  return 0;
```

which folded to `-1.0 <= 128.75`, true. `compute_bucket_size` returned 0,
`hash_initialize` returned NULL, and every program that hashes — `cp`, `mv`,
`ln`, `du` — died with "memory exhausted" before looking at its arguments.

Still wrong, and not reached by anything here: the reverse direction in the
same `scon.c` case, `v = l->fconst` for a float constant cast to an unsigned
integer type, for values at or above 2**63.

Covered by `sys/lib/tests/u64float-test.c`, which tests the folded and the
runtime path separately, and the memory destination specifically.

### bool was a signed char, so converting to it truncated (FIXED)

C99 6.3.1.2: "When any scalar value is converted to `_Bool`, the result
is 0 if the value compares equal to 0; otherwise, the result is 1."
It is a **comparison**, not a truncation, and that is what makes `bool`
usable as a flag at all.

kencc had no bool. `lex.c`'s `itab` mapped both `_Bool` and `bool` to
`LCHAR`, and the grammar's `tname: LCHAR` yields `BCHAR` — so `bool` was
a plain **signed char**, and every conversion to it kept the low byte:

```c
bool b = 256;              /* false */
op->moresib = (bool)ptr;   /* 0 for every aligned pointer */
```

An object pointer is 8-byte aligned, so its low byte is always even;
store that in a one-bit bit field, which keeps bit 0, and the answer is
always 0. (The bit field is behaving correctly — the conversion in front
of it is what was wrong.)

**What it cost.** perl's `handy.h` has `#define cBOOL(cbool) ((bool)
(cbool))`, and `op.h` records whether an op has a next sibling with
`OpMAYBESIB_set(o, sib, parent)`, which is the *only* thing that ever
sets `op_moresib` to 1 — `op_prepend_elem` and `op_append_elem` both
reach it through `op_sibling_splice`. So every op in every program perl
compiled came out with `op_moresib = 0` beside a perfectly good
`op_sibparent`. `Perl_op_linklist` walks a node's children with
`OpSIBLING`, which reads that flag, so **every statement list collapsed
to its first element**: the `op_next` chain for `print "hi\n"` was
`enter, leave`. miniperl parsed its input, reported syntax errors
correctly, ran `BEGIN` and `END` blocks, and executed none of the
program in between — no output, no diagnostic, exit status 0.

**Fix.** `bool`/`_Bool` get their own token `LBOOL` and their own
`Type`, `typebool`: unsigned char's representation, width and alignment
under a distinct identity. It is built in the `complex` production
rather than `tname`, because `tname` yields a bit in a type mask and the
mask has **no spare bit** — `BNORET` is already `1<<31` in a 32-bit
`long`. `com.c`'s `boolnorm()` wraps the value in `!!`, which `tcomo`'s
`ONOT` case gives type int, so the narrowing cast that follows sees a
value that is already 0 or 1.

**The mark is `Type.isbool`, a field, not the identity of `typebool`.**
`copytyp()` is a struct copy and a type gets copied whenever it is used
for anything — `dcl.c:996` copies a parameter's type to chain it into a
prototype, `garbt()` copies for `const`/`volatile`. Pointer identity
survives a cast and a return but not a declaration or a parameter, which
is exactly the set that still failed when the first attempt used it.

Applied at **five** sites, one per kind of conversion: the explicit cast
and assignment (`OAS`) and return (`ORETURN`) in `tcomo`, argument
passing in `tcoma` — before the promotion that turns a `bool` parameter
into `unsigned int` — and `OASI`, which is auto initialisation and has
its own copy of the conversion logic separate from `OAS`.

**Still wrong, narrowly:** a static or file-scope initialiser is folded
in `dcl.c` without going through `com.c`, so `static bool b = 256;`
truncates. An auto `bool b = expr;` is an `OASI` and is covered.

Covered by `sys/lib/tests/bool-test.c`.

**Anything using `bool` and built before this is suspect** — the same
warning as the 6c spill fix. gnulib, LibreSSL and curl all use `bool`
heavily. A `bool` that silently reads false for `0x100` is exactly the
class of bug that only shows up much later, somewhere else.

### Compiler self-hosting as correctness test
After any compiler change, have it rebuild itself multiple times:
```
cd sys/src/cmd/cc && mk nuke && mk install
cd sys/src/cmd/6c && mk nuke && mk install
# repeat — if the second build produces identical output, the compiler is consistent
```

### __typeof__ was silently broken
Before the LTYPEOF patch, `__typeof__(x)` was swallowed like `__attribute__`.
The entire argument `(x)` was consumed and the next token returned as if
`__typeof__` never existed. Any code using `__typeof__` in declarations
was silently corrupted. The fix is in `lex.c` — remove from swallow block,
add to itab as LTYPEOF.

### _Generic association type matching
Uses `sametype()` which ignores const/volatile (only checks GNORET bit).
So `_Generic(x, const int: ..., int: ...)` would be ambiguous — both match.
This is correct per C11 §6.5.1.1p2 which says qualified/unqualified are compatible.
The `generic_ctrl_type()` helper also strips qualifiers from the controlling expression.

---

## Missing Declarations Audit (2026-04)

Scan of `sys/src/ape/lib/ap/**/*.c` vs `sys/include/ape/*.h` found ~85
functions in the library with no header declaration. Without a declaration,
kencc gives functions implicit `int` return type — silently truncating
pointer and float return values.

The math.h gap (30 functions) and the other missing declarations has been fixed.



### Every struct's size is rounded to 8, whatever its members are (NOT fixed; worked around)

**`sizeof(struct { char a[500]; })` is 504 here.** C says 500. This is
not a corner case in a corner of the compiler; it is the layout rule
6c uses for every struct in the system, and it is why GNU tar wrote
archives no tar could read.

`sys/src/cmd/6c/swt.c`, `align()`:

```c
case Asu2:	/* padding at end of a struct */
	w = SZ_VLONG;			/* 8 on amd64 */
	if(packflg)
		w = packflg;
	break;

case Ael1:	/* initial align of struct element */
	for(v=t; v->etype==TARRAY; v=v->link)
		;
	...
	w = ewidth[v->etype];
	if(w <= 0 || w >= SZ_VLONG)
		w = SZ_VLONG;
	if(packflg)
		w = packflg;
	break;
```

Two things fall out of those lines. **The end of every struct is
rounded to `SZ_VLONG`** rather than to the alignment its members
actually require; and **a nested struct or union member is aligned to
8 as well**, because `ewidth[TSTRUCT]` fails the `w <= 0 || w >=
SZ_VLONG` test and drops through to the same constant. `sualign()` in
`cc/dcl.c` applies both.

#### The measurement, which is what made it certain

`sys/lib/tests/tarblock-probe.c` on GNU tar's header definitions --
nine sizes, each printed beside gcc's answer for the same file:

```
  BLOCKSIZE                =  512   host says  512   same
  sizeof(union block)      =  520   host says  512   *** DIFFERENT ***
  sizeof(struct sparse)    =   24   host says   24   same
  sizeof(posix_header)     =  504   host says  500   *** DIFFERENT ***
  sizeof(star_header)      =  504   host says  500   *** DIFFERENT ***
  sizeof(oldgnu_header)    =  504   host says  495   *** DIFFERENT ***
  sizeof(sparse_header)    =  512   host says  505   *** DIFFERENT ***
  sizeof(star_in_header)   =  520   host says  512   *** DIFFERENT ***
  sizeof(star_ext_header)  =  512   host says  505   *** DIFFERENT ***
```

Every one of those numbers is predicted by the two `align()` cases,
and two of them only make sense together:

- `oldgnu_header` 495 -> **504**, not 496. Its `struct sparse sp[4]`
  sits at byte 386 on the host; `Ael1` pushes it to 392, which moves
  everything after it by six, and then `Asu2` rounds the tail. *The
  nested-member rule and the tail rule are not the same rule, and this
  struct needs both to explain it.*
- `star_in_header` 512 -> **520**: same push, then a tail round that
  had nowhere to go but the next multiple of 8. **This is the one that
  set `union block`'s size**, since it is the union's largest member.

**`struct sparse` is 24 and agrees**, which is the useful part of the
table rather than filler: it is all char, it is a multiple of 8 by
accident, and it looks perfectly healthy. *A sample of one struct
could have been that one.*

#### What it actually breaks, stated narrowly

**Field offsets are fine.** Members of an all-char struct land where
the format says, which is why tar read its own header back correctly,
checksum and all, and why `memcpy(&hdr, buf, sizeof hdr)` into a local
still gets the right values (it over-reads the source by the padding,
which is harmless when the source is a larger buffer).

**What breaks is `sizeof` used as a STRIDE or a LENGTH**:

- `p + 1` on a pointer to the padded type. tar's whole record walk is
  `union block *` arithmetic (`find_next_block`, `set_next_block_after`,
  `record_end = record_start + blocking_factor`) while every length in
  the tar format is a multiple of `BLOCKSIZE`. 520 put every block
  after the first **eight bytes late**, and the zero-fill -- counted in
  `BLOCKSIZE` -- then missed the gaps, which is the second symptom
  `tarhdr-probe` saw as garbage in blocks 2 and 3.
- `write(fd, &s, sizeof s)` for an on-disk or on-wire record, which
  would emit the padding.
- Any array of the type read or written as a whole.

#### The fix used, and why not the other one

**`#pragma pack on` / `#pragma pack off`** around the on-disk structs.
`pragpack()` in `cc/dpchk.c` sets `packflg`, which is exactly the
override both `align()` cases already read, so the layout becomes the
one the format specifies. It is the established Plan 9 idiom for this
-- `sys/src/cmd/5e/proc.c` and go1.4's `defs_*.h` use it -- and it is
spelled `pack on` rather than `pack 1`, because `pragpack` does
`atoi(s->name+1)`, skipping the first character, and only `on`/`yes`
are matched by name.

In tar it is guarded by `PLAN9`, passed from
`sys/src/ape/cmd/tar/mkfile` the way `-DPLAN9` already is for itcl, so
the host syntax check does not trip over a pragma gcc spells
differently.

**CHANGING `Asu2` TO THE CORRECT ALIGNMENT WAS NOT DONE, and the
reason is the host's libraries rather than timidity.** It would change
the size of a large share of the structs in the system, and this tree
links against `/$objtype/lib/*.a` that 9front built with the current
rule -- `lib9p.a`, `libthread.a`, `libc.a` for `sys/src/cmd2/vts`, and
every native header shared through `sys/include`. A conforming 6c is
the right end state for a project whose stated aim is that C written
for UNIX builds here unmodified, but it is an ABI change across the
whole machine and wants to be decided rather than slipped in beside a
tar fix.

#### The sweep, and its known limit

Looking for all-char structs whose size is not already a multiple of 8,
across `sys/src/external`: **six**, of which two are tar's. The others
-- `psf1_header` in PDCursesMod, `ops_table_s` and `buildid_s` in
libdwarf, `ModeInfo` in sqlite's shell -- are all `memcpy`-into-a-local
or in-memory tables, so the padding costs them nothing by the rule
above.

**That count is a LOWER BOUND and the limitation is specific**: the
sweep only matches structs whose every member is a plain `char` or
`char[N]` declaration, so it misses exactly the three tar structs that
have a nested `struct sparse sp[N]` -- `oldgnu_header`,
`sparse_header`, `star_in_header` -- and it misses anything mixing char
with integers. *The tool that found the bug's family cannot find the
whole family.* A real answer wants `sizeof` compared between pcc and
gcc for every struct in a package, which is what `tarblock-probe` does
by hand for one.

#### CONFIRMED end to end, and the two tar failures were one bug

`tarblock-probe` reports **PASS, 0 disagreements**, with the `-DPLAN9`
marker saying which build it measured: all nine sizes match the host,
and the block table reads 0/512/1024/1536 with `record_end` at 10240.

Then the same command on the same archive, across the rebuild -- which
is the control, because nothing changed but the build:

```
Before rebuild                     After rebuild
$ tar cf /tmp/t2.tar /tmp/h        $ tar cf /tmp/t2.tar /tmp/h
tar: Removing leading `/' ...      tar: Removing leading `/' ...
$ tar tf /tmp/t2.tar               $ tar tf /tmp/t2.tar
tar: This does not look like       tmp/h
     a tar archive                 $
tar: Skipping to next header
tar: Exiting with failure status
```

**And the original archive extracts.** `rm -rf NetHack-5.0.0`,
`tar xf nethack-500-src.tgz`, and the tree is back -- 500 files,
through the gzip path, from an archive made on another system.

**So both failures were this one bug.** The writer mis-strided, which
malformed what it produced; and the *reader* mis-strided by the same
eight bytes, which is why a correctly-formed foreign archive walked
into its own payload and reported `This does not look like a tar
archive` and `A lone zero block at 580`. One `sizeof`, both
directions.

**Refusing to assume they shared a cause was right, and so was
measuring it rather than arguing it.** The evidence at the time --
two different messages, two different archives, one of them written
locally and one not -- supported either reading, and a wrong guess
would have sent the next round at the reader or the writer alone.
*A fact is what joins two symptoms; a resemblance is not.*

One detail that argues the same point from the other side: the
before-rebuild run of `tar tf` on tar's **own** archive printed the
*foreign* archive's message here, where an earlier run of the same
command had printed `tmp/h` first and then failed. Same bug both
times, differing only in what heap garbage the mis-strided blocks
happened to land on. **Matching two failures by their message would
have been wrong in both directions.**

#### What to look at next, and how

The archivers in this tree -- bzip2, xz, unrar, unace, unarj, clzip --
are exactly the class of program the padding breaks: they walk on-disk
records with struct pointers, which is the one use of `sizeof` that
goes wrong. None has been exercised since this was found.

**The way to find them is to run each one on a real archive**, not to
grep. The `external/` sweep above is a lower bound by construction --
it cannot see a struct with a nested struct member, which is three of
the five tar structs that were wrong.

#### Fixing it properly: a flag, not a global change, and not a bootstrap

Two options were raised for getting past the `#pragma pack` workaround
-- port the native code in this tree to APE so nothing links 9front's
own libraries, or bootstrap in two stages, host compiler first and the
new rule second. Both are pointed at the right problem. Neither is the
cheapest way there, and one of them does not work.

**Start with what is already NOT at risk.** `sys/src/cmd/mkfile` has
`BIN=$APEXPROOT/$objtype/bin`, so APExp's compilers install into the
**repo**, not the system. The machine's own `6c`, and the
`/$objtype/lib/*.a` it built, are untouched by anything done here.
The blast radius is not "every struct on the machine"; it is
**whatever this tree links from the host**, and that is a short list:

```
cmd2/vts/mkfile     /$objtype/lib/lib9p.a  libthread.a  libc.a
cmd2/vtwin/mkfile   /$objtype/lib/libdraw.a  libthread.a  libc.a
```

**Porting those to APE is a rewrite, not a port.** `sys/src/ape/lib`
has `draw`, but **no `9p` and no `thread`** -- and vts *is* a 9P server
built on libthread. Reimplementing lib9p and libthread on APE to avoid
a struct-padding rule is a much larger project than the rule.

**And the two-stage bootstrap does not close the gap.** Stage two's
compiler would be *built* with the new rule and still *link* the host's
`libc.a`, which was built with the old one. The canonical example is
`Lock`: a struct of one `int` is 4 bytes naturally and **8 under the
current rule**, and it is embedded in `QLock`, `Ref` and `Rendez` --
so the layout of libc's own locks moves. Stage two would have to
rebuild the whole native world from source, and this tree does not
vendor 9front's libc. *(`Lock`'s definition is recalled rather than
read: `/sys/include/libc.h` is the host's and is not in this tree. It
is the first thing to check, not to believe.)*

#### What would work: `-P` in APE's CFLAGS

APE is **already a separate ABI** -- its own libc, its own headers, its
own include path. Making the struct rule part of that difference is
coherent rather than a hack, and it removes the bootstrap question
entirely:

- APE code gets conforming layout. Everything it links -- `libap.a` and
  every library under `sys/src/ape/lib` -- is built in this tree, so it
  is self-consistent by construction.
- Native code (`cmd2`, `sys/src/lib`) keeps the 9front ABI and goes on
  linking the host's libraries.
- **The compilers themselves are native, so they are unaffected.** No
  stage one, no stage two.

**The flag is free to add.** `cc/lex.c`'s `ARGBEGIN` has a `default:`
arm that does `debug[c]++` for any letter it does not know, so `-P`
needs no parsing at all; `sys/src/ape/config`'s `CFLAGS` is where it
goes. `#pragma pack` keeps working on top, since `pragpack` sets
`packflg` and that is checked separately.

#### But it is not flipping a constant, and that is the thing to know first

**kencc has no notion of a type's alignment.** `struct Type` in
`cc/cc.h` carries `width`, `offset` and `alignas_req` -- and no natural
alignment. That is *why* `align()` reaches for `SZ_VLONG`: there is
nothing else to reach for.

So a conforming rule means adding one: track the maximum member
alignment in `sualign()` (`cc/dcl.c`), store it on the `Type`, and have
`align()`'s `Asu2` and `Ael1` use it. That is the type system rather
than a backend tweak -- roughly forty lines in `cc/` plus one line in
each of the eight `[1-9]c/swt.c`. Worth doing; worth knowing the size
of before starting.

#### Measure before deciding, and the tool is already in the mkfiles

`cc -a` emits acid type definitions with sizes -- it is what `mkone`'s
`%.acid` rule uses. Build the flagged compiler, run old and new over
the APE headers and libap's sources, and diff. That names **every
struct whose layout moves inside APE**, which is the set that actually
has to be reasoned about, and it is far smaller than "every struct".

**One hazard this sharpens**, already in CLAUDE.md for a different
reason: `/$objtype/include/ape` and `/$objtype/lib/ape/libap.a` are the
host's stock APE unless `apexp-sh`'s union mount is up. Building
outside it already picks the wrong *headers* -- the FLT_MAX round cost
three passes to that. With a conforming compiler it would pick the
wrong **ABI** as well, and the failure would be silent rather than a
wrong constant.

**Recommendation: the flag, and as its own round -- after the archiver
sweep.** If bzip2, xz, unrar, unace, unarj and clzip all come back
clean, `#pragma pack` at the two or three places that model bytes is
the whole of what this costs in practice, and the type-system change
buys conformance rather than a bug fix. If they do not, the flag is
already justified and the sweep has named the callers to check.

### `#pragma incomplete` did not protect a file that completes the type anyway

Recorded as a refinement of the type-signature invariant, **and left
open** rather than guessed at.

`sys/src/cmd2/vts/test/vtparse-probe.c` included `<vterm.h>` and then
`<vterm_internal.h>`, to read the parser's state. It compiled, and the
link failed:

```
sb_pushline_from_row: incompatible type signatures
bce1af83(vtparse-probe.6) and be0d91f(libvterm.a(vterm_obtain_screen))
for vterm_screen_get_cell
```

That is the family already in the invariants list -- kencc's
signatures follow pointers into the struct they point at, so a file
that COMPLETES an opaque type disagrees with every file that does not.
**But the invariant as written predicts this link should have
worked**: `vterm.h` carries `#pragma incomplete` for `VTerm`,
`VTermState` and `VTermScreen`, and the note says the pragma is read
only by `signat()` and that completing the struct afterwards does not
clear it.

So one of two things is true and neither has been measured:

- the pragma's protection is **narrower** than the note claims -- for
  instance it may not survive the type being completed in the same
  translation unit, only in a different one; or
- the type that actually diverged is **not one of the three** --
  something `vterm_internal.h` drags in and completes that has no
  pragma of its own, reachable from `vterm_screen_get_cell` through
  `VTermScreenCell`.

`nm` on the two objects, or `6c -T` output for the probe, would name
it in one run. **Not chased**, because the probe stopped needing the
internal header: the question it was asking -- where the parser stops
consuming -- is answerable behaviourally by feeding prefixes and
counting what reaches the screen, through the public API alone.

*The useful half is the rule that still holds, restated for the next
person: a test or probe that includes a library's INTERNAL header is
a different translation unit from the library as far as kencc's
signatures are concerned, `#pragma incomplete` or not. Ask through the
public API when the question allows it.*

### And the actual cause: the consumer had signatures, the working build has none

The `#pragma incomplete` story above is **withdrawn as the
explanation**. The same link error appeared with the internal header
removed entirely, which refutes it, and the two tracked copies of
`vterm.h` are byte-identical (diffed), which refutes the header-drift
story the mkfile warns about.

What differs is the **flags**, and `sys/src/cmd2/vts/mkfile` says so
in one line:

```
CFLAGS= -I$APEXPROOT/sys/include
```

That **replaces** the CFLAGS `mkone` inherited from `/$objtype/mkfile`
rather than extending them, so **vts compiles with no `-T` and its
objects carry no type signatures at all.** `libvterm`'s mkfile says
`CFLAGS=$CFLAGS -I.` and keeps 9front's `-FTVw`, so its objects do.
kencc's linker only complains when **both** sides have a signature for
a symbol -- so vts links, and a probe built with the tree-wide
`-FTVw` does not.

**The rule, and it is a sharpening of one already here.** *Put a test
binary in the directory whose flags it shares* was written for
include order; this is the same rule where the mkfile **overrides**
the flags instead of adding to them. **Read the mkfile of the thing
you are probing and copy its CFLAGS; do not assume the tree-wide ones
apply.** A directory can quietly opt out of `-T`, and the only symptom
is that everything built the normal way suddenly will not link
against it.

*(Left open and unmeasured, since it stopped blocking anything: with
`-T` on both sides the signatures genuinely do disagree, and
`vterm.h`'s `#pragma incomplete` did not prevent that. Whether the
pragma is narrower than the invariant claims, or the diverging type is
one the internal header completes without a pragma, is a question for
whoever turns `-T` back on for vts -- `6c -T` output or `nm` on the
two objects names it in one run.)*

*(One more thing seen in passing and NOT chased: the linker's message
names `/amd64/lib/libvterm.a`, the system path that `#pragma lib` in
`vtcompat.h` resolves to, while the mkfile installs to
`$APEXPROOT/$objtype/lib/libvterm.a` in the repo. Worth an `ls -l` on
both before trusting any measurement of libvterm, for the same reason
every other stale-build trap in this file exists.)*

### `false` is not the same token in APE and in a native build

Found while writing a test, not by it, and it explains why the test
could not have found it.

- **Native** (libvterm, vts, anything under `sys/src/lib` or
  `sys/src/cmd2`): there is no `<stdbool.h>`, and `vtcompat.h`
  deliberately does not define `true`/`false`. So `false` is
  **kencc's own C23 keyword**.
- **APE** (everything under `sys/src/ape`, and every test in
  `sys/lib/tests` built with `pcc`): `sys/include/ape/stdbool.h` says

  ```c
  #define true  1
  #define false 0
  ```

  and explains why it must not `#define bool _Bool`. So in an APE
  program `false` is a **macro for `0`** before the compiler sees it.

**Consequence for testing, and it bit immediately.**
`bitfield-test.c` section 10 was written to ask both spellings of a
clear, `= false` and `= 0`, because libvterm uses both in one
function. Under APE those two lines preprocess to the same thing:
**one check written twice**, which cannot tell a broken `false` from a
working one. The pair is kept with a comment saying so, because
removing it would leave the next person to make the same mistake.

*The general shape: a test in `sys/lib/tests` measures the APE
dialect. A bug in the NATIVE dialect needs a native probe, and the
two differ in more than the libc.* That is a second reason beside the
flags one already recorded -- `sys/lib/tests` cannot answer for
`sys/src/lib`.

## `false` was not 0: the C23 keywords never set `yylval.vval`

**Measured, fixed, and it reached every native C23 program in the
tree.**

`vtlayout-probe` on libvterm's real struct, in the native dialect:

```
in_esc=1 then =0        -> in_esc=0 (want 0)    OK
in_esc=true then =false -> in_esc=1 (want 0)    WRONG
after state=CSI_LEADER: 01 00 00 00 00 00 ...   state at offset 0
after in_esc=1:         00 00 00 00 01 00 ...   in_esc at offset 4
```

So the layout is innocent -- no overlap, control passes -- and the
fault is the **spelling of the constant**.

### The cause, in three lines of `cc/lex.c`

```c
struct { char *name; ushort lexical; ushort type; } itab[] = {
	"true",		LCONST,		1,
	"false",	LCONST,		0,
```

**That third column is a TYPE INDEX**, applied by `lexinit()` as
`s->type = types[itab[i].type]`. It is not a value and never was. So
`true` set `s->type = types[1]` and `false` set nothing, and **neither
set `yylval.vval`** -- which is precisely what the grammar reads for
`LCONST` (`cc.y`: `$$->vconst = $1`). `yylex` had already executed
`yylval.sym = s`, and `sym` and `vval` are the same union member, so
each keyword arrived carrying a pointer reinterpreted as an integer.

Fixed in `yylex`, on the keyword return path, because the table has
nowhere to put a value; the entries are `0`/`0` now with a note saying
why.

### Why nothing caught it for so long

**APE's `<stdbool.h>` `#define`s `true` and `false` to 1 and 0.** The
preprocessor answers before the compiler sees the words, so every APE
program -- which is every program in `sys/src/ape`, and every test in
`sys/lib/tests` -- was immune, and no test there *could* have found
it. Only native code (`sys/src/lib`, `sys/src/cmd2`) reaches the
keywords.

`truefalse-test.c` is therefore the one **native** test in
`sys/lib/tests`, and its section 3 reproduces the failing sequence
exactly: set a one-bit `bool` with `= true`, clear it with `= false`,
**with nothing numeric lexed in between** -- because the junk the
keyword carried was whatever the union last held, so an intervening
constant could hide it.

### Measured

**0 failures, 8 of 8, on the rebuilt compilers.** The pair that
carries the result is section 3 (`= false` straight after `= true`,
on a `bool:1`) beside section 4 (`= 0`, the control): section 4
passed *before* the fix as well, so only both passing in one run
distinguishes a fixed keyword from a working bit field. Asking one
without the other would have been the "a check whose negative result
has two explanations" trap for the third time in this investigation.

Not yet measured: libvterm recompiled with the fixed `6c`, which is
what `vtparse-probe` exists to ask.

### What it cost, and the two lessons

Two hypotheses were proposed and refuted before this one: a bit-field
**overlap**, and a bit-field **clear** bug. Both were tested; both
passed; **and both passed for the same wrong reason** -- the tests
were APE, where `false` is a macro for `0`, so
`bitfield-test`'s "clears to false" and "clears when assigned 0" were
*the same line twice* after preprocessing. A duplicate dressed as two
cases.

1. **A model of a struct is not the struct.** The retyped copy in
   `bitfield-test` behaved correctly while the original misbehaved,
   because the difference was never in the struct.
2. **A test is written in a dialect.** `sys/lib/tests` is APE;
   `sys/src/lib` is native; they differ in the libc *and in the
   preprocessor*. That is now two separate reasons an APE test cannot
   answer for native code -- this one and the CFLAGS one above.

---

## `auto <type> <name>;` did not compile, and `-std=` would not have fixed it

**THE FIRST pcc RUN OVER EDG's GENERATED C STOPPED ON THE FOURTH
FILE**, three having compiled:

```
pcc -c ../../../external/edg/lib_src/array_new_aligned.c
lib_src/array_new_aligned.c:25[stdin:18] syntax error, last name: __T41392176
```

Line 25 is `{ auto size_t __T41392176; auto unsigned long long __T41392824;`
-- `auto` as a STORAGE-CLASS SPECIFIER before a typedef name, which is
ordinary C89 and has been since 1978.

**THE CAUSE IS A SHIFT/REDUCE CONFLICT IN `cc.y`, AND bison PRINTS IT
EXACTLY.** The C23 auto-type-deduction rule `adecl: LAUTO autoadlist ';'`
sits beside the storage class `cname: LAUTO`, and `autoadlist` began
with `xdecor`, which reaches `ltag: LNAME | LTYPE` -- so a TYPEDEF NAME
could be shifted as the thing being declared:

```
State 417
   22 adecl: LAUTO . autoadlist ';'
  280 cname: LAUTO .
    '*'  '('  LNAME  LTYPE      shift
    '*'  '('  LNAME  LTYPE      [reduce using rule 280 (cname)]
```

**yacc resolves shift/reduce in favour of SHIFT**, so `auto size_t x;`
took the deduction path, read `size_t` as the variable's NAME, and the
real name was then a syntax error -- which is why the message names
`__T41392176` rather than `size_t` or `auto`. *The diagnostic names the
victim, not the cause*, for the third time in this tree after the
`lock.h` shadow and `cmd/mkfile`'s runaway continuation.
**`auto unsigned long long` on the SAME LINE would have been fine**:
`LUNSIGNED` is not in that shift set, so it reduced to the storage
class correctly. Only a typedef name collided -- which is why nothing
in the tree had ever noticed.

**THE BLAST RADIUS IS THE WHOLE EDG PORT**: `auto <type> <name>;` is
how EDG's C declares every local, **116,079 occurrences across 103 of
its 133 files**. One conflict, essentially the entire port.

### Why `-std=` is the wrong tool, which is worth more than the fix

The question came up as "is it time to introduce `-std=`". **No, and
not because it is premature -- because it could not have fixed this.**

1. **The conflict is resolved when yacc BUILDS THE TABLE**, not at
   runtime. A dialect flag has no say over an action table that was
   decided at parser-generation time; it would take two parser tables.
2. **There is no disagreement to arbitrate.** C23 kept `auto` as a
   storage-class specifier, and its type inference applies only where
   `auto` is the SOLE type specifier -- so `auto size_t x;` is valid
   C89 **and** valid C23. *Both standards want the same answer*, and
   `-std=` is for the cases where they do not.
3. **The grammar can decide by itself**, because `size_t` is `LTYPE`
   and `x` is `LNAME` -- different tokens. Nothing needed a flag.

**And the corpus says the tree does not need `-std=` yet either.**
Sweeping all 2.9M lines of EDG's C with string literals and `#line`
directives stripped, the number of uses of `bool`, `true`, `false`,
`nullptr`, `alignas`, `alignof`, `static_assert`, `typeof`,
`typeof_unqual`, `restrict`, `signof` or `typestr` **as identifiers is
ZERO** -- every hit is inside EDG's own diagnostic text and option
tables, which is what a C++ front end's string pool looks like.
*The stripping is the whole measurement*: the raw counts are 37 for
`bool` and 16 for `nullptr`, and all of them are strings.
**`hidden` and `visible` are the shape to copy if it ever is needed**:
`lex.c:1801-1802` has them in `itab` as **`LNAME`**, with a comment
saying they are common identifiers -- a per-name escape hatch that
costs nothing and needs no flag. *(I briefly read EDG's
`unsigned int hidden: 1;` as a second collision; it is not, because
`hidden` already lexes as LNAME. Checking the lexical class rather than
the table membership is what separated them.)*
**If `-std=` is ever added it needs a marker from the first commit.**
`pcc`'s ARGBEGIN has no `default:`, so a flag it does not name is
silently dropped -- for a DIALECT flag that is the worst available
failure, the same trap `-J` fell into. Use the
`__APEXP_CONFORMALIGN__` idiom, and remember that `pcc` runs
`/bin/cpp` itself, so the macro must be defined on the preprocessor
that actually runs.

### The fix, and its control

`autoadlist`'s FIRST declarator is now `autoxdecor`, rooted at `LNAME`
with a pointer arm, instead of the general `xdecor`. `LTYPE` therefore
leaves the shift set and reduces to the storage class.
`*` still shifts and that is correct rather than left over: `auto *p =
&x;` is C23 deduction, while `auto *p;` as a storage class would need
implicit int, gone since C99. Arrays and functions are absent
deliberately -- C23 does not deduce them.

**Measured with bison, since kencc's own sources cannot be compiled on
the host** (they need Plan 9's `<u.h>` and `<libc.h>`, so the first
build is the VM's -- the same weaker position `-J` shipped from;
**`cpp` is the exception, see *The hideset* below**):

```
                      before   after
  shift/reduce           26      22
  reduce/reduce           6       6      (pre-existing, LTYPEOF)
  state 417 (adecl)       4       2      LTYPE and '(' gone
  state 517 (forexpr)     4       2      same, renumbered from 513
```

**The prediction was written before the run and was right per state
and short in total**: I said 26 -> 24, having looked at state 417
alone, and it went to 22 because **the same production pair appears
twice** -- `adecl: LAUTO autoadlist ';'` and
`forexpr: LAUTO autoadlist`, so `for(auto size_t i = 0; ...)` was
broken identically and is fixed identically. *A conflict counted in
one state is not the conflict count for a production that appears in
two*, and the state list before and after is what attributed it.


---

## The two bit-field rules and the static initialiser: the measured run

*The narrative is in `CLAUDE.md`'s history and in `docs/notes/edg.md`;
this is the run that closed it, after the full `mk distclean` plus
`mk install` that followed the `gbitagg()` fix.*

**All four instruments came back, and three of them matched their written
prediction exactly.**

```
  structalign-test   pcc        0 failures   (__APEXP_CONFORMALIGN__ defined)
  structalign-test   pcc -9    29 failures   (predicted 30)
  edgscope-probe                0 disagreements with the host  (was 6)
  edgtuoff-probe                0 mismatches, 408 / 424        (unchanged)
  bitinit-test                  0 failures, every section
```

**`edgscope-probe` 6 -> 0 is the head-sharing rule confirmed where it was
found**, and its **section 2 control is what makes it readable**: the
same prefix with the `unsigned char` removed, so the bit field is first,
**passes in both runs at 32/40**. The disagreement was the FOLLOWING rule
specifically and not bit fields in general, before and after.
Section 3 reproduces `structalign-test`'s two probe shapes to the digit.

**`edgtuoff-probe` unchanged at 408/424 is a REFUTATION CONDITION THAT
DID NOT FIRE**, which is worth as much as the two that moved: every
bit-field group in that chain is preceded by a pointer, so `w` is already
aligned and the head rule cannot reach it. Had it moved, the patch would
have been doing more than sharing the head. `__res_state` likewise held
at 365 / 368 / 448.

**`bitinit-test` is 0 with section 0 (the no-bit-field control) passing**,
so the static-initialiser path is correct in general as well as for
spans — and the run existing at all is the loudest half of the result,
since a compiler with the old emission does not LINK.

### The one number that missed, and where the error was

**29 against a predicted 30.** The prediction was written as "22 plus
eight — two each for `bf_after`, `bf_between`, `bf_straddle`,
`bf_straddle2`".

**All eight of those fired.** Every one of the four new shapes failed
both its offset check and its size check under `-9`, which is the part
of the prediction that was about the RULE. So the error is entirely in
the inherited base of 22, and **that is the second time in this
function's history that a count prediction has been wrong in its base
rather than in its new term** — the previous round predicted 21 against a
measured 22 for exactly the same reason, a stale instrument base carried
forward from before the file grew sections.

***Predict the NAMES, not the total*** is the rule this file already
carried, and it is the one that saved the round: every per-name
refutation condition held. `bf_aligned` is 8 with `c` at 4 and
`bf_trailing` is 16 **under both rules** — the two shapes that already
agree with gcc are untouched — and section 8 passes in both runs, as it
must, since `struct cs`'s `type` is at 4 and `noarg_value` at 24 under
either rule (the group's container lands at 16 both ways and the 8-aligned
pointer after it absorbs the difference).

**The remaining one-line discrepancy is NOT attributed**, and saying so
is better than offering a third story: the two screenshots that carry the
run do not overlap, so three or four lines between them — section 8's
three offset checks and the start of section 9 — were never read. One
command settles it and none has been run:

```
	pcc -9 -DPLAN9 -o sa9 structalign-test.c && ./sa9 | grep -c FAIL
	pcc -9 -DPLAN9 -o sa9 structalign-test.c && ./sa9 | grep FAIL
```

*A count is not a measurement until the names under it are read*, and
until that second command is run the honest statement is: the rule is
confirmed by name in every shape that was visible, and the total is off
by one for a reason nobody has looked at.

## The 386 vlong failure, and two attribution errors on the way

`objtype=386 mk install` stopped at `ar.c:586 bad in naddr: REGPAIR` --
`as->offset = ap->size;`, both members `vlong`. `OREGPAIR` and the
whole 64-bit code generator `8c/cgen64.c` are 8c's alone, because a
vlong is a single amd64 register and 6c needs no such file, **so the
386 backend's 64-bit path is exactly the part of kencc every build in
this tree has been unable to reach.**

`regpair-probe.c` reduces it to three lines and bounds it on every
side. Measured, all ten backends: **every 64-bit one compiles it and
every 32-bit one fails**, and *they are not one bug* -- 5c and qc fail
on returning a vlong, 8c compiles that and fails on one shape alone,
1c and 2c fail on everything. **8c's shape is
`d->offset = s->size` with the two structs of DIFFERENT type**;
`d->offset = e->offset` through two `Dst *` compiles, which killed the
register-pressure hypothesis outright.

### Two attribution errors, both in the same direction

**First**: the thirteen commits under `sys/src/cmd/cc/` were offered as
a bisect list. They are not the delta from stock -- **this
repository's root commit already contains `isbool`, `vlasizevar`,
`alignas_req`, `_Generic` and VLA**, so the import is APExp's compilers
well advanced. A bisect would have run to the root and reported "always
broken", which is a wrong answer wearing the shape of a result.

**Second**: `diff -r /sys/src/cmd/cc $home/APExp/sys/src/cmd/cc` was
then offered as the delta. It is not that either. `Spec` -- the
declaration-specifier struct that `garbt`, `simpleg`, `simplec` and
`simplet` take -- is in `/sys/src/cmd/cc` and **nowhere in APExp's
`cc.h`**, so **APExp forked from an older 9front** and much of the 3768
lines is upstream moving forward.

***So "stock compiles it, ours does not" does not say we broke it.***
It says the two compilers differ, and the cause may equally be an
upstream fix our base lacks. **Read any `diff -r` against `/sys/src` as
two forks rather than as a patch set.**

### What the 8c diff actually contains

Short enough to read in full:

- `OALLOCA`, a new `cgen` case -- VLA support.
- **`nodrat` → `regsalloc` at four sites**, plus the deletion of
  `if(nn == nodrat) if(w > nrathole) nrathole = w;`. One of the four is
  `cgen.c`'s `case ODOT`, which is the `.`/`->` path. *Which fork made
  that change the diff cannot say.*
- `true` → `cond`/`vcond` throughout, which is ours: `true` is a
  keyword now.

`cc/sub.c` adds complex widths, `ptrsignonly` for `-Wpointer-sign`, and
carries the `Spec`/`long` difference. **Nothing on the path from one
`vlong` member to another**, which is why the next step stopped being a
reading.

### The instrument that makes attribution unnecessary

`8c/txt.c`'s `naddr` has carried `//prtree(n, "naddr");` one line under
its diagnostic for as long as the file has existed. **It is
uncommented.**

`bad in naddr: REGPAIR` names the victim and not the cause: it says a
64-bit value reached somewhere that can only take an address, and
nothing about which expression or how. *Four rounds went into reducing
`ar.c` to three lines by hand when the compiler could have printed the
shape itself.*

Unconditional rather than behind a debug letter, for two reasons: the
arm runs **only when the compile has already failed**, so there is
nothing to spam; and a new debug letter is the trap this tree fell into
once already, `ARGBEGIN`'s default arm swallowing any unknown letter --
which is why `-J` is not `-P`. Only 8c, because only 8c reports this
message: 5c and qc answer `bad vlong in gmove` from a different site,
1c and 2c `GOK in gopcode` from a third.

**And the fix is the same work whichever fork the hunk came from**,
which is the point of reaching for the shape instead of the blame.

### Upstream's history settles it: the rathole change is 9front's, not ours

`git://git.9front.org` is unreachable from the build host, but
`https://github.com/9front/9front` is, and a blobless sparse clone of
`sys/src/cmd/cc` and `sys/src/cmd/8c` answers every attribution
question the `diff -r` could not.

**The `nodrat` → `regsalloc` change is upstream's:**

```
ed3c7d491  2025-12-27  cinap_lenrek
    ?c: eliminate .rathole for arm, arm64, 386, arm-thumb and mips
```

It deletes `nodrat`, `nrathole` and `symrathole` from `gc.h`, `txt.c`
and `swt.c`, and replaces four `sugen(l, nodrat, ...)` sites with
`regsalloc`. **APExp has it.** `diff -r` between upstream HEAD's `8c`
and APExp's shows no such hunk -- the two are identical there.

So the user's installed `/sys/src/cmd/8c` is what lacks it, and ***the
"stock 8c compiles it" measurement means "9front from before December
2025 compiles it"***, not "an unmodified compiler compiles it".

### APExp's kencc base is datable, and now dated

- It **has** `3ea08ad83` (2025-12-28, *"?c: grow regions dynamically"*):
  `reg.c` carries the `allocn`/`maxregion += 128` loop. We changed only
  the initial constant, 300 -> 600.
- It **lacks** `a68335214` (2026-06-10, *"cc: untangle class and type
  specifiers"*), which is where `struct Spec` comes from.

**So the fork point is between 2025-12-28 and 2026-06-10**, and the
`Spec`/`long` signatures in `sub.c` are upstream moving on, exactly as
suspected.

### What APExp's 8c actually adds to upstream HEAD

The whole list, from `diff -r` against the real upstream:

- `cgen.c`: `OALLOCA` (VLA) and the `true` -> `cond` rename.
- `cgen64.c`: the rename only. **So we have `f4c733880` (2025-09-23,
  *"c: use hint for register pair"*) untouched** -- which matters,
  since it is the most recent upstream work on REGPAIR itself.
- `txt.c`: complex (`typecmplx`, `iscmplx`), the VLA epilogue, `CLOCAL`
  added to one class test, and the `prtree` above.
- `swt.c`: `-J`, gated on `conformalign`.
- `reg.c`: `maxregion` 300 -> 600.

*Nothing there is on the path from one `vlong` member to another*, and
four of the five are gated, cosmetic or additive.

### The inconsistency in the diffed tree, and its cause

The tree the `diff -r` was taken from had `struct Spec` (2026-06-10)
in `cc/cc.h` **and** `nodrat` (removed 2025-12-27) in `8c/cgen.c`.
Upstream has `Spec`, has no `nodrat`, and never reverted, so **no
single 9front checkout can be in that state.**

**The cause is known and it is not kencc's**: that machine is the
development VM, and *its `sysupdate` is broken*. It is used because
GitHub authentication works on it, and normally that costs nothing
because nothing here touches the underlying system -- but a `diff -r`
against `/sys/src` is precisely a thing that does.

***SO THE 3768-LINE `cc.diff` AND THE 434-LINE `8c.diff` ARE VOID AS
STATEMENTS ABOUT STOCK.*** They compared APExp against a tree that is
part 2025 and part 2026. *Nothing was wrong with taking them; what was
wrong was reading them as a patch set*, which is the same error in a
third costume. The clone of real upstream replaces them and is what
every attribution above rests on.

**THE COMPILER MEASUREMENTS ARE ON A DIFFERENT AND CLEAN MACHINE**, and
they stand: a second VM on completely clean source is where stock `8c`
compiled `ar.c` and `regpair-probe.c`, and where all of `/sys/src`
cross compiled to 386. It can download but not push, which is why the
diffs came from the other one.

### So the live question is one grep wide

**What vintage is the clean VM?** Its `8c` is the one that compiles the
probe, and whether it has `ed3c7d491` decides everything:

```
grep -c nodrat /sys/src/cmd/8c/cgen.c     # 0 = has the rathole change
grep -c Spec /sys/src/cmd/cc/cc.h         # 0 = predates 2026-06-10
```

- **`nodrat` count 0** -- the clean VM is post-December-2025 and agrees
  with APExp on that hunk. ***Then the rathole change is exonerated and
  the fault is in one of APExp's five deltas***, of which only
  `maxregion` 300 -> 600 and the `CLOCAL` class test are neither gated
  nor inert.
- **nonzero** -- the clean VM predates it, and `ed3c7d491` or something
  after it is still the suspect.

*Two greps bracket that compiler's vintage exactly the way the clone
bracketed APExp's, and the second one is not redundant: it says whether
the bracket is the same one.*

### The decisive test

**Build upstream 9front HEAD's `8c`, unmodified, and run it on
`regpair-probe.c`** -- and the clean VM can do this without any GitHub
credential, since `git/clone https://github.com/9front/9front` only
needs to download.

- **It fails** -> the bug is upstream's, in or after `ed3c7d491`, and
  APExp merely has it. That is a 9front bug report with a three-line
  reproduction attached, and we can carry a local fix meanwhile.
- **It passes** -> the fault is in one of the five deltas above, and
  `reg.c`'s `maxregion` and `txt.c`'s `CLOCAL` are the two that are
  neither gated nor obviously inert.

Either way the `prtree` in `naddr` prints the shape on the failing
side, so the next round has the tree and not just the message.

### The clean VM is current 9front, and that exonerates upstream

```
bash-5.3$ grep -c nodrat /sys/src/cmd/8c/cgen.c
0
bash-5.3$ grep -c Spec /sys/src/cmd/cc/cc.h
8
```

`nodrat` gone and `Spec` present, so that machine is **after
2026-06-10** -- current 9front, and it carries `ed3c7d491`. **Its `8c`
compiles `ar.c` and `regpair-probe.c`.**

***So the rathole change is exonerated and this is not a 9front bug.***
Upstream HEAD works, APExp does not, and APExp's `8c` IS upstream HEAD
plus five things. **The fault is in our delta.**

### Which half: 8c or cc?

**There is no missing upstream `8c` work** -- `diff -r` against the
real upstream found only our five. **Every upstream change we lack is
in `cc/`**: `b43ec1215` (2026-04-11, *fix the fix of taking address of
incompletely defined types*), `9932a824a` (2026-03-02), `a68335214`
(2026-06-10, `Spec`).

So the fault is in **our five 8c changes**, or in **`cc/`** -- ours or
the upstream ones we lack.

**Reading rules the five out, one at a time:**

- `OALLOCA` is a new `case` in `cgen`; unreachable without a VLA.
- `true` -> `cond` is a rename.
- `swt.c`'s hunks are gated on `conformalign`, and this compile passes
  no `-J`.
- `txt.c`'s `iscmplx` addition is a third disjunct beside
  `typesu`/`typev`; **the vlong arm is untouched**.
- `typecmplx = typesuv` is read only by `pgen.c`, and only for RETURN
  values -- and **case 2 returns a vlong and compiles**.
- The two `CLOCAL` additions: one lists globals for `AGLOBL`, the other
  is inside `naddr`'s **`case ONAME`** -- and our node reaches
  `default: bad:` as an `OREGPAIR`, so it never gets there.
- `reg.c`'s `maxregion` 300 -> 600 is the initial size of an array that
  `3ea08ad83` made **grow dynamically**, so it cannot change
  correctness.

***Prediction, written before the run: the fault is in `cc/`, and the
split build below FAILS.*** What refutes it: that build compiling the
probe, which would put the fault in one of the five above and make the
reading wrong seven times over.

### The split build, and the one line it needs

Build `8c` from **APExp's `cc/` and upstream's `8c/`**. That pairing
compiles where the reverse does not, because upstream's `8c` references
none of `conformalign`, `talign` or `dupokall`.

***But it needs one line added, or it faults and the fault gets read as
a result.*** APExp's `cc/pgen.c` reads `typecmplx[...]`, and the only
thing that ever sets it is **APExp's own `8c/txt.c ginit()**:

```c
	typecmplx = typesuv;
```

Upstream's `ginit` does not, so `typecmplx` would be nil and `pgen.c:36`
would dereference it on the first function with a return value. Add
that one line to upstream's `txt.c` for the test.

*A test that crashes for a reason unrelated to the question is worse
than no test, and this one would have crashed in the first function.*

### A free control for the `ieeedtof` -0.0 fix

`mk` in `sys/src/cmd` with the **host's** compilers answers

```
6l -o ki.6 run.6 mem.6 ... float.6
farith: double fp to single fp overflow
ctime: double fp to single fp overflow
```

and **inside `apexp-sh` the same directory builds.** `sys/src/cmd/ki`
is byte-identical to upstream, so the input is not the variable: the
linker is.

***That is the bug APExp's own `6l/obj.c` fix repairs, observed from
the other side.*** Its comment says exactly this:

> Testing `h == 0` alone missed `-0.0`, whose `h` is `0x80000000`: it
> went on to compute an exponent of -1022 and reported "double fp to
> single fp overflow".

**And it is the control that fix never had.** This file's own rule is
that *a build which DOES contain a change cannot tell you the change
was needed* -- a green run looks the same for a necessary fix and an
unnecessary one. Here the unpatched compiler was run by accident, on
stock input, and failed in the predicted words. *Nothing had to be
replicated or reverted to get it.*

Not a bug for us, and nothing to do: recorded because a confirmation
that arrives free is worth the two minutes of writing it down.

### 8cu FAILS: the fault is in `cc/`, and the four 8c changes are cleared

```
cd sys/src/cmd/8cu && mk install
8cu regpair-min.c
regpair-min.c:101 bad in naddr: REGPAIR
```

**Upstream's 8c against APExp's `cc.a` fails identically** -- with and
without `-DLEADER`. The prediction written before the run held.

So **the fault is in the shared front end**, and the four non-rename 8c
changes (`OALLOCA`, the complex/VLA/`CLOCAL` edits in `txt.c`, `-J` in
`swt.c`, `maxregion` in `reg.c`) are now cleared **by measurement**
where they had only been cleared by reading. *The experiment was built
to answer one question and answered two.*

It also establishes that APExp's `cc.h` is a workable superset:
upstream's backend compiles against it once `true` is renamed.

### And the mechanism is visible in the OAS case

`com.c`'s `OAS` in APExp reads

```c
	if(l->op != ONAME && l->op != OIND && l->op != ODOT && l->op != OBIT)
	if(tlvalue(l))
		goto bad;
```

against upstream's unconditional `if(tlvalue(l)) goto bad;`, with the
comment *"Workaround for kencc bug: addable can be 0 here for ONAME
locals"*.

**`tlvalue` is byte-identical to upstream's and does exactly one
thing:**

```c
	if(!n->addable) { diag(n, "not an l-value"); return 1; }
```

***So the exemption has ONE effect: an assignment whose target has
`addable == 0` goes through, where upstream stops with a clean
diagnostic.*** That turns a front-end error into a backend crash -- a
node the front end knows is not addressable, handed to a code
generator that assumes it is, is exactly how a register PAIR reaches
`naddr`. **And it is invisible on amd64**, where a vlong is one
register and `cgen` never needs `naddr` on a pair.

*This is a mechanism argued from source, which this tree's tally puts
at about one in eight*, so it is not claimed yet. `com.c` now carries a
`warn` that fires when the exemption actually fires:

```
assignment target not addable: <op> of <type>
```

A **warning** and not a `diag`, deliberately: the exemption exists
because something really does leave `addable` at 0 for shapes that are
genuine lvalues, and turning it back into an error would break the tree
before anyone could read why. `warn` is gated on `debug['w']`, which
both `-FTVw` and `pcc`'s `-Fw` set, so it speaks in every build; `-v`
beside it prints the tree, since `warn` calls `prtree` under
`debug['v']`.

**If it floods, that is the finding** -- it would mean `addable` is
routinely 0 on assignment targets here and the exemption is
load-bearing across the whole tree rather than a corner. **So run it on
`regpair-min.c` before any tree build.**

### A dead store, found by the same build

`../cc/pswt.c:27 set and not used: isv` scrolled past while `8cu` built.
Mine: the `doswit` rewrite removed the `isv |= c->isv` the loop used to
carry, which left the `isv = 0` initialiser dead. One line, and it had
been warning in every backend build since. *A warning nobody reads is
the same as no warning*, which is the argument for keeping the build
output clean rather than for learning to skip a line.

### Backporting from upstream: what is missing, and what was taken

With the clone in hand the gap is small and enumerable. Everything
upstream has touched in `cc/` or the backends since APExp's fork
window opened:

```
a68335214  2026-06-10  cc: untangle class and type specifiers
b43ec1215  2026-04-11  cc: fix the fix of taking address of
                       incompletely defined types
9932a824a  2026-03-02  cc: bump max include directories limit
13c041218  2025-12-27  cc: reuse memory for Typetab by using allocn()

421b1cc87  2026-02-09  6c: disable storeprop optimisation (temporarily)
78b4f3f1d  2026-02-08  6c: implement storeprop peephole optimisation
3ea08ad83  2025-12-28  ?c: grow regions dynamically          [we have]
ed3c7d491  2025-12-27  ?c: eliminate .rathole for ...         [we have]
```

**Taken:**

- **`9932a824a`** -- `include[20]` -> `include[NINCLUDE]`, 64. Twenty
  was the limit since forever and *APExp reaches it easily*:
  `mount-include` binds four trees, every gnulib package passes `-I`
  for the shared tree, its own and `lib/`, and EDG's driver adds
  several more. The twenty-first `-I` was a hard `diag`. `lex.c` bounds
  the array with `nelem(include)`, so `cc.h` is the only file that
  moves.
- **`b43ec1215`** -- two lines in `tcomo`: `snap()` now runs before the
  `ADDROP` test rather than being skipped under it, so a forward-
  declared struct gets completed even when the expression is `&x`. The
  diagnostic fires on exactly the same inputs.

***And `b43ec1215` was applied DURING the `naddr` hunt on purpose***,
because it cannot move the measurement: the reproduction contains no
`&`, so `f & ADDROP` is false there and both versions run identically.
*A backport that could have moved it would have waited* -- changing
`cc/` while `cc/` is the thing under investigation is the confound this
file keeps warning about.

**Not taken, with reasons:**

- **`a68335214`** (the `Spec` refactor) rewrites how declaration
  specifiers are represented -- `garbt`, `simpleg`, `simplec`,
  `simplet` all change signature -- and `dcl.c` and `lex.c` are two of
  the files APExp has changed most. **It is a merge, not a backport**,
  and it should be done deliberately rather than in passing.
- **`78b4f3f1d` + `421b1cc87`** are a pair: 6c's `storeprop` peephole
  was implemented and then **disabled one day later**. We have neither,
  which puts us in the same state as upstream-after-the-disable.
  ***Backporting only the first would have been actively harmful***,
  and it is the one a naive "take the newest optimisation" sweep would
  have picked.
- **`13c041218`** sits on the fork boundary; whether we have it is
  worth checking before anyone assumes either way.

### FOUND: `typesuvinit[]` lost TVLONG and TUVLONG

```
upstream:  TVLONG, TUVLONG, TSTRUCT, TUNION, -1
APExp:     TSTRUCT, TUNION, TCFLOAT, TCDOUBLE, -1
```

**The two complex entries were put in place of the two vlong ones
instead of beside them.** `typesuv` is not a complex predicate: it is
the *"this type is handled as a memory object"* predicate, and
`typesu` -- struct and union alone -- sits beside it precisely so the
two questions stay apart.

`8c/cgen.c` opens with

```c
	if(typesuv[n->type->etype]) {
		sugen(n, nn, n->type->width);
		return;
	}
```

and `1c`, `2c` and `5c` carry the same line. With vlong out of the
set, a 64-bit value stopped going to `sugen` and fell into the ordinary
register path, where it is a register PAIR -- and a pair eventually
reaches `naddr`, which can only take an address.

***That is `bad in naddr: REGPAIR`.*** It stopped `objtype=386 mk
install` at `ar.c:586` and reduces to ten lines.

**And it is invisible on amd64 because `6c/cgen.c` has no such line**:
a vlong is one register there, the register path is correct, and
nothing notices the set is wrong. *The five backends that fail are
exactly the ones whose `cgen` consults this array* -- which is also why
`8cu` (upstream's backend, our front end) failed, and why `com.c`
turned out innocent.

#### How the search reached it, and what each step cost

Five hypotheses died to runs: register pressure, the two struct types
differing, the member name, position in the file, the OAS lvalue
bypass. Three things were cleared by reading: `com64.c` (identical to
upstream), `pgen.c`, and all five of our 8c deltas. **`8cu` moved it
from "somewhere in the compiler" to `cc/`, and the `com.c` swap cleared
the largest file in `cc/`** -- after which the remaining candidates
were the four `Spec`-entangled ones, and `sub.c` is where the type
tables live.

*The reduction did not find the bug; it made the bug cheap enough to
ask ten questions about.*

#### The second half is an ABI

`typecmplx` points at this array (`tinit`, and again in every backend's
`ginit`), and `pgen.c` uses it to decide whether a function returns
through a hidden `.ret` pointer. **So removing vlong also moved every
`vlong`-returning function off the hidden-pointer convention on all
eleven targets, amd64 included** -- silently and self-consistently,
because everything APExp builds is built by this compiler.

Restoring it restores upstream's convention and **needs `mk distclean`
before `mk install`**, like any other ABI change.

***And it predicts something worth checking on its own***: native code
built here and linked against the HOST's `libc.a` -- `cmd2/vts` and
`vtwin` -- has been disagreeing with it about every `vlong`-returning
libc call, `nsec()` among them. **That is a prediction and not a
finding**, and the way to settle it is to look, rather than to let it
explain anything retrospectively.

#### What would refute the fix

`regpair-min.c` compiling and `objtype=386 mk install` getting past
`ar.c` is the confirmation. If `regpair-min.c` still fails, the array
is not the whole story and `scon.c`, `pswt.c` and the `Spec`-entangled
files are still in front of us. If it compiles but something on amd64
breaks, that is the return-ABI half and it will show as a link or a
wrong value rather than a diagnostic.

### I broke the build: the two changes were a MATCHED PAIR

Restoring `TVLONG`/`TUVLONG` to `typesuvinit[]` alone broke
`sys/src/cmd`: a freshly built `6l` could not resolve a single libc
symbol while linking `7a`.

**Because APExp had made TWO changes, not one**, and they cancelled on
the 64-bit targets:

```
                 typecmplx points at      typesuv contains
upstream  6c     typesu                   vlong uvlong struct union
upstream  8c     typesuv (tinit default)  vlong uvlong struct union
APExp     6c     typesuv                  struct union cfloat cdouble
APExp     8c     typesuv                  struct union cfloat cdouble
```

***`typecmplx` is the RETURN ABI and `typesuv` is the sugen dispatch,
and upstream separates them in the BACKEND rather than in the array.***
6c, 7c and 9c point `typecmplx` at `typesu` because a `vlong` is a
register on those targets and must not be returned through a hidden
`.ret` pointer; the 32-bit backends take `tinit`'s default of
`typesuv`, where it is not.

APExp pointed every backend at `typesuv` *and* emptied `typesuv` of
vlong. On amd64 those cancel exactly -- the set is {struct, union,
complex} either way. On every 32-bit target the second change alone
survives, and `cgen`'s opening `if(typesuv[...]) sugen()` stops firing
for vlongs.

**So restoring one half moved amd64's return ABI**, `6l` was rebuilt
with hidden-pointer `vlong` returns, it called the host's `libc.a`
which returns them in a register, and the first thing that noticed was
every symbol in the next link.

*A fix that restores upstream's data without restoring upstream's use
of it is not a backport, it is half of one.*

### The fix, and why it is a third array

- `typesuv` = {vlong, uvlong, struct, union, **cfloat, cdouble**} --
  upstream's membership plus complex.
- **`typesuc` = {struct, union, cfloat, cdouble}** -- new, and what
  6c, 7c and 9c now point `typecmplx` at. It is upstream's `typesu`
  plus complex, and it is *exactly* what APExp's `typesuv` used to be,
  so those three targets are behaviourally unchanged.
- `typesu` is **untouched**, and that is deliberate: `signat` reads it,
  so widening it would move every type SIGNATURE in the tree -- and
  signatures are how the linker matches against the host's own
  `libc.a`. It is also `[NTYPE]`, so complex would not fit without
  widening the array as well.

Checked after writing: 6c, 7c and 9c read `typesuv` nowhere else, so
`typecmplx` was its only use there and the three are unaffected.

**`kc` (sparc64) does change**: it reads `typesuv` in `cgen.c`,
`swt.c` and `txt.c` and does not override `typecmplx`, exactly as
upstream does -- so it moves to upstream's behaviour. Untested target,
recorded rather than claimed.

### The other nine backends: what the fix predicts for each

The arrangement is now upstream's **exactly, modulo complex**, and
that is the whole basis for predicting anything about the other nine.
Upstream's `typesuvinit[]` is `TVLONG, TUVLONG, TSTRUCT, TUNION`; its
6c, 7c and 9c override `typecmplx = typesu` and the other seven take
`tinit`'s `typesuv`. APExp's `typesuv` is that list plus
`TCFLOAT`/`TCDOUBLE` and `typesuc` is `typesu` plus the same two. So
for every type upstream has, every backend's `typecmplx` membership
matches upstream's — **a failure that survives this is upstream's own
32-bit limit or one of APExp's other deltas, and not this.**

| cc | arch | reads `typesuv` in `cgen`? | `typecmplx` | `newvlongcode` |
|---|---|---|---|---|
| 1c | 68000 | yes | `typesuv` (default) | no |
| 2c | 68020 | yes | `typesuv` (default) | no |
| 5c | arm | yes | `typesuv` | no |
| 6c | amd64 | no | `typesuc` | no |
| 7c | arm64 | no | `typesuc` | **yes** |
| 8c | 386 | yes | `typesuv` | no |
| 9c | power64 | no | `typesuc` | no |
| kc | sparc64 | yes | `typesuv` | no |
| qc | power | no | `typesuv` (default) | **yes** |
| vc | mips | yes | `typesuv` | no |

**The `newvlongcode` column is why 5c and qc are predicted to move,
and it was not visible when their failures were recorded as separate
work.** `cc/pgen.c` tests `typecmplx` to decide the hidden `.ret`
pointer, and the `regret` arm underneath it is gated on
`newvlongcode`. With `TVLONG` gone from `typesuv`, a vlong return on
5c took **neither** arm; on qc it took the `newvlongcode` one, which
is not the convention the rest of qc expects. *`regpair-probe`
recorded both as failing on RETURNING a vlong — which 8c compiled —
and nothing at the time connected that to 8c's own failure.* One
cause, three symptoms, recorded as three pieces of work.

The written-down prediction, with its refutation condition for each
backend, is in `docs/notes/0.7-log.md` — made before the run, as the
rule in `CLAUDE.md` requires. Its load-bearing half is 5c and qc;
1c and 2c are predicted to **stay** broken, since they answered `GOK
in gopcode: AS` on cases with no vlong in them at all.

#### The run: eight of ten, and the two that fail are upstream's

**`regpair-min.c` compiles on all ten.** The probe compiles on eight:
**kc and vc answer `regpair-probe.c:201 unknown op in lcgen: CAST`**,
and line 201 is **case 3**, `d->offset = v` — a 32-bit value widened
into a 64-bit member.

- **5c and qc: the load-bearing prediction CONFIRMED.** Both compile
  the probe, the vlong return included. Their recorded failure on
  *returning* a vlong was this same missing pair of entries, through
  `pgen.c`'s hidden `.ret` pointer and the `newvlongcode` arm beneath
  it. **Three backends, three symptoms, one cause** — filed at the time
  as "at least three pieces of work".
- **1c and 2c: refuted, welcomely.** Both compile both files. `GOK in
  gopcode: AS` on cases with no vlong in them read as no 64-bit support
  at all, and it was this bug after all.
- **kc and vc: refuted**, and it was the clause that said a failure
  here matters more than any pass. For **kc** it is a move from
  compiling to failing. For **vc** it is not: the first run's two lists
  name nine backends and vc is in neither, so *a name absent from a
  list is not a measurement* — and that applies to a list in these
  notes as much as to a suite log.

**The mechanism is the 8c bug read from the other end.** `d->offset = v`
has type `vlong`, `cgen` sends it to `sugen`, `sugen` falls through
`default:` to `copy:`, and `copy:` calls `reglcgen` on the `OCAST`.
A value the front end does not hold as a memory object, handed to a
path that assumes one.

**Only two of the six dispatching backends fail, and the discriminator
is a way out of `copy:` for a 64-bit value:**

| cc | `cgen` → `sugen` for vlong? | way out of `copy:` | case 3 |
|---|---|---|---|
| 1c, 2c | yes | older `sugen(n, result, nn, w)` | compiles |
| 5c | yes | `cgen64()`, in `cgen.c` | compiles |
| 8c | yes | `cgen64()`, in `cgen64.c` | compiles |
| kc, vc | yes | **none** | **fails** |
| 6c, 7c, 9c, qc | no | n/a | compiles |

***And it is upstream's.*** `kc/cgen.c` and `vc/cgen.c` differ from
9front HEAD by **`OALLOCA` and the `true` → `cond` rename and nothing
else** (97 and 100 diff lines, every one in those two). The `typesuv`
dispatch at line 20, `sugen`, `copy:` and `lcgen` are upstream's
verbatim, and **upstream's `typesuvinit[]` carries `TVLONG`** as ours
does again. So upstream's own kc and vc fail on this, and *our fix
stopped masking it rather than causing it*: the same emptied table that
broke 8c was hiding a different gap on these two.

**This is the rule about a fix exposing code a process never reached
before, applied to a compiler.** And it is why the refutation condition
was worth writing in the form it was: "the fix moved a backend from
working to broken" was the right thing to watch for and the wrong
description of what happened. *kc was not working. It was not asked.*

**Not fixed**, as a decision: sparc64 and mips, nothing here builds for
either, and the repair is code generation for instruction sets with no
way to test it. In 0.6's open-bug inventory with the mechanism.

### Two instruments removed, having answered

- **`sys/src/cmd/8cu`** — upstream's 8c against APExp's front end. It
  FAILED, which is what moved the hunt from "somewhere in the
  compiler" to `cc/` and cleared all five of APExp's 8c deltas by
  measurement rather than by reading. Its own README said to delete it
  once it had answered; a second compiler in the tree is a maintenance
  cost and a thing to be confused by.
- **`com.c`'s "assignment target not addable" notice** — unconditional
  and once per translation unit. It **never fired**, so the four-op
  lvalue bypass is innocent. A short comment stays at the bypass
  saying so, because the suspicion is a natural one and should not be
  raised twice.

Also gone: `cc/com.c.9front` and `cc/README.bisect`, the scaffolding
for the swap experiment that cleared the largest file in `cc/`.

**What stays is `8c/txt.c`'s uncommented `prtree(n, "naddr")`.** That
arm only runs when the compile has already failed, so it costs nothing
in a working build, and it is the thing that printed the tree that
killed both surviving hypotheses. `bad in naddr: REGPAIR` names the
victim; the tree names the cause.

### The full backport survey: twelve upstream commits, four taken

Every 9front commit touching `cc/`, `cpp/`, `ld/` or any `?a`/`?c`/`?l`
since 2025-01-01, and what APExp does about each:

| commit | date | what | state |
|---|---|---|---|
| `f4c733880` | 2025-09-23 | c: use hint for register pair | **have** |
| `ed3c7d491` | 2025-12-27 | eliminate `.rathole` | **have** |
| `13c041218` | 2025-12-27 | Typetab via `allocn()` | **have** |
| `3ea08ad83` | 2025-12-28 | grow regions dynamically | **have** |
| `78b4f3f1d` | 2026-02-08 | 6c storeprop peephole | *skip* |
| `421b1cc87` | 2026-02-09 | 6c disable storeprop | *skip* |
| `9932a824a` | 2026-03-02 | include dir limit 20 -> 64 | **TAKEN** |
| `b43ec1215` | 2026-04-11 | address of incomplete types | **TAKEN** |
| `c144bcb6e` | 2026-06-01 | 5l `[F]HOREG` in `addpool` | **TAKEN** |
| `a68335214` | 2026-06-10 | untangle class/type specifiers | **TAKEN** |
| `be2b95b7c` | 2026-07-25 | 9a/9l/tl unused declarations | *skip* |
| `8e9bc0b69` | 2026-08-08 | 5l conditional return, profiling | **TAKEN** |

**The two arm fixes matter for 0.7** because arm is a cross-compilation
target and neither would ever have shown on amd64:

- `c144bcb6e` is two `case` labels. `addpool` listed `C_FOREG` and
  `C_SOREG` and not the two register-offset classes between them, so a
  constant that wanted pooling under those classes was not pooled.
- `8e9bc0b69` threaded the profiling `BL` onto `p->link` and then
  complemented the condition, which chains a conditional `RET` onto the
  wrong successor. It now builds the chain through `p->cond` and keeps
  the condition. **Reaches only `-p` builds on arm**, which is why it
  could sit unnoticed.

Both applied cleanly: after them, `5l/obj.c` and `5l/span.c` differ from
upstream only by APExp's own additions.

**Skipped, each for a stated reason:**

- `78b4f3f1d` + `421b1cc87` are a pair -- implemented, then **disabled
  the next day**. Having neither puts us where upstream is. *Taking
  only the first is what a "newest optimisation wins" sweep would do.*
- `be2b95b7c` deletes eleven declarations from `9a/a.h` as unused. They
  may not be unused *here*, the benefit is zero, and the build has
  already been broken once today by a change that looked inert. **Zero
  benefit, nonzero risk, skipped on purpose rather than missed.**
- `a68335214` is the `Spec` refactor: `garbt`, `simpleg`, `simplec` and
  `simplet` all change signature, and `dcl.c` and `lex.c` are two of
  the files APExp has changed most. **A merge, not a backport**, and it
  wants its own round.

#### Re-surveyed 2026-10-29: four new upstream commits, none applicable

The table above ended at `8e9bc0b69` (2026-08-08). Upstream has moved
to 2026-10-27 since, 151 commits, and **four of them touch the
compiler tree**:

| commit | date | what | state |
|---|---|---|---|
| `d02451eda` | 2026-09-01 | tl: do not offset text symbols by INITDAT | *n/a* |
| `dfff285be` | 2026-09-01 | tl: allow use of both `-D` and `-R` | *n/a* |
| `a0e76f2c5` | 2026-09-04 | libmach: how thumb executables are detected | *n/a* |
| `518d52dc2` | 2026-10-08 | libmach: set thumb pcquant to 2 | *n/a* |

**All four are thumb, and APExp ships no part of it**: upstream's
toolchain is `sys/src/cmd/tc` and `sys/src/cmd/tl` -- *compiler and
linker, and no assembler of its own*, Thumb being an ARM encoding --
plus `sys/src/libmach`, and APExp has none of the three. Nor is
`arm-thumb`, the name upstream uses for it, in the eleven-architecture
list. *Not applicable is a different answer from skipped*, and this is
the first entry in this survey that is the former.

***AND IT IS WORTH IMPORTING ONE DAY, BECAUSE THE EXPENSIVE HALF IS
ALREADY DONE.*** `tc/mkfile` is the ordinary backend shape --
`cgen.$O enam.$O list.$O mul.$O ...` against the shared `cc.a` -- so
**every C99/C11/C23 patch APExp has made lives in `cc/` and a thumb
backend inherits all of it untouched**, the `Spec` refactor included.
What would have to be written is the backend and the linker, and they
are one existing target's worth: `tc` is 10 files and 6971 lines
against `5c`'s 14 and 8219; `tl` is 11 and 9137 against `5l`'s 11 and
7243. The rest is `$objtype` plumbing this tree already has a walk
for -- a `stddef_arch.h` (32-bit, so 386's shape), the `_ARCHS` list,
`mount-include`, and whatever a build stops on next, *which is how the
386 cross-compile was done and the reason the other seven are left
undone rather than guessed*.

**The four commits above are the standing reason to remember this.**
They are recorded as not applicable, and the moment `tc`/`tl` arrive
they stop being that -- so a thumb import starts four commits behind
upstream rather than level, and this table is where to look.

***THE FIRST RUN OF THIS RE-SURVEY REPORTED "NOTHING NEW" AND WAS
WRONG.*** The query used git pathspecs `sys/src/cmd/[0-9kqv]c` and the
like, which matched **only the literal `cc`, `cpp` and `ld` paths** --
the bracket globs matched nothing, so three quarters of the compiler
tree was never looked at. The control caught it: run over the same
paths since 2025-01-01 it found **4 commits where the table above has
12**, and a table built by hand was the oracle that said so. *An empty
result from a pathspec is not a measurement until the same pathspec has
been shown to match something.* Re-run with 35 explicit directory
names, the control reproduces all twelve and the new four appear.

#### `a68335214` measured rather than feared: 28 hunks, 1 conflict

The entry above calls it "a merge, not a backport" and that judgment
stands, but it is now a shape rather than an apprehension.
`git format-patch` of the commit against this tree:

- **28 hunks across the five files; exactly ONE fails** -- `cc.y`
  hunk 6, at upstream line 1132.
- **Four apply only with fuzz** (`cc.h` 3, 5, 7; `cc.y` 4), and *those
  are the hazard rather than the failure*: a failed hunk announces
  itself, a fuzzy one is `patch` guessing a location. In `cc.h` and
  `cc.y` a silently misplaced hunk lands in the type tables, which is
  the exact class of bug that cost the eleven-round `typesuv` hunt.
- Divergence from the commit's own parent, for context: `cc.h` 148
  differing lines, `cc.y` 635, `dcl.c` 873, `lex.c` 682, `sub.c` 287.

***DONE. And the merge was not upstream's patch.*** What was actually
applied, by hand rather than by `patch`, because four of the hunks
would otherwise have been placed by guess:

- **`sub.c`, `lex.c` and `dcl.c` took upstream's change verbatim** --
  82, 22 and 2 changed lines, matching upstream's own counts to the
  digit, because APExp had never touched those four functions.
- **`cc.h` is where the merge is**, and the conflict is APExp's own:
  upstream puts `TUNSIGNED` at `NTYPE`, and APExp had already put
  `TCFLOAT` there for `_Complex`. *Before this commit `TCFLOAT` and
  `TAUTO` were THE SAME NUMBER, and `TCDOUBLE` and `TEXTERN` were
  too* -- harmless only because the complex codes are `etype` values
  indexing `[NCTYPE]` arrays and never enter the bit space (there is
  no `BCFLOAT`; a grep finds nothing). The pseudo-types now start at
  `NCTYPE`, after the complex codes.
- **`cc.y` needed APExp's own productions carried across**: the eight
  `complex`/`LCOMPLEXD`/`LCOMPLEXF` arms in `types:`, and the two
  `LALIGNAS` arms in `gname:`, none of which exist upstream.

**What the change BUYS is a number and not a tidy-up**, from
`specbits-model.py --old` against the same model on the merged tree:

| | before | after |
|---|---|---|
| `TCFLOAT` vs `TAUTO` | both 21, **alias** | distinct |
| `TCDOUBLE` vs `TEXTERN` | both 22, **alias** | distinct |
| highest type-bit shift | `1L<<31`, **0 spare** | 24, **7 spare** |
| class bits | same space as types | own space, **22 spare** |

*`long` is 32 bits under kencc*, so "0 spare" meant the next specifier
APExp wanted would have shifted off the end -- and **shifting off the
end is not a diagnostic, it is a wrong constant**, used to decide what
a declaration means.

**Checked on the host as far as the host can reach**: `bison -y` over
the grammar before and after gives **22 shift/reduce and 6
reduce/reduce both times, 0 errors**, so the refactor is type-only and
disturbed no production; a sweep of `cc`, `cpp` and all ten
`?a`/`?c`/`?l` finds **no surviving use** of the nine removed codes
(`TAUTO`, `TEXTERN`, `TSTATIC`, `TTYPEDEF`, `TTYPESTR`, `TREGISTER`,
`TCONSTNT`, `TVOLATILE`, `TNORET`); every `%Q` call site passes a
`Spec`, which matters because `%Q` is VARIADIC and a wrong argument
there is silent; and the two init tables fit their bounds (`TOLD` 25 <
`NALLTYPES` 26, `CGNORET` 9 < `NCGTYPE` 10).

**`y.tab.c` is NOT committed** -- `mkfile`'s `YFILES=cc.y` regenerates
it -- so nothing generated needs to go with this.

***BUILT AND MEASURED ON THE VM. The compilers rebuild and the
backends behave exactly as recorded.***

`regpair-min.c` compiles under **nine** backends with no output.
`regpair-probe.c` compiles under seven and fails under **kc and vc**
with `regpair-probe.c:242 unknown op in lcgen: CAST` -- *which is the
pre-existing fault this file already records*, upstream's and not
ours, on case 3. **Identical to the baseline, so the merge moved
nothing.** `bool-test` prints `all bool cases passed`;
`designated-init-test` prints `all ok`.

***AND `qc` CLOSES IT: ten of ten now, matching the baseline to the
digit.*** The first run covered nine and `qc` was the gap -- *a name
absent from a list is not a measurement until you have checked the
name could have been present*, and it could, being one of the two
whose recorded `vlong`-return failure turned out to be the `typesuv`
bug. Run since: `qc regpair-probe.c` and `qc regpair-min.c` both
compile silently. So **eight of ten compile the probe**
(`1c 2c 5c 6c 7c 8c 9c qc`) and ten of ten compile `regpair-min`,
which is exactly what this file recorded before the merge.

**`compound-literal-test` reports `1 failure(s)` and it is NOT this
merge's**; the mechanism is in 0.6's open-bug inventory, and the check
that it is not ours is that the merge's entire `dcl.c` change is one
hunk in `fndecls()` while `compoundlit()`, `adecl()` and
`case OARRAY:` are untouched.

***WHAT WAS NOT CHECKED BEFORE THE BUILD, AND COULD NOT BE FROM
HERE.***
The VM must run `mk install` in `sys/src/cmd`, and then the rule this
tree already carries for any change to `cc/`'s type tables: **run
`regpair-probe` and `regpair-min` against all ten `[1-9kqv]c`
backends.** That rule was written after the `typesuv` hunt, which is
the same kind of table in the same file.

**The entry below is kept for what it measured before the work**:
`cc.y`
means regenerating the parser, *kencc's `cc/` and its backends cannot
be compiled on the build host* (their sources need Plan 9's `<u.h>`,
which is why the models in `sys/lib/tests` exist -- **`cpp` is the
exception and `cpp-xcheck` builds it with gcc**; this line said "kencc"
and the overgeneralisation cost a whole campaign, see *The hideset*
below), and the tree's own rule after any
change to `cc/`'s type tables is to run `regpair-probe` and
`regpair-min` against **all ten** `[1-9kqv]c` backends. So the round
ends with a VM build and ten compiles, and the four fuzzy hunks are
placed by hand and read before any of that.

**Two false alarms, both checked rather than assumed**: `5l/span.c`'s
`Reloc` block looked missing and is merely placed elsewhere in our
copy; and the uniform five-file difference in every `?c` directory
(`cgen.c`, `mkfile`, `reg.c`, `swt.c`, `txt.c`) is APExp's own VLA,
`maxregion` and `-J` work rather than upstream drift.

`tc` and `tl` -- arm-thumb -- exist upstream and not here at all. Not a
gap: arm-thumb is not in `_ARCHS`.

## The hideset: `CONCAT` inside a macro whose name was pasted

**clisp's `flo_rest.d:338` answered `name not declared: TO_F_`**, and the
hunt that followed cost three probes, five mechanisms read out of
`cpp/macro.c` and refuted by it, and two reading errors — and then was
settled in one run by an instrument that should have existed from the
start.

### The bug

`cpp/expand()` painted the expansion like this:

```c
hs = newhideset(trp->tp->hideset, np);
for (tp=ntr.bp; tp<ntr.lp; tp++)
	if (tp->type==NAME) { ... tp->hideset = hs ... }
```

that is, `HS(name) | {macro}`. **Prosser's algorithm — which the rest of
this file implements — specifies `(HS(name) & HS(')')) | {macro}` for a
function-like macro**, and the intersection is not decoration. It is the
only thing that stops a hideset outliving the expansion that created it.

It shows only when a macro's NAME is a token manufactured by `##`. Such
a token carries the hideset of the paste machinery that built it, so with
the union every name in the pasted macro's body inherited it — and any
macro that helped build the name stayed hidden inside that body for
good. clisp hits it through `lispbibl.d`'s ordinary two-level idiom:

```c
#define CONCAT_(a,b)  a##b
#define CONCAT(a,b)   CONCAT_(a,b)
```

`flo_rest.d:289` is `CONCAT(GEN_LF_op2_,s)(...)`, so `GEN_LF_op2_0`
arrives holding `{CONCAT_, CONCAT, GEN_F_op2, floatcase}` — and its body
contains `CONCAT(TO_F_,r)` at `:303` and `:310`, which therefore never
expanded. The `)` closing the `GEN_LF_op2_0(...)` call comes from
`GEN_F_op2`'s own body and was never part of `CONCAT`'s expansion, so
the intersection drops `CONCAT` and keeps everything genuinely still
being replaced.

**The machine printed the set rather than the mechanism being argued**,
with one `fprintf` in `expand()`:

```
expand CONCAT: callsite hs=
expand CONCAT_: callsite hs=CONCAT
expand TO_1: callsite hs=CONCAT_ CONCAT
expand OUTER: callsite hs=
expand CONCAT: callsite hs=OUTER
expand CONCAT_: callsite hs=CONCAT OUTER
expand INNER_0: callsite hs=CONCAT_ CONCAT OUTER
```

`TO_1` gets the same paint and does not care, because its body contains
no `CONCAT`. That is why the `direct` case always worked, and why seven
cases of `cppaste-probe.c` all passed.

Five lines reproduce it, and they are `V1`/`V2` in
`sys/lib/tests/cpp-xcheck/hideset-cases.c`:

```c
#define CONCAT_(a,b)  a##b
#define CONCAT(a,b)   CONCAT_(a,b)
#define TO_1(x)       ((x)+1)
#define INNER_0(x)    CONCAT(TO_,1)(x)
#define OUTER(s,v)    CONCAT(INNER_,s)(v)
V1 CONCAT(TO_,1)(7)   /* ((7)+1) everywhere */
V2 OUTER(0,7)         /* ((7)+1) under gcc, CONCAT(TO_,1)(7) under kencc */
```

### The fix is in two halves and the first half alone HANGS

`intersecthideset()` in `cpp/hideset.c`, and `chs` in `expand()`. With
only that, **`a(2)` for mutually recursive `a(x)->b(x)`, `b(x)->a(x)`
preprocesses for ever** — because the distribution loop painted NAME
tokens only, so a `)` written in a macro body carried hideset 0, every
intersection was empty, and each expansion forgot the other. The loop
now paints `NAME` and `RP`. Only those two types' hidesets are ever
read — `expandrow` tests a NAME, and the intersection reads
`trp->tp[ntokc-1]`, which `gatherargs` guarantees is the `)` — so two
types is the whole algorithm.

*The recursion cases existed before the fix was written and are what
caught it*, which is the one time in this hunt that writing the
refutation condition down first paid immediately.

### And the fix made an existing cost visible, which turned into a 27x speedup

With RP painted as well, clisp's `spvw.c` went from sixteen seconds to
minutes. **The cost was not new.** `newhideset()` compared its candidate
against *every* existing hideset, so one expansion cost O(nhidesets) and
a file cost quadratic in it — the unpatched cpp already spent most of
those sixteen seconds there. `hideset.c` now interns through a 4096-bucket
hash over the set's contents, which is sound because `inserths` keeps
every set sorted and deduplicated, so at most one entry can match and the
first match is the answer exactly as the linear scan's was.

Measured on the host, `spvw.c` with clisp's real flags and APExp's own
headers:

| | misc.c | spvw.c |
|---|---|---|
| before | 478 ms | 15429 ms |
| after (fix + hashed interning) | 94 ms | 579 ms |

**27x on `spvw.c`.** *A correctness fix that arrives with a large
speedup is unusual enough to be worth saying plainly: the slowdown is
what made anybody look at `newhideset` at all.*

The pointer is hashed as `uvlong` and not `ulong`, because kencc is
LLP64 and a `ulong` cast drops the top half of every `Nlist *` on amd64;
and not as `uintptr`, because that is a recent addition to 9front's
`<u.h>` and this file is built by whatever host cpp the bootstrap starts
from.

### The measurement

`sys/lib/tests/cpp-xcheck/` — see `docs/notes/instruments.md`. Numbers:

- `hideset-cases.c`: PASS, kencc cpp agrees with gcc on every line,
  including **C99 6.10.3.5 EXAMPLE 3 verbatim**, whose expected output
  the standard writes down.
- the real `lisparit.c`, generated locally with clisp's own
  `comment5|gctrigger|varbrace` and preprocessed with APExp's own
  headers: **12 residual `CONCAT` before, 0 after** — and 12 is what the
  VM's `lisparit.i` had shown, to the digit.
- regression, clisp's 31 translation units: **29 byte-identical, plus
  `lisparit` (the fix) and `spvw`, whose two differing lines are
  `__TIME__` fifteen seconds apart because the old binary took fifteen
  seconds.**
- regression, every `.c` under `sys/src/ape/lib/ap`: **1128 files, 1128
  byte-identical, 0 differ.**

### Three reading errors, each of which cost a round

1. **The failing sites were not where these notes said.** They are
   `flo_rest.d:303` and `:310`, inside `GEN_LF_op2_0`, two per `s=0`
   call site — six call sites, twelve failures. They had been keyed to
   164/202/240/254/266/278, and a correlation built on top of that
   ("six `CONCAT(LFlen,s)`/`CONCAT(TO_F_,r)` pairs, six failures").
   *There is no such correlation.* The residue was identified from its
   text, and `LF_shorten_LF_1`/`_2` appear at 303 and 310 and nowhere
   else — the line numbers were assigned from the shape of the arm
   instead of from the only part of the text that names a line. **Six
   pairs cannot make twelve, and twelve was already written down.**
2. **Three probes were built upward from guesses and all three came back
   negative.** `cppaste-probe` (7 cases, paste constructs),
   `cpplimit-probe` series A (token count, 16405) and series B (line
   length, 135221 chars). Reducing DOWNWARD from the real macro text —
   `cppclisp-probe.c`, `GEN_F_op2` copied character for character —
   reproduced it immediately. *The rule this tree already has about
   replicating the code in front of you rather than the code you
   remember, applied to a preprocessor.*
3. **Two mechanisms were read out of `macro.c` and refuted by `macro.c`**
   (leading whitespace is a field `normtokenrow` clears; a leading `NL`
   is deleted by `gatherargs:331`), and the real cause was in
   `expand()`'s last five lines the whole time — a line nobody read
   because it looked like bookkeeping.

### The correction that outlives the bug

**This file said kencc "cannot be compiled on the build host at all",
and for `cpp` that is wrong.** The claim is true of `cc/` and the
backends, which is why the models in `sys/lib/tests` transcribe
functions instead of compiling them — but `cpp` uses eleven Plan 9 names
in total and about sixty lines of shim make it build with gcc. *The
instrument that answered this in one run was available for the whole
campaign and nobody looked, because a true statement about the compiler
had been generalised to a directory it did not cover.* Check which
sources actually need `<u.h>` before accepting that a question needs the
VM.

## Building kencc on the build host

**All ten C compilers build with gcc on Linux and run there**, from
APExp's own `sys/src/cmd/cc` and `sys/src/cmd/[1-9kqv]c`. The harness is
`sys/lib/tests/hostkencc/`; read that script before trusting a number
from it, because its fidelity limits are the point.

This follows `cpp-xcheck` and the correction it forced: this file used to
say kencc "cannot be compiled on the build host at all", which is true of
nothing in particular. **cpp needed eleven Plan 9 names; the compilers
need a vendored library that was already in the tree.**

### What it is built from

| piece | where |
|---|---|
| the compilers | `sys/src/cmd/cc`, `sys/src/cmd/[1-9kqv]c` — **the shipped sources, unforked** |
| Plan 9 API on Unix | `sys/src/external/go1.4/{include,src/lib9,src/libbio}` |
| the Unix half of `cc/compat.h` | `hostkencc/compat-unix.c` |
| three name renames | `hostkencc/prelude.h` |
| `cc/mkenam` without `ed` | `hostkencc/mkenam.sh` |
| stand-in native headers | `hostkencc/plan9/{u.h,libc.h}` |

**go1.4's `lib9` compiled with gcc on the first attempt — 89 objects, no
diagnostics** — which is unsurprising once you look: it is plan9port's
library, with `run_unix.c`, `tempdir_unix.c` and `_p9dir.c`. It is the
same lineage as `goken9cc` (which forked the Go repository in October
2010 and has since replaced the libc and the build system) but newer and
already here. *The portable layer this tree needed had been vendored for
go's bootstrap all along.*

`lib9/main.c` must be in the link: `go1.4/include/libc.h:366` is
`#define main p9main`, and GNU ld does not search archives for the entry
point the way Plan 9's linkers do, so `cc/lex.o` is also named
explicitly rather than pulled from `cc.a`.

`compat-unix.c` is `cc/compat` with **two functions changed and eight
verbatim**: lib9 implements Plan 9's `create`, `seek`, `dup`, `exec`,
`getwd` and even `wait` returning a `Waitmsg*`, so only `systemtype()`
and the allocator differ. Plan 9's `alloc` bump-allocates over `end[]`
with `brk` and replaces `malloc`/`free` with never-freeing versions;
go's own portable `cc` uses the host allocator (`go1.4
src/cmd/cc/lex.c:1553`) and so does this. *That difference cuts in our
favour*: a use-after-free in the compiler is invisible under a
never-freeing bump allocator and may fault here, so the host build is
strictly better at finding one — and can run under ASan or valgrind at
all.

### Three host flags, no source forks

- `-fcommon`. Every backend's `gc.h` carries bare `int hintabsize;`-style
  **tentative definitions**, which each including TU defines; Plan 9's
  linkers merge them and gcc 10+ defaults to `-fno-common` and refuses.
  Six of the ten fail to link without it.
- `-include prelude.h`, for three collisions and nothing else: `IOUNIT`
  (Plan 9's 9P I/O unit, used only to size a buffer) and kencc's own
  `long round(long,int)` and `int log2(uvlong)` against glibc's
  `<math.h>`. **The rename cannot be a plain `-D`**: glibc builds those
  declarations through macros (`__MATHCALL_VEC (log2,, ...)`) and
  renaming the name inside the invocation breaks the expansion —
  measured, `expected ';' before 'extern'` on every file. So `<math.h>`
  is included first with its real names and the renames apply after.
- bison rather than Plan 9 yacc, and the harness **prints the conflict
  counts** (22 shift/reduce, 6 reduce/reduce — the recorded baseline) so
  a `cc.y` change that moves them is visible here instead of on the VM.

### Two real tree defects it found immediately

1. **`cc/cc.h:47`'s `NVAR` was `BITS*sizeof(ulong)*8` while `bits.c`
   hardcodes 32** (`c.b[n/32] = 1L << (n%32)`). Those agree only where
   `ulong` is 32 bits — every kennc target — so a 64-bit `ulong` makes
   `NVAR` 320 against 160 addressable bits and `bsetc(319)` writes four
   words past `Bits.b[5]`. It is `BITS*32` now, the same number on Plan 9
   and therefore inert for every shipped compiler. *A latent
   out-of-bounds write, not a bug anything had observed* — nothing in the
   host build reached it, since only a function with more than 160
   register candidates would.
2. **`7c`, `9c` and `qc` declared `int swcmp(void*, void*)`** while the
   shared `cc/pswt.c` defines `swcmp(const void*, const void*)` and the
   other seven backends declare it that way. Harmless at runtime, a
   straight declaration bug, and three of ten disagreeing is the kind of
   thing a per-backend build never surfaces.

### What is sound and what is not

**kencc is LLP64; the host build is LP64.** The host `long` is 64 bits
where every kencc target's is 32.

- **Sound**: does it compile, does it crash, does it diagnose, what the
  parser accepts, what the type machinery does — and above all A/B
  between two builds of the *same* sources, where both sides share the
  host's widths and the difference is the change under test.
- **Unsound**: anything keyed on `long` being 32 bits. `specbits-model.py`
  exists for exactly this — `TNORET` was `1L<<31` with zero shifts spare
  on the target and 32 spare here, so an overflow that is real there
  cannot appear at all. Constant folding of `long` expressions is the
  other family.

`-m32` is not the way out, and was checked: this host has no 32-bit
runtime, and gcc `-m32` gives a 32-bit *pointer*, where kencc on amd64
has a 32-bit `long` and a 64-bit pointer. **Neither host model matches;
the LP64 one at least gets pointers right.**

**The linkers are NOT built here and that is deliberate.**
`[1-9]l/pass.c` uses `sizeof(long)` to lay out *target* data
(`newdata(et, off, sizeof(long), D_EXTERN)`), which is 8 on the host
where it must be 4. The compilers' `sizeof(long)` uses are host
allocation sizes and merely over-allocate; the linkers' are the emitted
image. Fixing that means deciding, per site, whether the constant is the
host's word or the target's — real work, and not needed to answer a
front-end question.

### The fidelity evidence, and the one control still outstanding

**`hostkencc.sh --probe` reproduces this tree's recorded ten-backend VM
result exactly**: all ten compile `regpair-min.c`, eight compile
`regpair-probe.c`, and the two failures are **`kc` and `vc` on case 3**,
`regpair-probe.c:242`, `unknown op in lcgen: CAST`. That is an
independently recorded pass/fail pattern across ten backends, matching in
which backends fail and which construct does it. *It is the strongest
fidelity evidence available without the VM, and it is still not codegen.*

`hostkencc/agree.c` is the control that settles codegen.

### The control has been run, and it found a real bug on the first diff

VM `6c -S agree.c` against host `out/bin/6c -S agree.c`, **131 lines
each**.

**`widecase` differed semantically.** The host emitted

```
CMPQ	BP,$4294967296
```

— an immediate x86-64 does not have — where the VM materialises the
constant:

```
MOVQ	$4294967296,SI
CMPQ	BP,SI
```

The cause is `6c/cgen.c`'s `immconst()`, whose whole body was

```c
long v;
...
v = n->vconst;
return n->vconst == (vlong)v;
```

a round trip that answers *"fits in 32 bits signed"* only because
kencc's `long` **is** 32 bits. The comment above it says exactly that,
so the intent was always the width and the implementation named a type.
On the host, `long` is 64 bits, the round trip is lossless for every
value, and `immconst()` returned 1 for everything. **`int v` now** — the
same number on every kencc target, and it says what was meant. With it,
`widecase` matches the VM instruction for instruction, PC offsets
included.

*This is the second member of the family `NVAR` opened*, and the more
serious one: `NVAR` was latent, this one made a host-built compiler emit
a nonexistent instruction. Only `6c` has the shape — a grep for the
round-trip idiom across all ten backends finds this one site, which
fits, since only amd64 has 64-bit immediates to decide about.

**Identical from the start**: `s_size`, `b_size`, `widen`,
`ulongshift`, `manylocals`, and every store in `bits`.

### What remains, and why it is not fixed

The order of commutative terms in `larith` and in `bits`'s final sum.
**Identical instruction multisets, different accumulation order, same
value.**

It comes from `cc/scon.c`'s `acom2`, which sorts the terms of an add
chain, and whose comparators `acomcmp1`/`acomcmp2` end

```c
if(t2 > t1)
	return 1;
return -1;
```

— comparing **the addresses of the array elements being sorted**, which
`qsort` is permuting as it runs. So the permutation of equal terms is
whatever the host's qsort does, and glibc's is not Plan 9's. **Measured
with an instrumented `acom2`**: `larith`'s seven terms go in as
`13,14,-60,59,3,88` and come out reversed, with every compared pair a
tie on `mult`.

*Not fixed, deliberately.* A stable tie-break would change generated
code for every binary on Plan 9 and buy no correctness — both orders
compute the same value, and C leaves the order of these operands
unspecified. It is recorded because it is **the reason a host/VM diff
can never be byte-exact**, and because compiler output that depends on
qsort's tie-breaking is a reproducibility hazard in its own right. If
anyone wants byte-exactness later, the change is one line in each
comparator and a one-time codegen churn across the tree.

***AND A CONTROL THAT CANNOT SEPARATE THE HYPOTHESES IS NOT A
REFUTATION.*** The qsort mechanism was declared refuted first, because
relinking the host `6c` against a hand-written insertion sort produced
the **same** output as glibc's qsort. That proves nothing: both
algorithms reverse a run of ties under this comparator, so the
experiment could not tell the hypotheses apart. *This tree's own rule
about a check whose negative result has two explanations*, met from the
inside. The instrumented `acom2` is what settled it.

### So the standing position on codegen

**Sound, with one named exception.** A host/VM diff of `agree.c` should
show the two `acom2` orderings and nothing else; anything further is a
finding. Re-run it after any change to `cc/` or `6c/`.

### And the first thing that looked like a host artifact was not one

`6c -S` on `int f(int x){return x;}` answers `MOVL BP,AX`, which reads as
a parameter register-allocated with nothing loading it. It is correct:
**`6c/6.out.h:811` is `REGARG = D_BP`**, so kencc's amd64 convention
passes the first word-sized argument in BP and `cc/pgen.c:57` spills it.
*The output was called wrong, and `NVAR` was blamed for it, before the
convention was looked up.* `-N` is what made it plain — it disables
`regopt` (`cc/pgen.c:110`) and the prologue's `MOVL BP,x+0(FP)` is then
visible as a spill rather than a mystery.

### An instrument fault worth keeping

**kencc's `diag()` writes to STDOUT, not stderr** — `Bprint(&diagbuf, ...)`
goes to fd 1. The first version of the `--probe` sweep captured
`2>&1 >/dev/null` and reported **all ten backends passing
`regpair-probe`**, the two that fail included. *A check that passes for
the wrong reason*, and it was caught only because this tree had already
written down that the answer is eight of ten. A harness for a Plan 9
compiler must capture stdout.

## `Node.xoffset` was 32 bits, so an address offset above 2^31 was lost

**The symptom was in clisp and not in the compiler.** `lisp.run` reached
`init_reader` and died: `funcall(L(make_hash_table),4)` was handed
something `funcall` did not recognise as a function. `L(name)` builds a
SUBR object as

	&subr_tab_data.D_name + (subr_type << 48)

so the type tag is a LINK-TIME CONSTANT with bit 48 set. `acid: asm()`
on the running binary showed

	allocate_syntax_table+0x44   MOVL $0x41d5b0,BP

where `6c -S` for the same line on the BUILD HOST was

	MOVQ $subr_tab_data+281474976722416(SB),BP

— 281474976722416 being `(1<<48) + 0x2DF0`. **Every CLISP object built
this way was arriving untyped.**

### The measurement, which is the part worth copying

`sys/lib/tests/tagconst-probe.c` is the five-line case: a `long a[8000]`
in an `extern struct`, and `return (uchar*)&s.a[1470] + ((uint64)1<<48);`.
It needs no headers and no libc, so `6l -l` can link it, and it was
written with **three** named outcomes rather than two — compiler right
and linker right, linker truncated, or object file truncated — because
the compiler and the linker can each lose the constant on their own and
the symptom is identical.

**The answer was the third one, which no reading had predicted.** The
VM's very first command,

	6c -S tagconst-probe.c | grep MOV
	    MOVQ	$subr_tab_data+5880(SB),AX

cleared the object-file writer and the linker in one line. The note in
the probe at the time said the next thing to find was "a `long` inside
`6l` holding something 64 bits wide"; the field was in `6c`, and *the
plausible reading named the wrong component while the cheap measurement
named the right one.*

From there, three candidates and two refutations, all on the host:

- **`6c/txt.c`'s `naddr` local `long v`**, which the `OADD` case adds
  into `a->offset`. Narrowed to `int` on a host build: output
  **unchanged**. Refuted — this expression never reaches that case.
- **`6c/swt.c`'s `zaddr` local `long l`**, the object-file writer's
  truncation test for `T_64`. Already fixed in `6c`, `7c` and `9c` for
  its own sake, and already known to be inert on Plan 9 where `long` is
  32 bits anyway. Not this.
- **`cc/cc.h`'s `Node.xoffset`, declared `long`.** Found by printing the
  tree after each pass — `6c -S -t` — which shows

	 == a complex ==
	   ADD IND UCHAR
	      CONST "281474976716536" IND UCHAR
	      ADDR IND LONG / NAME "subr_tab_data" 0

	 == x complex ==
	   ADDR <13> IND UCHAR
	      NAME "subr_tab_data" 281474976716536 <10> LONG

  so the constant is folded INTO THE NAME at the `x` pass, by
  `6c/sgen.c:122`'s `xcom`: `l->xoffset += r->vconst;`.

**The control is what made it a result rather than a third hypothesis.**
A gcc-built host compiler has a 64-bit `long` and therefore cannot
reproduce the VM's truncation by itself — so `xoffset` was narrowed to
`int` on purpose, and the host `6c` then printed `+5880`, the VM's answer
to the digit. Restored, it prints the full constant. *Reproduce the fault
by narrowing the field, not by widening it and hoping.*

### The fix, and its two companions

- `Node.xoffset` is `vlong`. It is an ADDRESS offset, so it must be as
  wide as a target address and not as wide as a target `long`; `Adr.offset`
  is already `vlong` in `6c`, `7c` and `9c`. Three `%ld` in `cc/sub.c`'s
  `prtree1` become `%lld`, and the eight `xoffset += (long)r->vconst`
  casts in the backends' `ODOT` cases lose the now-pointless `(long)`.
- **`6c`'s and `8c`'s `sconst()` had `long v`** where the other eight
  backends already say `vlong vv`. `v = n->vconst` then holds the LOW
  HALF of a wide constant and passes the `±32766` range test, so
  `(uvlong)1<<48` came through `sconst` as 0 and was called *small*.
  Both now `vlong`.
- `naddr`'s `v` is `vlong` in `6c`, `7c` and `9c` — refuted as clisp's
  path, but it narrows `Adr.offset` on the way through the function in
  all three and is wrong for the same reason.

`5c`, `kc`, `qc` and `vc` keep `long Adr.offset`, so their `naddr` is
internally consistent and is left alone; that `kc` and `vc` are 64-bit
targets with a 32-bit `Adr.offset` is a bigger thing and neither builds
anything today.

### What was checked afterwards

- `agree.c`, the codegen control, is **identical before and after** —
  131 lines each, no instruction moved. The change is inert on
  everything that corpus covers and reaches only the wide-offset case.
- All ten backends build with gcc, and `hostkencc.sh --probe` reproduces
  the recorded answer exactly: ten compile `regpair-min`, eight compile
  `regpair-probe`, `kc` and `vc` fail at `:242`.
- `clisp-mirror.sh --compile`: 31 translation units, 0 errors.

### And widening `xoffset` exposed the second half: `CMP r64, imm64`

**The failure moved EARLIER, which is the tell.** With `Node.xoffset`
widened, `lisp.run` stopped in `init_packages` — before `init_reader`,
where it had stopped the round before. `lstk()` gave the chain

	endp()+0x3b			list.d:464
	nreverse(...)+0xc5		list.d:155
	init_packages()+0x490
	initmem()+0x73 / init_memory()+0x32d / main()+0x7e

so `endp` had taken its error branch — the object ending the list was
neither a cons nor NIL — and then faulted *inside the error branch*,
`MOVQ 0x8(BP),BP` with BP 0, because `back_trace` is null when `endp` is
called from C rather than from its LISPFUN. **That second crash is
upstream's and is secondary**; the question is why `nullp()` said no.

`hostkencc` answered it without another VM round. The host `6c` compiles
the same `list.c` to the same instructions the VM's `asm()` showed, and
`nullp(obj)` is

	CMPQ	BP,$symbol_tab_data+1125899906842624(SB)

— `NIL`, which is `type_constpointer_object(symbol_type,&symbol_tab.S_nil)`,
an address plus a tag at bit 50. **x86-64 has `MOV r64, imm64` and has
no `CMP r64, imm64`.** `6l/span.c`'s `oclass` returned `Yi32` for
`$sym+off(SB)` whatever the offset — the line carried its own
`TO DO: Yi64` — and `optab.c`'s `ycmpl` has rows for `Yi8` and `Yi32`
only, so `Zm_ilo` called `put4` and **wrote thirty-two bits with no
diagnostic**.

***THE TWO BUGS CANCELLED, WHICH IS WHY ONLY FIXING ONE MADE THINGS
WORSE.*** While `xoffset` was 32 bits the compiler truncated the
constant on BOTH sides of that comparison, so `nullp()` compared two
equally wrong values and got the right answer. Widening `xoffset` made
the materialised NIL correct and left the compared NIL truncated, so
every list looked dotted. *This tree's rule about a fix reaching code
nothing reached before, in its sharpest form: the code was not new, the
agreement was.*

**Fixed in both places, and deliberately so:**

- `6c/cgen.c`'s `hardconst()` now answers true for an `OADDR` whose
  `ONAME` carries an offset that does not fit a signed 32-bit
  immediate, so the constant is loaded into a register first. The
  shape was already half-known: `boolgen`'s `l->addable == 13` test
  carries the comment *"bad, 13 is address of external that becomes
  constant"* — and only the LEFT operand was covered. `immconst()`
  could never have caught it, because `xcom` has folded the addition
  into the NAME and the node is not an `OCONST` at all.
- `6l/span.c`'s `oclass` returns `Yi64` when the offset does not fit.
  `MOVQ` then matches `ymovq`'s `Yi64,Yrl,Ziq_rp` and writes all eight
  bytes; **everything else, `CMPQ` included, has no `Yi64` row and now
  fails loudly in `asmins`.** That is as much the point as the `MOVQ`
  is — `6c` should never hand the linker one, and if it does we must
  say so rather than `put4` it. The decision is on the OFFSET alone and
  not the final address, because symbol values are not all assigned
  when `oclass` runs and an address is small and positive. Its `long l`
  is `int` now, the `immconst` fix a third time.

**Measured.** Across clisp's 31 translation units, compares of the shape
`CMP[QL] reg,$sym+<wide>(SB)`: **2001 before, 0 after.** `endp` now
loads NIL into SI and compares registers. `agree.c` is identical again,
all ten backends build, `--probe` reproduces eight-of-ten, and the
mirror compiles 31 TUs with 0 errors.

**`6l`'s half is measured now too**, on the VM, and the bytes are the
measurement rather than the mnemonic:

	200028 48b8f816400000000100 (105) MOVQ $subr_tab_data+281474976716536(SB),AX
	200033 48bff816400000000100 (146) MOVQ $subr_tab_data+281474976716536(SB),DI
	20003d 4839fd               (146) CMPQ BP,DI

Ten bytes each — `Ziq_rp`, the whole 64-bit immediate, with bit 48 the
`01` in the ninth byte — and a register-to-register compare. *That the
disassembly says `MOVQ $...+281474976716536(SB)` proves nothing on its
own*: it said exactly that before the fix as well, while five bytes were
written. `6l -l -a` is the only form of this probe whose answer is not
also consistent with a silent truncation.

`tagconst-probe.c` grew a second function, `tagcmp`, for exactly this:
*producing* a wide link-time constant and *comparing against* one are
two questions with two different answers on this machine, and only the
LINKER line distinguishes them.

## `mkvar` keyed on the OFFSET, so a type pun deleted the store

***THE WORST BUG IN THIS FILE, AND IT WAS LIVE IN ALL TEN BACKENDS.***

`[1-9]c/reg.c`'s `mkvar` keys an optimizer variable on
**(sym, name, offset)**. So `x+0(SP)` and `x+6(SP)` are two UNRELATED
variables. A C program that writes an object and then reads part of it
through a cast pointer — the ordinary type pun — produces exactly that
pair: the store has no readers, and `regopt`'s `excise()` removes it.

	int f(void){ u64 x = g(); return *((u16*)&x + 3); }
	  CALL g; MOVWLZX x+-2(SP),AX        -- g()'s result never stored

	u64 f(u64 x){ *((u16*)&x+3) = 0xbeef; return x; }
	  MOVW $48879,x+6(FP); MOVQ BP,AX    -- the write is lost

No diagnostic, in either direction.

### Why the parameter form is the amd64 one

`REGARG` is `D_BP`, so argument one arrives in a register and the caller
never writes the frame slot — the frame copy exists **only** because
`cc/pgen.c` spills it at entry. `6c -N` emits that spill; with `regopt`
on it was excised while the `x+6(FP)` read remained. So the function
read whatever was left on the stack.

### The fix

`varalias()` in `6c/reg.c`: on every `mkvar`, any other variable with
the same (sym, name) whose byte range **overlaps** this one marks both
in `addrs`. `addrs` is the existing "do not register-allocate, do not
excise stores" set, gated at `excise` and at the `LOAD(r) & ~addrs`
that starts painting, so marking both members of an aliasing pair is the
whole of it. Widths come from `ewidth[etype]`, with `-1`
(TXXX/TARRAY/TSTRUCT/TUNION) and `0` (TFUNC/TVOID) treated as
"overlaps everything".

**The disjoint case is the common one and is untouched** — a struct's
members and an array's elements sit at non-overlapping offsets, so they
remain separate variables. `agree.c` is **identical before and after**,
which is the evidence that ordinary code does not move.

**`D_ADDR` already marked `addrs`**, which is why keeping the address in
a pointer variable always worked: that spells the access with a `LEAQ`.
*The bug was never "the address was taken", it was "the address was
taken and FOLDED INTO the memory reference".*

### What it was doing to clisp

`mtypecode(obj)` is `(*((tint*)&(obj)+3))` — the type tag read straight
out of an object's top two bytes — and `mconsp`, `matomp` and every
`SstringCase` are built on it. `lisp.run` printed its banner and died
reading `namestring_asciz[bytelen-1]` with `bytelen` 0, because
`directory_namestring_parts` answered "not a cons" for a pathname slot
that provably held one: `var object directory = ...` wrote
`directory+-16(SP)` and `mconsp(directory)` read `directory+-10(SP)`.
Rebuilding `pathname.c` with the fix adds `MOVQ DI,directory+-16(SP)`,
the store that was being excised.

### Three reading errors on the way, each worth keeping

*(1)* **The generated code for that very function was read and
cleared.** `MOVWQZX directory+-10(SP),SI` was taken as proof that the
local "is in memory and written" — the READ was checked and nothing was
checked to have *written* it. Same shape as trusting a disassembly's
mnemonic over its bytes, two rounds after that lesson was written down.
*(2)* The instrument dump showed slot `[0]` carrying the cons bit and
`rectype` 5, so the data was repeatedly declared innocent and the search
kept moving upstream through `merge_pathnames` and the parser. The data
*was* innocent; the test on it was not.
*(3)* The first draft of the test was called `regargaddr-test.c`,
because the parameter case was found first. **Sections 1 and 2 show a
plain local losing its store with no parameter involved** — naming it
after the first example found would have hidden half of it, and it is
`punoffset-test.c` for that reason.

### The other nine backends are NOT fixed, and that is deliberate

All ten carry the same keying and the same `funny punning` guard, but
the signatures differ — `1c`'s `mkvar(Adr*, int)` has no `Reg*` and its
`Var` has no `name`; `8c`'s is `mkvar(Reg*, Adr*, int isro)` — so a
blind patch would be wrong, and `agree.c` only measures amd64. 6c's fix
is measured end to end; the rest need one deliberate edit each with the
ten-backend build as the check. **In 0.6's inventory with the
mechanism.** 8c matters most, since 386 cross-compiles today.

**This is upstream kencc's bug, not APExp's** — the keying is original.

## `LEAQ`: a wide constant became an address displacement

**The third member of the family, and the one that took longest to
see.** x86-64 has `MOV r64, imm64` and has **no** 64-bit form of a
`CMP` immediate or of an address displacement. Each time, kencc emitted
the wide value anyway and `6l` wrote the low half with `put4`:

	MOVQ $sym+off(SB)             -- `Node.xoffset' was `long'
	CMPQ r,$sym+off(SB)           -- `hardconst'/`oclass'
	LEAQ off(base)(index*scale)   -- this one

`6c/cgen.c:346` turns `(x << k) + C` into `genmuladd`, an
`LEAQ C(base)(index*2^k)`. Its test already refused a **small** `C`,
because `ADDQ` is better for one; it never refused a **wide** one. So

	((u64)3 << 48) + ((n<<1)+1)
	  LEAQ 844424930131969(NONE)(BP*2),AX

— correct arithmetic, `(3<<48)+1`, and not an instruction.

### What it was doing

clisp's `make_small_read_label(n)` is
`((oint)system_type << 48) + ((n<<1)+1)`, that shape exactly. The
displacement truncated to 1, so every `#n#` reader label came out as
oint 3 **with its type tag gone**. It printed as
`#<ADDRESS #x000000000003>` — `machine_type` is 0 — rather than
`#<READ-LABEL 1>`; `subst_circ` walked past it as `case_machine`,
substituting nothing and reporting success; and `defs1.lisp:378`'s
`#1#` reached `SET-DIFFERENCE`'s compiled body as a literal, where
`GETHASH` refused it.

### Fixed in both places, the same pairing as before

- `6c`: the `cgen.c:346` test also requires `immconst(r)` — the same
  fit test `hardconst` uses for the `CMPQ` member.
- `6l`: `asmandsz` holds the displacement in a `vlong` and **diags** if
  it does not fit, instead of `put4`-ing it. A legitimate displacement
  always fits, since Plan 9 lays text and data well inside 2^31, so
  every firing is a real miscompile.

**And making the linker loud FIRST is what named the sites.** The
diagnostic fired exactly twice, in `lookup_label` and `prod_ungerade`,
both clisp — and the host count of wide `LEAQ` displacements across
clisp's 31 TUs is **2 before, 0 after**, which is the same number from
the other end. *Nothing else in the tree built so far trips it.*
`agree.c` is identical, all ten backends build, mirror 31 TUs clean.

### THE PRINTER WAS THE DISCRIMINATOR AND IT WAS NOT READ FOR FOUR ROUNDS

`#<ADDRESS #x3>` matches `make_small_read_label(1)` arithmetically —
`(1<<1)+1` is 3 — so the object was identified from that coincidence
alone, and **four instruments were built on it**, hunting a
substitution failure that never existed: an `io.d` table-size print, a
`subst_circ` label-visit counter, a recursion counter, and a run of
host constant checks (`garcol_bit_t`, `vbit`, `wbit`, `oint_data_len`)
that were all clean because nothing was wrong with them.

One look at `pr_readlabel` (`io.d:8551`) says a read label prints
`#<READ-LABEL n>`, and `#<ADDRESS ...>` is `pr_machine` — a different
type, measuring 0 against `system_type`'s 3. *The first instinct was
right and the mechanism was not*, which is the harder version of this
tree's rule about a grep hit being a name rather than an
implementation: an object's VALUE matching a constructor's arithmetic
is not that object. **Ask what prints it.**

*The instruments were not wasted*, which is worth saying because the
rule otherwise reads as "do not instrument": the recursion counter is
what proved the walk ran 630 times and visited no label, and that pair
of facts — a working walk and zero labels — is what finally made the
identification untenable.

## Three bugs php's 514 files found, all three in the front end

`sys/lib/tests/hostkencc/php-mirror.sh --compile` compiles php's whole
build with the host-built `6c`. Its first run returned eight errors in
six files; three were this compiler's, and each is a case where the
machinery to do the right thing was already present and reached by
nothing.

**All three are LOUD**, which is why they are recorded as a set rather
than argued over one at a time: none of them can miscompile a program
silently. `agree.c`, the codegen control, is **identical before and
after all three**, and `hostkencc.sh --probe` still answers ten
`regpair-min` and eight `regpair-probe` with `kc` and `vc` failing at
`:242` — the recorded numbers to the digit — so nothing moved that was
not meant to.

### 1. A pointer could not be assigned to a `bool`

`Zend/zend_lazy_objects.c:117` is

	static bool zend_lazy_object_has_stale_info(const zend_object *obj)
	{
		return zend_hash_index_find_ptr(&EG(...), obj->handle);
	}

and answered `incompatible types: "UCHAR" and "IND VOID" for op
"RETURN"`. C99 6.5.16.1 lists "the left operand has `_Bool` type and
the right operand is a pointer" as a simple-assignment constraint of
its own, because 6.3.1.2 converts every SCALAR to bool by comparison
with 0.

***THE CONVERSION WAS ALREADY WRITTEN AND SAT BEHIND THE CHECK THAT
REFUSED THE OPERAND.*** `com.c` calls `boolnorm` — `!!x`, a comparison
and not a truncation, the function the perl `cBOOL` bug paid for — at
OAS, OASI, ORETURN and in `tcoma`'s argument case. **Every one of the
four runs `stcompat(..., tasign)` first**, and `tasign[TUCHAR]` is
`BNUMBER`, which excludes BIND; kencc has no TBOOL etype, so the
question never reached the `isbool` mark that the next four lines test.
One clause in `sub.c`'s `stcompat` lets a pointer through when the
target is bool, and all four sites then do what they already meant to.

*The CAST form worked all along* — `tcast[TUCHAR]` carries BIND — which
is why `(bool)p` is everywhere in this tree and nothing had noticed.
`p = b`, an integer assigned to a pointer, is still an error.

`sys/lib/tests/boolptr-test.c` has the four sites at three pointer
values, and **its sections 1 and 2 are the ones that matter**: the
plausible wrong fix lets the pointer through as a NUMBER, which keeps
the low byte, so a pointer whose low four bytes are zero converts to
`false`. `6c -S` shows `CMPQ AX,$0` at all four, and the test is 0
failures on gcc.

### 2. `bool visible;` declared nothing

`ext/reflection/php_reflection.c:3896` is a function whose whole body
is `bool visible;` and a `zend_parse_parameters` of `&visible`, and it
answered `name not declared: visible`. `bool vis;` compiles, which is
what makes the message read as being about the name.

`lex.c` swallows the GNU visibility attributes `hidden` and `visible`
— unprefixed, because the Linux kernel spells them that way — only
when the previous token is NOT a position where an identifier must be a
name. That predicate, `indeclname`, lists `LCHAR`, `LINT`, `LSTRUCT`,
`LUNION`, `LENUM`, `LTYPE` and the rest, and **did not list `LBOOL`**.
So after `bool` the declarator was eaten as an attribute.

The omission is of one member of a set the list already covered:
`LBOOL` is in the grammar's `complex:` rule beside `LSTRUCT`,
`LUNION`, `LENUM` and `LTYPE`, all four of which were listed.
`LCOMPLEX`, `LIMAGINARY` and the internal `LCOMPLEXF`/`LCOMPLEXD` that
`float _Complex` combines to are the rest of that set and were added
from the same reading rather than from a failure.

**The struct form is loud too**: `struct { bool visible; int x; }`
answers `unnamed structure element must be struct/union`, so no member
was ever silently dropped.

***AND A SECOND LIMIT OF THE SAME PREDICATE IS RECORDED AND NOT
FIXED.*** A `;` does not reset `lasttok`, so in

	visible int g;
	hidden  int h;

the second line is not swallowed — `lasttok` is still `LNAME` from `g`
— and answers `not a function`. Measured against the compiler from
before this change and identical, so it predates it. Nothing in the
tree uses the unprefixed spelling at file scope; widening the predicate
would mean swallowing a name in a position where one is legal, which is
the worse failure. In 0.6's inventory.

### 3. The attribute scanner counted parentheses inside string literals

`main/debug_gdb_scripts.c` is a generated file whose entire content is
one `__asm__()` holding 1680 `.ascii` directives — gdb's own python,
inlined into a `.debug_gdb_scripts` section — and it answered

	<eof> unexpected EOF in __attribute__

`lex.c` makes `__attribute__`, `__attribute`, `__declspec`,
`__extension__`, `__asm__` and `__asm` invisible to the grammar by
consuming from the opening `(` to the matching `)`, tracking depth. It
did that **without honouring quotes or escapes**, and the gdb text has
one more `(` than `)` in it, so the depth never came back to 0 and the
scanner ate the file. The same hazard is an `__attribute__((section(
"a)b")))` or a `'('` anywhere in an attribute argument. A string or
character literal is now skipped whole, backslash escapes included.

**The message named something the file did not contain**, for the
fourth time in these notes after the `lock.h` shadow, `cmd/mkfile:96`
and the `basename -d` round: all six constructs reported
`__attribute__`. It prints `s->name` now, so the same failure would
have said `__asm__`.

## The host harness lied about a child's exit status

Not a compiler bug, but it was indistinguishable from one for a round
and belongs beside them. One php file made the host `6c` **exit 1,
delete its own output file and print nothing at all** — no diagnostic
on either stream, from a compiler that had just written 46 buffers of
object code.

`strace -f` settled it in one run: the `cpp` child `exit_group(0)`,
the parent's `wait4` returned `WIFEXITED && WEXITSTATUS == 0`, and the
parent then exited 1. The only path that raises `nerrors` without
printing is `lex.c:349`,

	if(nerrors == 0 && mywait(&status) > 0 && status != 0)
		nerrors++;

and `compat-unix.c`'s `mywait` sets `status` from `w->msg[0]`. The
fault is in `go1.4/src/lib9/await.c`: `w = malloc(sizeof *w + 200)`
followed by `memset(w, 0, sizeof *w)`, which stops at the struct and
leaves the message buffer — part of the same allocation —
**uninitialised**. A child that exits 0 writes nothing to it, so
`msg[0]` was whatever `malloc` last left there, and the answer varied
by input. `memset(w, 0, sizeof *w + 200)` now. The file is
`+build !plan9`, so nothing on the VM reads it and the VM's `mywait`
is `cc/compat.c`'s.

*An instrument that reports a failure the subject does not have is the
one fault that cannot be found by reading the subject* — and this one
also explains why `exits()` losing a buffered `diagbuf` was the first
suspicion and the wrong one: go1.4's `libbio` registers an `atexit`
flush, so a diagnostic would have appeared.

## The link found two more in the same lexer block

php's objects all compiled, and `6l` then named four undefined
symbols. Three were a build-list question (`docs/notes/php.md`); the
fourth was this compiler, and reproducing it exposed a second fault
beside it that had been there far longer.

### `__asm__ __volatile__("")` called a function named `_volatile__`

`Zend/zend_gdb.c:57` is

	ZEND_API zend_never_inline void __jit_debug_register_code(void)
	{
		__asm__ __volatile__("");
	}

and the link answered

	__jit_debug_register_code: undefined: _volatile__ in ...

`lex.c` makes `__asm__` invisible by consuming from the opening `(` to
the matching `)`. **GNU's grammar is `asm [volatile] [inline] [goto] (
... )`**, and nothing here knew about the qualifiers: the scanner
looked for `(`, found `_`, and handed the identifier to the parser,
which called it. *A function nobody wrote, in an object file, found at
the link* — the compile said only `function not declared`, which in a
C89-tolerant compiler is a warning-shaped line in a sea of them.

The qualifiers are skipped now — `volatile`, `__volatile`,
`__volatile__`, `inline`, `__inline`, `__inline__`, `goto` — and an
identifier that is none of them is **diagnosed**, because the
construct admits nothing else there. **50 vendored files use the
spelling**, 15 of them php's and the rest spread over pcre2, m4,
libpng, perl, libressl, gnulib, diffutils, coreutils, zlib and zstd,
so this was not a php question.

### And swallowing an `__asm__` WITH AN OUTPUT OPERAND returned garbage

The two fixes above made `__asm__` invisible *correctly*. **What
nothing had asked is what "invisible" costs when the asm WRITES a C
object**, and the answer is a wrong value with no error.
`libwebp/src/utils/endian_inl_utils.h:65`:

```c
#elif defined(__i386__) || defined(__x86_64__)
  uint32_t swapped_bytes;
  __asm__ volatile("bswap %0" : "=r"(swapped_bytes) : "0"(x));
  return swapped_bytes;
```

Host `6c -S` on exactly that, before the fix:

```
	TEXT	bswap+0(SB),0,$16
	MOVL	swapped_bytes+-4(SP),AX
	RET	,
```

***A READ OF AN UNINITIALISED STACK SLOT, RETURNED AS THE ANSWER.***
The only sign was `used and not set: swapped_bytes` beside
`set and not used: x` — two lines that read like ordinary dead-code
noise in a build log, and *the second one actively misleads*, since
"the input is unused" is what you would expect to see if the asm had
been compiled and the variable consumed.

**It is reachable because APExp defines `__x86_64__` itself**
(`amd64/include/ape/_apetypes.h:59`). That is right for every
architecture question — pointer width, endianness, which SIMD exists —
and it is *also* how a vendored package picks its x86 inline asm, so
one define serves two purposes and only one of them is true here.
`__GNUC__` is defined by neither kencc nor APE, which is why packages
that guard asm on the COMPILER rather than the ARCHITECTURE were never
affected; php's 50 `__asm__` files are all in that group, measured.

**The fix is to be loud, and narrowly.** `cc/lex.c`'s skipping loop
now tracks, at depth 1, whether a constraint string beginning `=` or
`+` appears after the FIRST `:` — the output section — and `yyerror`s
if one does. *An asm with no outputs loses a FENCE, which is a missed
guarantee and is recorded rather than fixed; an asm with an output
loses the VALUE, which is a wrong answer.* So `__asm__
__volatile__("")`, `int f(void) __asm__("_f");`, `:: "r"(x)` and
`::: "memory"` are all untouched — none has a constraint in the output
section.

**The blast radius was measured before the change shipped, with
`hostkencc`**: php **581 TUs, 0 errors** — it takes no reachable
output-asm arm at all — and libwebp **7 of 125 files**, from four
sites (`BSwap32`, `BSwap64`, `GetCPUInfo`, `xgetbv`), 14 occurrences.
*Every one of the seven was a silent miscompile before.* `cpu.c`'s is
the worse pair: `GetCPUInfo` fills `cpu_info[4]` from CPUID, so
libwebp's runtime feature detection was reading uninitialised stack
and deciding from it.

`sys/lib/tests/asmout-probe.c` must FAIL to compile and
`asmok-probe.c` must compile; **neither is readable alone**, because a
compiler that refused every `__asm__` would pass the first and break
php. They are two files for the `cppelif`/`cppskip` reason — the first
is required to fail, so anything after the error in the same file
would be unreported rather than cleared.

***AND THE LIBWEBP FIX EXPOSED ITS OWN SECOND HALF, WHICH THE
COMPILER DID NOT CATCH.*** Guarding the two `GetCPUInfo` definitions
on `__GNUC__` left `cpu.c:97`'s `#if defined(__i386__) ||
defined(__x86_64__) || defined(WEBP_HAVE_MSC_CPUID)` — the caller's
guard — still true, so `x86CPUInfo` called a function that no longer
existed. kencc reports that as **`function not declared`, a WARNING**,
so all 125 files still "compiled" and only a grep for non-warning
lines found it. *Removing a definition is not removing its callers*,
and the undeclared-function invariant is the thing that would have
turned it into an implicit-`int` call at the link. Patched to match;
the chain then falls to upstream's own `VP8GetCPUInfo = NULL`, which
is the right answer for a target with no SIMD compiled in.

### And `__extension__` had been eating the next character

The `__asm__` fix needed a one-line test, and the test next to it did
not compile either:

	__extension__ int yy;

became **`nt yy;`** — `6c -S` emitted `GLOBL nt+0(SB)`. The no-argument
branch of the same block ended `unget(ac); goto l0;`, and that is
wrong in a way that reads as right: `unget` only sets `peekc`, while
`l0` is BELOW the `if(peekc != IGN)` test at the top of `yylex`, so
the next `GETC` reads straight past the character. It is `c = ac;
goto l1;` now — lex the character already in hand — which is the idiom
the `__func__` case twenty lines down was already using.

**Nothing in the tree had noticed**, and the reason is worth keeping:
`__extension__` is almost always followed by a token whose first
character is not load-bearing to the diagnosis, so the failure reads
as a syntax error in the code rather than as a lost character. *The
bug was found by writing a two-line test for a different bug*, which
is the cheapest way it could have been found and was not deliberate.

Both fixes are in the block the string-literal fix of the previous
round also touched, and the controls are the same three: `agree.c`
identical, `--probe` ten `regpair-min` and eight `regpair-probe` with
`kc` and `vc` at `:242`, clisp's 31 TUs clean.

## `sizeof` is 32 bits, and that breaks ARITHMETIC as well as arguments

This file and `CLAUDE.md` have carried "`sizeof` is 32-bit" for a long
time, always with the same consequence attached: *a call with no
prototype in scope corrupts the argument*. **There is a second
consequence and it is worse, because it needs no missing prototype and
produces no diagnostic at all.**

`cc/com.c:894` types the result of `sizeof` as `TULONG`, with the
reason written beside it: on Plan 9 `long` is 32 bits even on amd64,
so returning that width "matches the ABI width of every long/int
parameter without corrupting the call stack". **But C requires
`sizeof` to yield `size_t`, and APE's `size_t` here is 64 bits.** Any
expression that multiplies `sizeof` by something that can go negative
is therefore evaluated in 32 bits and then **zero-extended** to 64.

***THE MEASUREMENT, FROM THE COMPILER ITSELF.*** php's
`Zend/zend_objects_API.h:83` is ordinary, correct C:

	return sizeof(zval) *
		(ce->default_properties_count -
			((ce->ce_flags & ZEND_ACC_USE_GUARDS) ? 0 : 1));

`zend_object` ends in `zval properties_table[1]`, so a class with no
properties wants one zval LESS than the struct; `default_properties_count`
is an `int`, the subtraction is -1, and `sizeof(zval) * -1` is
2**64-16, which the caller's `sizeof(zend_object) + ...` wraps back to
40. `6c -J -S` on that expression:

	MOVL	4(CX),DI
	SUBL	AX,DI
	MOVL	DI,AX
	SALL	$4,AX
	MOVLQZX	AX,AX

-- a 32-bit subtract, a 32-bit multiply, and **`MOVLQZX`**, which
zero-extends. 4294967280 where gcc gives 2**64-16. Both numbers were
confirmed by running the same source under gcc (40) and reading
kencc's output (4294967336, page-rounded to 4294971392).

**That number killed every `exit()` in every php script**, because
`zend_throw_unwind_exit` constructs an object of a class with zero
properties and no guards. It is in `docs/notes/php.md` with how it was
found, and the local fix is to compute in `ptrdiff_t`, which makes
kencc emit `MOVLQSX` / `SUBQ` / `SALQ` and agree.

### Fixed in 0.8, and the reason not to was wrong

`sizetype()` in `cc/sub.c` is what `sizeof` and `_Alignof` yield: `TUVLONG` for `pcc`
(`-J`) where a pointer has 8 bytes, `TULONG` otherwise. `6c` without `-J` is as it
was: Plan 9's own libraries take a `long` for a size and print it with `%ld`.

It had been put off for `print("%d", sizeof x)`, which was said to hand a variadic
`%d` eight bytes and corrupt every argument after it. **On the 64-bit targets that
does not happen**: `Aarg2` in `6c/swt.c` gives every argument 8 bytes, and
`va_arg(ap, int)` reads the low half and steps by 8. Nobody had looked. On the 32-bit
targets `size_t` is an `unsigned long` and nothing changed. (Big-endian, power64 and
sparc64, `%d` would read the high half. Nothing is built for those.)

What did need care is `enum { N = sizeof(x) }`: an enumeration takes the widest type
of its constants, so that one would have become 64 bits wide and moved every struct
that has it. C makes such a constant an `int` when it fits, and `doenum` does now, for
any constant of 64 bits.

`sizeof-test.c` asks all of that; `sizeofneg-test.c` is the bug itself.

**The idiom recurs**, and the local fix does not cover it:
`zend_call_graph.c:72` is `sizeof(zend_send_arg_info) * ((int)opline->extended_value - 1)`
and `Optimizer/dfa_pass.c:556` and `zend_ssa.c:1610` have the same
shape with counts that are non-negative in practice. *Unmeasured, and
listed so the next one is recognised rather than re-derived.*

## Two more that Xaw's sources found, both COMPILE errors on correct C

`sys/lib/tests/condvoid-test.c` covers both. It has **0 failures on gcc and
on the new `6c`, and the old `6c` refuses all three of its shapes**. A
`6c -S` A/B over 600 libap files is byte-identical, 587 of them with code in
them, and the ten-backend `--probe` gives the recorded answer.

### `c ? (void *)a : (char *)b` came out `char *`

C99 6.5.15p6: one arm a pointer to void and the other a pointer to an object
type gives a pointer to VOID. Xaw's `XawStackAlloc` (`Private.h:35`) is
exactly that, and `TextAction.c:2001` assigns it to an `XawTextPosition *`:
`incompatible types: "IND LONG" and "IND CHAR" for op "AS"`.

**`com.c`'s OCOND asked `sametype()` first**, which calls `void *` and
`char *` the same and took the RIGHT arm's type. *So only the void-first
order failed*, which is why nothing had shown it. The rule now runs before
`sametype()`. It casts an arm only when its type differs, so code that
compiled before compiles to the same thing.

### A declared `visible` or `hidden` was swallowed in an expression

`lex.c` drops the unprefixed GNU visibility attributes unless `lasttok`
marks a declarator position (`indeclname`, which section 2 of the php round
above widened with `LBOOL`).

***But `lasttok` is set only for identifiers and keywords, never for
punctuation***, so the `'('`, `'='`, `','` ... entries in `indeclname` are
DEAD. After `return`, `if` or any operator, `lasttok` is the keyword or the
last name before it, and the swallow fired. Xaw's `Text.c` has
`Boolean visible;`, then `if ((visible = ...))` and `return (visible);`:
`syntax error, last name: visible`.

**The fix asks the symbol, not the token stream: `s->type != T` means the
name has a declaration in scope**, which no GNU attribute ever has.
- *Why that is sound*: a GNU attribute is never declared, and a declared name
  is never an attribute. Block scope is handled for free, because
  `revertdcl` restores `s->type` on block exit.
- *What it does NOT fix*: the recorded `visible int g;` at file scope after
  a function, where `visible` is undeclared and `lasttok` is a stale LNAME.
  That case is still `not a function`, as before.

## The integer promotions were UNSIGNED-preserving: Lua 5.5 could not compile `if x == "Monk"`

Found through NetHack 5.0, whose `nhlib.lua:47-49` is

    function monkfoodshop()
       if (u.role == "Monk") then return "health food shop"; end
       ...

and which APExp's own `lua` refused with `too many registers (limit is
255) in function at line 47 near ';'` -- a five-line function using one
register. The same error came from NetHack's bundled Lua and from
`lib/lua`, which is what said the bug was in neither copy but in the
compiler both went through.

**The mechanism, read out of `lcode.c`**: `codeeq` with a constant
operand (`OP_EQK`) calls `freeexps`, which reaches
`freereg(fs, -1)`, and `freereg` is

    if (reg >= luaY_nvarstack(fs)) fs->freereg--;

with `luaY_nvarstack` returning `lu_byte`. C99 6.3.1.1p2 promotes the
`unsigned char` to `int`, so `-1 >= 0` is false and nothing happens.
**`cc/sub.c`'s `tab[NTYPE][NTYPE]` is UNSIGNED-preserving** -- the
pre-ANSI rule, in which an unsigned narrow type promotes to `unsigned
int` -- so the comparison was done unsigned (`JCS`), `-1` passed,
`freereg` (itself a `lu_byte`) wrapped from 0 to 255, and the next
`luaK_checkstack` reported the limit.

**The fix is in `arith()`**, the one place every binary operator's
result type is chosen: compute `kp`, what `tab` says after promoting
each narrow operand to `int`, and use it

- whenever `f == 1` (arithmetic) and `tab` gave something narrower than
  `int`: `uchar + uchar` is `int`, not `unsigned int`;
- for comparisons and the op= forms (`f == 0`) only when `tab` answered
  UNSIGNED where C answers SIGNED and at least one operand is signed.
  When both operands are unsigned the narrow compare cannot differ from
  C's, so it is kept and costs nothing.

Wider types are untouched: `kp == k` whenever neither operand is
narrower than `int`, so `int` against `unsigned int` stays unsigned as
C requires (section 4 of the test).

**Measured, not argued** -- a host `6c` A/B (`hostkencc`) over the 35
Lua sources, `agree.c` and the test: 13 Lua files change, and every
change was read. They are of four kinds: unsigned jumps become signed
(`JCS`/`JHI`/`JCC`/`JLS` -> `JLT`/`JGT`/`JGE`/`JLE`); `MOVLQZX` becomes
`MOVLQSX` on an `int` index; immediates spelled `$4294967288` become
`$-8` (the same bits); and one fold, `luaT_typenames_[t+1]`, moves the
`+1` into the displacement now that the index is signed. Two looked
worth checking and both are right: `lparser.c`'s `check_conflict`
compares `short idx` with `lu_byte ridx` and now sign-extends `idx`
(it was a 16-bit unsigned compare), and `luaO_applyparam`'s `p >> 4`
on a `lu_byte` became `SARL` on a zero-extended value, which gives the
same answer. **`agree.c` is byte-identical.**

**And over php, 358 of 581 translation units change** (the
`php-mirror.sh --undefined` assembly, old `6c` against new). Every
kind of change was counted: signed/unsigned jump pairs (10637
`JHI`->`JGT` alone), `SHRL`->`SARL` (1100, all checked shapes on a
zero-extended narrow value, so the same answer), `DIVL`->`IDIVL` and
`MULL`->`IMULL` with an `int` operand, `MOVLQZX`->`MOVLQSX`, and
register renames. ***One sample was an OLD BUG FIXED***:
`zend_eval_const_expr` computed `2 - x` UNSIGNED and zero-extended it
into an address, so a negative index would have pointed 4GB away;
now it subtracts. *That is the size of what this rule has been doing
to every port in the tree*, silently, wherever a narrow unsigned met
a signed `int`. The ten-backend `--probe` gives the recorded answer
(ten `regpair-min`, eight `regpair-probe`, kc and vc at `:242`).

`sys/lib/tests/promote-test.c` is the test: section 2 transcribes
`freereg`, and section 4 is controls that pass on both compilers, so a
fix that made everything signed is caught. 0 failures on gcc.

**Every object compiled before this is suspect in the same way**, which
is why it wants `mk distclean`: nothing records which code compared an
`int` against an unsigned narrow type. And it is a SEMANTIC change for
code that relied on the old rule -- Plan 9 code that wrote
`if(c >= x)` with an `int c < 0` and a `uchar x` and meant the unsigned
answer. ANSI has said otherwise since 1989, and gcc and every C library
this tree vendors assume ANSI.

### Variable-length arrays had no storage, and `alloca` is stack now

`char a[n]` compiled without a word. The type was made and a hidden variable
for its size declared; nothing set the variable and nothing made the space, so
`a[0]` was whatever auto lay next. `cc/vla_test.c` faulted, and had never been
run here: these notes said "VLA: was already present". `alloca()` was libap's,
from the heap -- correct, except for a program that MEASURES its stack with it.
chicken does (`C_alloca(0)` against a limit decides when to collect its
nursery), so its stack grew until it ran off the end, first as a crash at 8 MB
and then as a fault with no visible cause.

Both are the same thing now. In the front end a VLA is a pointer that
`allocanode()` sets (`cc/dcl.c`: `vlacopy`, `vlaauto`, `vlainit`), its name is
`*pointer` (`cc.y`), its size is computed once where it is declared, and loops
save SP and restore it at `continue`, `break` and the end (`pgen.c`). A call of
`alloca` that was declared `extern` becomes the same node, `OALLOCA`.
**6c only**: a backend with no `gdynstk` calls libap's `alloca`, so on the
other nine a VLA has storage, but from the heap.

`6c/6c_vla.c` moves SP, and everything in kencc is addressed from SP. So in a
function that uses it R13 is SP as it was at entry, a pass at the end rewrites
autos and parameters to be relative to R13, and because no register survives a
call R13 is kept in a slot above the arguments and temporaries, which each
allocation copies to its new place. The comment there has the layout. Three
things to know:

- the block must end below the OLD temporaries, so what is added to the size
  depends on the frame, which is known only at the end. The first version did
  not add it and the block's top bytes were the next turn's saved registers:
  `loops` and `frame` in the test, everything else passed;
- the front end's numbering of instructions (branches) is remade in the pass;
- ordinary functions do not change: the ten-backend `--probe` is as recorded.

`sys/lib/tests/vla-test.c`, 12 cases, the same on gcc; also with `pcc -N`.
Not there: `goto` out of a block does not give the space back before the
function returns, and a VLA cannot be initialised (nor can it in C99).

### Inline expansion and `alloca`

Two branches met on 24 December: inline expansion (`inl.c`) and stack `alloca`.
Each had its own `copytree`, one static and one in `cc.h`, and `6c` refused
`inl.c`; git had seen nothing to merge. The one in `inl.c` copies types too and
is `copyall` now.

A function that uses `alloca` or has a VLA is not expanded (`dynamic()`). Its
space goes when it returns, and expanded in a loop it never does; and the size
of a VLA is a variable that the type points to, where `relocate()` does not
look. `inline-test`, 22 to 24.

**A discarded result lost its side effects.** `counter();` with
`return ++c;` inlined became `USED(++c)`, and `USED` evaluates nothing. It is
an expression statement now, if `side()` finds effects. Cases 18 and 25.

And of the instrument: `hostkencc.sh --probe` does not refresh `out/bin`. The
`*-mirror.sh` scripts use that, so run `hostkencc.sh 6c` before them.

### Three more, found by QuickTS (`inline-test` 26-29)

All in `cc/inl.c`, all silent, all from names and places of variables (a fourth,
loud, came from cpfe's C: `markinl` refused a function that returns a pointer to
an array or to a function, cases 30 and 31):

- **An argument was taken for a local of the function.** `replaydcl()` moves
  the nodes of a local to its new place and knows them by name and offset. In
  `find(&pr)` the caller's `pr` can have both in common with a `pr` of `find`,
  so `*pp = x` was stored elsewhere. The arguments join the body after that step.
- **A local with a parameter's name**, in an inner block, was renamed with the
  parameter and read its value. `rename()` takes only `CPARAM` nodes.
- **Expanded variables lay on the caller's.** `iexpand()` runs when the
  caller's blocks are closed, so `autoffset` was past the outermost block only,
  and a call in a loop body wrote over that body's variables. It starts at
  `stkoff`, and a call inside an expansion starts below all of that expansion.

**And a fifth, found by re2c** (case 32): an effect in a comma expression, as the
argument of an expanded call, was done twice. `complex()` begins by moving the
left side of every comma in front of the statement (`commas()` in `cc/com.c`),
from a call's arguments too; an expanded call has its own copy of them. EDG
writes `*--it` in that way, so re2c walked past its first rule and read a null
pointer, on every input. `re2c --version` worked all the time: **run a program
on real input before calling it good.** What found it in minutes: a driver for
the one function, and one build per inline function with only that one expanded.

One symptom to know: a `bison` built by the old compiler loops for ever in
`resolve_sr_conflict` on objc's `yacc.ym`.

**What was built with inline expansion before this has to be built again**;
`mk` does not know that the compiler changed, so `mk distclean` first.

## A limit on inline expansion, and a quadratic in `peep.c`

`cc/inl.c` expanded every `static inline` function, and in that the ones it
calls. In C from EDG, which is made of them, that multiplies: re2c's
`pass2_generate`, 4 MB of C, took 29 s and made 24 MB of object. Now a function
of more than 40 tree nodes is called, and a caller grows by at most 2000 nodes
(8000 for functions of up to 15): 0.5 s, 1.5 MB. Without any expansion it is
1.2 MB. `pcc -W0,-_` lifts the limit, and `inline-test` is to be run with and
without it.

`6c/peep.c`'s `copyprop()` cleared `active` in every instruction of the function
for every register move. It marks with a new number instead: 36 s to 1.4 s for
re2c's `main`, with the same bytes out for it and for all 75 files of cpfe. The
other backends still clear.

**And two in `6l`**, both of them linear searches that only C++ makes long:
`patch()` looked for a branch's target from the start of the program (a table by
pc now), and `zaddr()` looked for a variable among all of the function's (the
symbol remembers it). The output is the same to the byte for `6c`, `tclsh`, re2c
and a C++ test. The other linkers still have both.

**`NHASH` stays 10007.** The data of a program lies in the order of the chains,
so 100003 gave a big program another layout; `cpfe` then overran into the flag that
stops its output (`docs/notes/edg.md`, "No output, no message, status 0").

## `'\e'`

gcc and clang have `\e` for ESC. `cc/lex.c` read an escape it does not know as
the letter itself, with no diagnostic, so php cut its stack traces with an `e`
where the ESC belonged. It is 27 now; `escape-test.c`.

## Floating constants were folded as if they were integers

`(x + 0x1p52) - 0x1p52`, by which C programs round a number, compiled to `x`:
`ccom()` (`cc/com.c`) joined the two constants, as it may for integers. `(x + 0.1)
+ 0.2` was `x + 0.3` in the same way. `0*x` was 0, where C wants -0 for a negative
`x` and NaN for an infinity, so libap's `round(-0.1)` was 0; and `x + 0.0` was `x`,
which is wrong for -0. Division had been put right earlier for `asin(2)`, with a
comment that says why, and its neighbours were not looked at. For floating types only
`x*1`, `x - 0.0` and `x + -0.0` are taken away now. `fpfold-test.c`; no diagnostic
said any of it.

## `__thread` is an error

`cc/lex.c` dropped `__thread` and `_Thread_local` without a word. A variable meant to
be one per thread was one for all, and a `configure` that asked was told yes; perl's
`config.h` said so too. Both words now give `no thread-local storage`, as gcc does for
a target that has none. `-D__thread=` is the way to say that one variable for all is
meant. In the default build only libedg says it, for the list of destructors of
`thread_local` objects, which stays empty because C++ `thread_local` ends in the same
error. Tcl, chicken, php and perl have the word in arms that are not taken here.
`tls-test.sh`; it fails three times on gcc, which has the storage.

## GNU's builtins and `_Atomic`: `cc/builtin.c`

The lexer replaced every `__builtin_x(...)` by the constant 0 and dropped `_Atomic`. So
`if(__builtin_expect(p != 0, 1))` was never taken, `__builtin_clz(x)` was 0, and `x++` on an
atomic object was three instructions. Packages were saved by asking for `__GNUC__` first.
`<stdatomic.h>` had a second fault: whatever was not a `long long` went to a function for
`int`, so an atomic byte was written with its three neighbours, and a pointer on amd64 by
half. quickts does JavaScript's `Atomics` that way.

**Where it is.** The grammar leaves the call of an undeclared `__builtin_x` alone and
`tcomo()` hands it to `builtin()`, which puts a constant, an expression or a call of a
function in `lib/ap/builtin` in its place. All ten compilers have it, since only `cc/`
changed. Arguments have been through `tcom()` by then and stand behind an `ODOTDOT`, which
is how one says "not twice".

- Constants of constant arguments: `clz`, `ctz`, `popcount`, `parity`, `ffs`, `bswap`,
  `constant_p`, `choose_expr`, `types_compatible_p`, `offsetof`.
- `{add,sub,mul}_overflow`, with `_p` and the `s`/`u`/`l`/`ll` forms: any mix of types, as gcc.
- `expect` is its first argument, of its own type (gcc's is a `long`, which here has 32 bits).
- `unreachable` and `trap` are `abort()`.
- `isnan`, `isinf`, `isfinite`, `signbit`, `inf`, `nan`: calls, so not for an initialiser.
- `__builtin_memcpy` and other functions of the library, without the header.
- `__atomic_*`, `__sync_*`, and clang's `__c11_atomic_*`, which `<stdatomic.h>` is made of.
- **Anything else is an error**, where it was 0.

**`_Atomic`** is a bit in `garb`, as `const` is. `x = v`, `x op= v` and `++` become one call
(`atomas()`), and so does reading `x` (`atomreads()`): `volatile` means little to `6c`, which
keeps an external in a register over a loop, and a 32-bit machine reads 64 bits in halves. Everything
is made of compare and swap: `CMPXCHG` on amd64 and 386 (`arch/*/atomcas.s`), one lock on
the others. `op=` on an atomic `double` and an atomic struct are errors.

gcc does not scale `atomic_fetch_add()` on a pointer. C11 and clang do, and so does this.

**`(__typeof__(x))~y` did not parse**: the grammar also had `typeof(x)` as an expression,
which it never is. Those two rules are gone, and the six reduce/reduce conflicts with them.

**386's `sizeof-test` failed once**: the rule that an enum constant which fits an `int` is
an `int` asked for a 64-bit type, and `sizeof` has 32 bits there.

`builtin-test.c`, `atomic-test.c`: 0 failures with gcc, and on 9front for amd64 and 386.
kc and vc compile the calls no better than any other 64-bit argument (`docs/releases/0.6.md`).

## GNU's `asm` statement: `cc/gasm.c` and `cc/x86enc.c`

On amd64 and 386 (0.8). The older sections above are how it was skipped, then refused.

kencc keeps nothing in a register over a call, so **an `asm` is a call**, of a static function
`_asmN` that is written after the function that uses it: operands into the registers of
their constraints, the template, registers into the outputs. An output is passed by address
and an input by value. The clobber list only says which registers not to pick, and equal
bodies are one. It never meets `regopt`, which would not know what the instructions do.

The template goes to an assembler in the compiler, not through `ape/cmd/as`, as first
planned: that would have made two object files of one source. **It writes `BYTE`s, not Plan
9's instructions.** `6l` knows no `bswap`, `roundsd` or `tzcnt`, renames others (`PSRLDQ` is
`PSRLO`), and takes `CMP` in the other order. Only jumps and calls are the linker's. And bytes
can be compared: `asm-xcheck.sh` puts 1931 instructions for amd64 and 1046 for 386 through it and
GNU `as`, and `objdump` must read the same in both.

- Constraints: `r q Q R l a b c d S D A g m o V p x t u`, constants with their ranges, `0`-`9`,
  `[name]`, `{reg}`, `=@cc`, and `= + & %`. Of several alternatives: constant, register, memory.
- `register long n asm("r10")` counts, for the operands of an `asm` only. The parser turns it into
  gcc's own `{r10}`.
- Plain `asm` is a keyword where a statement can start or a declarator can end, and a name
  elsewhere; `lex.c` follows `;`, braces and the first token of the statement for that.
- Errors: what the assembler does not know (AVX, MMX, `.intel_syntax`, sections), a symbol
  as an operand, a bit-field as an output, `asm goto`. An `asm` that looks at its caller's stack
  or return address compiles and is wrong.
- An `asm` outside a function is skipped without a word, as before (php has one, for gdb).
- An `asm` with no output was skipped before: it runs now, so one that cannot be assembled is
  a new error on these two.

`long` has 32 bits on amd64: `register long x asm("r8")` with `movq %0` is "registers of different
sizes". It wants `long long` or `intptr_t`.

## arm64 (`7c`, `7l`): the first programs that ran

Everything here was wrong in 9front's too, unless it says otherwise.

- **`peep.c` made `MOVWU R,R` a `MOVW`** when the value was "extended already", in the
  hope that the copy would go away. When it stayed it extended the SIGN: `7l` encodes
  `MOVW R,R` as `SXTW`. It is `MOV` now. And `OLMUL` was `UMULL`, whose result is all
  64 bits, which `isu32op()` said were 32; it is `MULW`. `u32wide-test`.
- `ONEG` of a float is `FNEG` (`AFNEGS`, `AFNEGD`); a constant that is copied in a
  register is compared with its sign (`fpnegzero`), so -0.0 and 0.0 are two.
- A function that returns `_Complex` has the hidden pointer as its first argument, and
  the other arguments did not move over: `swt.c` asks `typecmplx[]`. The same line of `9c`.
- **`7c_vla.c`** is `6c_vla.c` for a machine where autos are addressed off SP: R15 keeps
  the SP the function began with, every `BL` is followed by a load that gets it back,
  and `dynstkfix()` makes all autos and parameters relative to it. The slot it is loaded
  from is above the frame's padding (7l rounds to 16): temporaries begin below that, and
  the first version shared 8 bytes with one of them. `ls -l` found it, `vla-test` 14 asks.
- `-C`: the flag of a `GLOBL` is `DUPOK`, not `NREG|DUPOK` (also in 5c, kc, vc, qc).
- `7l`: `MOV $n(R), R3` took SP for every R; a misaligned offset has the unscaled form
  below 256 and a register above; a `TBZ` over 32 KB goes through a `B` behind it (the
  code was there, as a comment from `5l`); a store to a text symbol gets its address
  from the pool.
- `7l`: a load or store beyond 16 MB from SB. Cases 30 and 31 of `asmout.c` write an `ADD`
  with 24 bits of the offset and compared `offset / size` with 2^24, so a `MOV` was believed
  up to 128 MB and lost the rest. `v >= 1<<24` goes to the literal pool now, as it always
  did for a byte (`bigdata-test`).

## Bit-fields as the ABI has them (0.8)

kencc had one unit for all bit-fields, `tfield`, 32 bits. From that came four differences:
`long long a : 40` was refused, `char a : 1` made a struct of 4 bytes, an unnamed field before
an ordinary member took no room (the grammar only counted bits between two fields), and C++
disagreed with C, because `cpfe` has gcc's rule and folds the sizes. All with `-J` only.

- **Layout** (`bitplace()`, `dcl.c`): a field takes the next free bits, unless it would touch
  more units of its declared type than one has room for. The type of the field stays what was
  declared. Unnamed ones hang on the member before them (`Type.pad`): they are no members, and
  nothing that walks over the members sees them. On a big-endian machine the first field has
  the high bits; before, the next member could lie on top of it.
- **Code** (`bitas()`, `bitreads()`, `builtin.c`): the front end makes shifts and masks, so
  no backend sees an `OBIT`. Their `bitload()` knows 32 bits, computes `x.f *= 2.5` in
  integers, and gives `x.f = -1` the value 7. The store and its value are an `OCOMMA` of
  class `BITVALUE`; where nobody wants the value it is dropped (`complexvoid()`). A right side
  with side effects is evaluated before the container is read.
- **Promotion** (`bitprom()`): a field of fewer than 32 bits is an `int` in an expression, also
  an unsigned one. A wider one has its declared type, as in C++ and clang; gcc's C gives
  it a type of its own width.
- **Static initialisers** (`bitinit()`): bytes are gathered for the outermost struct and written
  once. Designators in any order; `named bitfield static initializers not supported` is gone.
  Big-endian: the bytes were at the wrong end, also without `-J`.
- **An enum without a negative value** makes an unsigned field (`Type.posenum`), as with gcc;
  variables of it stay `int`. QuickTS had needed `uint8_t` for this.

**Found on the way: `long long` with `unsigned int` was `unsigned long long`** (`tab`, `sub.c`):
`-7LL % 3U` was 0 and `-7LL < 3U` false. It is `long long` now, with `-J` (`promote-test` 5).

Checked: `bitlayout-xcheck.py`, 1500 random structs a run, sizes and alignments the same in gcc,
kencc and `cpfe` for 32 bits, and gcc and kencc for 64; `bitrand-gen.py`, 100 programs of 25
functions with clang's answers on amd64 and 386, no difference. Without `-J` the ten compilers
write the same code as before for the tests here, but for the order of the data.

## Structures that are not a multiple of 4 bytes

With `-J` a `struct { short a; char b[4]; }` has 6 bytes; under the 9front rule
every structure was a multiple of 8. `sugen()` copies longs, and only `6c`, `8c`,
`1c` and `2c` were ready for a rest. `5c`, `9c`, `kc`, `qc` and `vc` divided the
size by 4 and did not copy the rest. `7c` copied it, byte by byte, and then set the
offset back by the size *without* the rest, so the longs came from and went to
offset 2: the first bytes stayed what they were. `bitrand-test` found it, on
RISC-V, whose compiler began as a copy of `7c`. `structcopy-test` asks for every
size from 1 to 80.

## The compiler's own variables and `alloca`

A function that calls `alloca()` or has a VLA keeps the frame it began with in a
variable. `tmpauto()` in `dcl.c` could give a temporary of the compiler the same
place on the stack, and GNU make then ran with an environment of nil. `vla-test`,
section 15.

## Signed division by a constant power of 2 (`7c`, `5c`)

The mask was `nodconst((1<<t)-1)`, an int. `7c` takes that path for `long long` too, so from
2^32 on `x / c` and `x % c` were wrong on arm64; `x / INT_MIN` on arm as well. From 2^31 on
they divide now. `divpow-test` has all powers.

## `-k`: `bool`, `true` and `false` are names

They are keywords here (C23), and 9front's own source has variables of these names.
`-Dbool=_bool` is no way out, since some of the sources define the macros themselves.
Only `riscv64/mkfile` passes the flag, for 9front's source.

## `ar` left a file out and kept its names

A file with a function that the archive already has is left out (0.5's fix for `ar` stopping at
the first one). The names read before the duplicate stayed in `__.SYMDEF`, with the offset of
the *next* member: the linker loaded that one twice and said "redefinition" for all of it. Seen
in LibreSSL on riscv64, whose `crypto_init.c` has its own `crypto_cpu_caps_init`; `zip` and
`php` did not link. `leaveout()` forgets the names, and the message says which file it was.
**A file left out is still exit status 0**: look for `is left out` in the log of a new library.
`ardup-test.rc`.
