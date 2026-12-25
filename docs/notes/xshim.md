# xshim: merging Tk's Xlib-over-draw layer into one library

## Where things stand

- `sys/src/ape/lib/xshim` is a thin first milestone: one rio window, 34
  functions, GCs, rectangles and lines, and key, button, motion and expose
  events decoded from libdraw's `eread`.  Public header: `sys/include/ape/xshim.h`
  (types in `xshim_types.h`); `X11/Xlib.h` and `X11/X.h` are aliases for them.
- Tk's Plan 9 port already has a fuller version of the same idea:
  `sys/src/external/tk/xlib` (xcolors, xdraw, xgc, ximage, xutil) and
  `sys/src/external/tk/plan9` define 161 X functions.  Its window model is a
  software window tree drawn into one rio window: each `P9Window` has an XID,
  a parent, a rectangle and a stacking position, and drawing goes through
  `dstimage`.  That is the same single-window principle as xshim, with
  children, pixmaps, colormaps, regions and input-method stubs added.

## Overlap (measured, not estimated)

Defined by both (16): XClearWindow, XCreateGC, XCreateSimpleWindow,
XDestroyWindow, XDrawLine, XDrawRectangle, XFillRectangle, XFillRectangles,
XFlush, XMapWindow, XNextEvent, XSelectInput, XSetBackground,
XSetForeground, XSetLineAttributes, XSync, XUnmapWindow.

Defined only by xshim (10): XBlackPixel, XCloseDisplay, XDefaultRootWindow,
XDefaultScreen, XDisplayHeight, XDisplayWidth, XFreeGC, XOpenDisplay,
XPending, XWhitePixel.  Tk does not define these because it opens rio through
`initdraw` directly in `tkPlan9DrawImpl.c`.

Defined only by Tk (144): the rest of the Xlib surface Tk uses, including
XCreateWindow, XReparentWindow, XRaiseWindow, XMoveResizeWindow,
XCreatePixmap, XCopyArea, XPutImage, XAllocColor, XSetInputFocus and the
region and input-method functions.

## Phase 1 finding: the move is not self-contained

Attempted, then stopped before changing any file.  All 13 Tk X-layer files
(`xlib/*.c` and the X-API files of `plan9/`) include Tk-internal headers
(`tk.h`, `tkInt.h`, `tkPlan9Int.h`, `tkPort.h`, Tcl headers), and they call
Tk-internal symbols: `TkRegion`, `TkCreateRegion`, `TkSetRegion`,
`TkDestroyRegion`, `TkpClipMask`, `TkpGetPixel`, `TkpCopyRegion`,
`Tk_GetPixmap`, `Tk_FreePixmap`, `Tk_Uid`, `ckalloc`, `ckfree`.  Moving the
files as they are would make `libxshim` depend on Tk's headers and on Tcl's
allocator, which defeats a thin general library.

Also, `plan9/tkPlan9Init.c`, `tkPlan9Draw.c` and `tkPlan9Wm.c` mix X-API
functions with Tk glue (`Tkp*` hooks, window manager policy), so they cannot
be split into "X" and "Tk" by file.

Revised phase 1, to be approved before any code moves:

1. Give the library its own allocator and region type (`xs_alloc`, `xs_free`,
   and a bounding-box region as in `tkPlan9Stubs.c`).  Replace `ckalloc`,
   `ckfree` and `Tk*Region` in the X-layer files with these.  This is a
   source change, so it is gated by the suite.
2. Replace each Tk hook (`TkpClipMask`, `TkpGetPixel`, `Tk_GetPixmap`,
   `Tk_FreePixmap`, `Tk_Uid`) with a callback the library exposes, which Tk
   registers at startup.  The library then never names a Tk symbol.
3. Only after 1 and 2 build with no Tk include, move the files.  Tk keeps the
   glue (`Tkp*` policy, window manager) in `plan9/`, and calls into the library.

Each of these steps is a behaviour-neutral edit, so it has to pass the same
suite gate as a move would.

## Step 1 inventory (measured, nothing moved yet)

Tk-referencing lines per file: `xlib/xgc.c` 33 of 830, `xlib/xcolors.c` 5 of 599,
`xlib/ximage.c` 4 of 74, `xlib/xutil.c` 4 of 113, `xlib/xdraw.c` 1 of 88,
`plan9/tkPlan9Init.c` 78 of 1515, `plan9/tkPlan9Draw.c` 38 of 1037,
`plan9/tkPlan9Event.c` 40 of 575, `plan9/tkPlan9Font.c` 107 of 693,
`plan9/tkPlan9Color.c` 30 of 182, `plan9/tkPlan9Wm.c` 676 of 4031,
`plan9/tkPlan9Stubs.c` 153 of 943, `plan9/tkPlan9DrawImpl.c` 5 of 801.

Classification:

- **Tk glue, stays in the Tk tree:** `plan9/tkPlan9Wm.c`, `plan9/tkPlan9Font.c`,
  `plan9/tkPlan9Stubs.c`, and the `Tk_*`/`Tcl_*` parts of `tkPlan9Init.c`,
  `tkPlan9Event.c`, `tkPlan9Color.c`.  They use `Tk_Window`, `TkWindow`,
  `Tcl_Obj` and Tk's window-manager policy, so they cannot move.
- **X API that must move, and needs a decision first:**
  - *GC.*  Tk's `struct _XGC` carries a clip mask, dash state and fill and
    stipple settings.  xshim's GC is two images.  Decision: the library owns
    the richer structure.
  - *Clip mask.*  `TkpClipMask` (15 uses) becomes a library type.
  - *Regions.*  `TkRegion`, `TkCreateRegion`, `TkSetRegion`,
    `TkDestroyRegion`, `TkUnionRectWithRegion`, `TkCopyRegion`.  The Tk stub
    already uses a bounding-box `struct _XRegion`, so the library takes that
    and drops the `Tk` names.
  - *Pixmaps.*  `Tk_GetPixmap`/`Tk_FreePixmap` (ximage.c) become library
    pixmaps, which are draw images.  `TkPutImage` is Tk's and needs a library
    equivalent.
  - *Atoms.*  `Tk_Uid` (xutil.c) becomes a library atom table; no Tk uid.
  - *Allocator and errors.*  `ckalloc`/`ckfree` become `malloc`/`free`;
    `Tcl_Panic` becomes an error callback the library exposes.
  - *Colours.*  `TkpGetPixel` (xcolors.c) is a Tk policy hook: the library
    gets the pixel from its own colour code, and Tk does not need the hook.
- **Hooks Tk registers:** none of the above should need a Tk-side hook once
  the library owns its types.  If a Tk policy must run (for example, clipboard
  or the rio label), it is a callback set at `XOpenDisplay`, not a symbol.

## Decisions needed before step 1 can be coded

1. GC: adopt Tk's `struct _XGC` (clip, dash, stipple fields) as the library's
   public GC, or keep xshim's two-image GC and map Tk's fields onto it?
   Recommendation: adopt Tk's fields, since Tk's 33 uses of the GC depend on
   them.
2. Atoms: a library-side table of interned strings, returned as `Atom`
   integers, or direct use of the strings?  Recommendation: integers, to match
   the X API Tk already calls.
3. Error and policy callbacks: one `xs_error` hook set at `XOpenDisplay`, or a
   set of named hooks?  Recommendation: one error hook, and no policy hooks.

## Plan

Every phase has the same gate: Tk builds with `mk install` on 9front, and
the Tk suite (`sys/lib/tests/tk-runall.tcl`) reports the same per-file
failures as before the phase.  Baseline: `tmp/tk-runall-baseline.out` on `main` (matches `CLAUDE.md`):
`Total 10027 Passed 8926 Skipped 924 Failed 177`, 97 files.  The 177 failing
test names are in `docs/notes/tk-baseline-failing.txt`.  A phase that
moves any failing test name is a regression even if the total is unchanged.

1. **Move, do not change.**  Copy Tk's `xlib/*.c` and the X-API files of
   `plan9/` into `sys/src/ape/lib/xshim`.  Keep their names and behaviour.
   Tk links `libxshim.a` instead of its own objects.  Tk keeps its own
   `xlib/X11` headers for its compiles, so no header changes in this phase.
2. **Retire the thin duplicates.**  For the 16 overlapping names, keep Tk's
   version and delete xshim's.  Keep xshim's event decoding only if Tk's
   event path does not already cover it; otherwise delete it too.
3. **One public header.**  Grow `xshim.h` to declare what Tk's layer
   implements (the 161 functions and their types), and point Tk's compiles
   at it.  Remove `xlib/X11` from Tk's include path once the types agree.
   The two copies define some of the same structs, so this step is where
   any mismatch shows up.
4. **Unify the display.**  Tk's display state and xshim's `xs_dpy` become
   one structure, owned by the library, with the 10 xshim-only functions
   added to Tk's side.
5. **Clean up.**  Delete code the suite no longer reaches; decide whether
   the Plan 9 `XNextEvent` and Tk's event loop should share one queue.

## Risks

- Tk's `xlib/X11` and `sys/include/ape/xshim.h` define overlapping structs
  (`XSetWindowAttributes`, `XImage`, `Visual`, `Region`).  Two definitions
  that disagree compile in separate translation units and fail at run time;
  a host `gcc -M` scan does not catch that.  Phase 3 needs a layout check
  (`sizeof` and `offsetof` against a reference compiled from both headers).
- The gate needs 9front.  The host can check headers and link shape but
  cannot run Tk.

## Gate record

- **Step 1a, XInternAtom moved into libxshim** (`tmp/tk-runall-xshim1.out` on
  `main`, run 03:55): Total 10027, Passed 8926, Skipped 924, Failed 177.  The
  177 failing names are identical to `docs/notes/tk-baseline-failing.txt`: no
  new failures, no fixes.  The request-counter deviation did not move any test.

## Step 1b (regions), applied, awaiting the 9front gate

- Moved into `libxshim` (`xs_region.c`): the region struct and the X region
  API from `plan9/tkPlan9Stubs.c`, and the three region stubs that were in
  effect from `plan9/tkPlan9Draw.c` (`XPointInRegion`, `XUnionRegion`,
  `XPolygonRegion`).  Those three are still stubs; moving them unchanged keeps
  behaviour, and implementing them is a separate gated step.
- New library function `XCopyRegion`, which Tk's `TkpCopyRegion` now calls in
  place of a struct copy, so Tk no longer reads region fields.
- Removed from Tk: the moved definitions in `tkPlan9Stubs.c` and
  `tkPlan9Draw.c`, and the dead duplicates in `xlib/xgc.c`.  `TkpBuildRegionFromAlphaData`
  stays in Tk; it only calls `XUnionRectWithRegion`.
- `ckalloc`/`ckfree` in the region code become `malloc`/`free`.  The one
  behaviour difference: `XCreateRegion` returns NULL on allocation failure,
  where `ckalloc` panicked.
- Checks: `xs_region.c` compiles with APE headers only (no libdraw); the three
  edited Tk files pass a `gcc -fsyntax-only` with the Tk include order.
- **Step 1b, regions moved into libxshim** (`tmp/tk-runall-xshim2.out` on
  `main`, run 04:09): Total 10027, Passed 8926, Skipped 924, Failed 177.  The
  177 failing names are identical to the baseline and to the step 1a run.  No
  test touches the region code's out-of-memory path.

## Step 1c (GC and clip mask), applied, awaiting the 9front gate

- The GC is `XGCValues *`, as in Tk's port: the library's `XGCValues` is Tk's
  copied verbatim, with the GC mask and value constants.  A host check
  compares the layout and all 69 constants against Tk's own `Xlib.h`: identical.
- Moved into `libxshim` (`xs_gc.c`): `XCreateGC`, `XChangeGC`, `XFreeGC`, the
  `XSet*` family, `XSetClipMask`, `XSetClipRectangles`, and `XSetRegion`
  (Tk's `TkSetRegion`).  Removed from Tk's `xlib/xgc.c`; the rest of that file
  is `#if 0` code that was already dead.
- The library's thin `gc.c` is retired.  `draw.c` now draws from the GC's
  pixel and makes a 1x1 image per call.
- `Font` is typed `XID` inside the shared header, because libdraw owns the name
  `Font`.  The public header declares `typedef XID Font`.
- Faults carried over unchanged, to fix in their own gated steps:
  - `XSetRegion` stores the caller's region and then overwrites the pointer, so
    the region is not kept.
  - The clip mask is a heap pointer stored in a `Pixmap`, which is an
    `unsigned long`.  On kencc, `long` is 32 bits and pointers are 64, so the
    clip mask pointer is truncated.  The Tk code has the same cast.
  - `draw.c` does not apply the GC's clip mask yet.
- The `XSetDashes` Windows-only `TkWin*` calls are dropped; they were under an
  `#ifdef` that never holds on Plan 9.
- **Step 1c, GC and clip mask moved into libxshim** (`tmp/tk-runall-xshim3.out`
  on `main`, run 05:44): Total 10027, Passed 8926, Skipped 924, Failed 177.
  The 177 failing names are identical to the baseline.  Against run 2 the only
  differences are the two timestamp lines, which is why the byte count is the
  same across runs.
- Build warnings to clear in a later step: `xs_gc.c:56` converts a pointer to a
  shorter integer (the clip-mask truncation above, now visible to the compiler),
  and `xs_region.c` has unused parameters in the three stubs.

## Clip-mask pointer fix (applied, awaiting the 9front gate)

- The clip record is no longer stored by pointer.  `xs_clip.c` keeps a table of
  records; the GC's `clip_mask` field holds the slot index plus one (`None` is
  no clip).  The record type and the handle functions are in `xs_clip.h`,
  which depends only on the shared types, so the table is independent of
  libdraw.
- A host runtime test (9 checks: allocation, lookup, unknown and released
  handles, slot reuse, growth past the first 16 slots, 32-bit handles) passes.
- The pointer-to-integer warning at `xs_gc.c:56` is gone, since the cast is gone.
- Not changed: `XSetRegion` still does not keep the region (its own fault), and
  `draw.c` still ignores the clip mask.

## Proof of concept: arcs, fonts, a clock (applied, not yet run on 9front)

- Arcs (`xs_arc.c`): `XDrawArc`, `XFillArc`, `XDrawArcs`, `XFillArcs`.  An arc
  is sampled into a polyline on its ellipse and drawn with libdraw's `poly` or
  `fillpoly`.  Angles are X's: 1/64 degree, counter-clockwise from 3 o'clock.
- Fonts (`xs_font.c`): `XLoadFont`, `XLoadQueryFont`, `XFreeFont`,
  `XDrawString`, `XTextWidth`, on libdraw's font support.  An X font name is
  passed to `openfont`; names libdraw cannot open (for example "fixed" and the
  X-style names) fall back to libdraw's default font.  The names are not
  translated, so every X font gets the native one.  X's baseline is converted to
  libdraw's top-of-text point.
- Pointer (`event.c`): `XQueryPointer` reports the last position the event loop
  has seen, so it is only as fresh as the last event the program has taken.
- Demo: `sys/src/ape/demo/xshimclock`, an analogue clock that uses only the Xlib
  API.  It is not in the default build; build it by hand after `libxshim.a`.
- `xshim-test.c` gains checks for the arc, font and text calls.

## Drawing target (fixed, confirmed on 9front with xshimclock)

- Symptom: xshimclock drew over the whole screen and the drawing stayed after exit.
- Cause: the library drew to `display->image`, which is the whole screen.  libdraw's
  global `screen` is the window (set by `gengetwindow`), with `screen->r` the
  window's rectangle on the display.  Clipping the display image did not help,
  because the wrong image was the target.
- Fix: drawing, clearing, the clip rectangle, the window origin and the expose size
  use `screen`.  `XDisplayWidth`/`XDisplayHeight` still read the display image,
  which is the whole screen.

## Multi-window (window tree), confirmed on 9front

- `xshim-test` passes all checks (0 failures): windows as a tree inside the rio
  window, child windows, geometry, raise and lower, pointer query, destroy,
  arcs, fonts, text, and the GC functions.
- The tree is also tested on the host (20 checks).
- Not yet covered: sibling clipping (overlapping children draw over each
  other), Expose per damaged region, pixmaps, and an in-process multi-window
  demo.
- The Tk gate still needs a run on the current tree.  Tk does not call the
  window functions, but it links the library, and the drawing target changed.

## Gate: drawing-target change (`tmp/tk-runall-xshim4.out` on `main`)

- Run 05:11 on 2026-11-27: Total 10027, Passed 8926, Skipped 924, Failed 177.
  The 177 failing names are identical to the baseline.  The drawing change
  (drawing to libdraw's window image) is gated.
- Built from the synced branch with the window tree and the clip-handle table
  (per the user).  That run therefore also gates the window tree and the clip
  handles, which are not separately recorded.

## Gate: interned atoms and the standard headers (`tmp/tk-runall-xshim5.out` on `main`)

- Run 10:18 on 2026-12-02: Total 10027, Passed 8926, Skipped 924, Failed 177.
  The 177 failing names are identical to the baseline.
- Not byte-identical to xshim4, only the same size.  Besides the timestamps,
  eight error messages inside already-failing tests name window ids one higher
  (`0x5752` -> `0x5753`, ..., `0x5b1b` -> `0x5b1c`): one extra resource id is
  allocated early in the run.  Consistent with Tk now getting real atom names
  back from XGetAtomName.  No test result changed; not investigated further.

## Xt (libXt 1.2.1): imported, compiles, does not link yet

- Upstream sources in `sys/src/external/xt` (from Ubuntu's `libxt_1.2.1.orig.tar.gz`,
  sha256 `6da1bfa9…dfb33`; x.org was not reachable from the build host).  Build
  directory `sys/src/ape/lib/xt`, with a hand-answered `config.h` and the
  generated `StringDefs.c`.  All Xt headers, including the generated
  `StringDefs.h` and `Shell.h`, are in `sys/include/ape/X11`, as upstream installs
  them.  Not in the default build.
- Build choices: no session management (`XT_NO_SM`), no XKB, no threads.
- Local changes to upstream, each marked `APExp` in the file:
  - `src/Shell.c`, `SessionSetValues`: `cw`/`nw` were declared inside
    `#ifndef XT_NO_SM` but used after it, so the file did not compile without
    session management.
  - `include/X11/InitialI.h` (both copies) and `src/Shell.c`: `_XtWaitForSomething`'s
    `drop_lock` was declared and passed only with `XTHREADS`, while the definition
    and every other caller always have it, so Xt did not compile without threads.
  - `sys/include/ape/X11/XlibConf.h`: Debian's generated answer turned on
    `XTHREADS` and `XUSE_MTSAFE_API`; xshim has no thread support, so both are off.
- Host check: all 55 sources compile with gcc against the APE and X11 headers.
- **Link: 102 Xlib functions Xt needs are missing from xshim.**  78 are ordinary
  Xlib calls, 23 are the resource manager (`Xrm*`), and `XmbTextListToTextProperty`:
    XAddConnectionWatch XAllocNamedColor XAllocSizeHints XChangeProperty 
    XChangeWindowAttributes XCheckIfEvent XClearArea XConfigureWindow 
    XConvertCase XConvertSelection XCreateFontCursor XCreateFontSet 
    XCreatePixmap XDeleteContext XDeleteProperty XDisplayKeycodes XDisplayName 
    XDisplayOfScreen XEventsQueued XFilterEvent XFindContext XFreeColors 
    XFreeCursor XFreeFontSet XFreeModifiermap XFreeStringList XGetGCValues 
    XGetKeyboardMapping XGetModifierMapping XGetSelectionOwner 
    XGetWindowProperty XGrabButton XGrabKey XGrabKeyboard XGrabPointer 
    XIconifyWindow XIfEvent XInternAtoms XKeysymToString XListDepths 
    XLookupColor XMapRaised XMapSubwindows XMatchVisualInfo XMaxRequestSize 
    XNextRequest XPeekEvent XProcessInternalConnection XPutBackEvent 
    XQueryColor XQueryFont XRefreshKeyboardMapping XResourceManagerString 
    XSaveContext XScreenNumberOfScreen XScreenResourceString XSendEvent 
    XSetCommand XSetErrorHandler XSetLocaleModifiers XSetSelectionOwner 
    XSetTransientForHint XSetWMHints XSetWMIconName XSetWMName 
    XSetWMNormalHints XSetWMProperties XStringToKeysym XSupportsLocale 
    XSynchronize XTranslateCoordinates XUngrabButton XUngrabKey XUngrabKeyboard 
    XUngrabPointer XUnloadFont XWMGeometry XWithdrawWindow 
    XmbTextListToTextProperty XrmCombineDatabase XrmCombineFileDatabase 
    XrmDestroyDatabase XrmEnumerateDatabase XrmGetDatabase XrmGetFileDatabase 
    XrmGetResource XrmGetStringDatabase XrmInitialize XrmMergeDatabases 
    XrmParseCommand XrmPermStringToQuark XrmPutLineResource 
    XrmPutStringResource XrmQGetResource XrmQGetSearchList 
    XrmQGetSearchResource XrmQPutResource XrmQuarkToString XrmSetDatabase 
    XrmStringToBindingQuarkList XrmStringToQuark XrmUniqueQuark 

## libX11's resource manager and context manager, imported

- From libX11 1.8.7 (Ubuntu's `libx11_1.8.7.orig.tar.gz`, sha256 `793ebebf…2e20b`),
  unchanged, in `sys/src/external/x11`: `src/Xrm.c`, `Quarks.c`, `ParseCmd.c`,
  `Context.c`, `reallocarray.c`, with `src/Xresinternal.h`, `src/locking.h`,
  `src/reallocarray.h`, `src/xlibi18n/Xlcint.h` and `include/X11/Xlibint.h`.  The
  public `Xproto.h` and `Xprotostr.h` join the other X11 headers.  libxshim
  builds them; they need no configuration answers (an empty `config.h`).
- They provide 33 functions: the 30 `Xrm*` and `XSaveContext`, `XFindContext`,
  `XDeleteContext`.  This covers the 23 resource-manager functions Xt needs and
  the three context functions.
- The one thing they need from the rest of libX11 is `_XrmInitParseInfo`, the
  locale layer's parsing methods.  `xs_xrm.c` returns NULL, and `Xrm.c` then uses
  its own single-byte methods: resource files are parsed in the C locale.
- The display is now the full libX11 `struct _XDisplay` (from the imported
  `Xlibint.h`), not only its public prefix, because `Xrm.c` and `Context.c` use
  `db`, `flags`, `context_db` and `free_funcs`.  The public prefix is unchanged,
  so the macros read the same fields.
- Host check: every libxshim source and the five imports compile with gcc.  Tk
  still pulls in only the atom, GC and region objects, with no duplicates.

## Keysyms, and default resources from rio's palette

- Imported unchanged from libX11 1.8.7: `src/StrKeysym.c` (`XStringToKeysym`),
  `src/KeysymStr.c` (`XKeysymToString`), `src/Key.h`, and `src/util/makekeys.c`.
  `src/ConvCase.c` is `XConvertCase` and its helper extracted verbatim from
  `KeyBind.c` (lines 288-764); the rest of `KeyBind.c` is the keyboard-mapping
  layer, which needs a server and XKB.
- `sys/src/ape/lib/xshim/ks_tables.h` is GENERATED by libX11's `makekeys` from
  `keysymdef.h XF86keysym.h Sunkeysym.h DECkeysym.h HPkeysym.h` (the four vendor
  headers joined the public X11 headers).
- `XResourceManagerString` returns default resources from stock rio's palette:
  `*background #FFFFFF`, `*foreground #000000`, `*borderColor` and
  `*highlightColor #55AAAA` (DGreygreen, the active border), `*selectColor` and
  `*selectBackground #CCCCCC` (rio's selected text), `*troughColor #9EEEEE`
  (DPalegreygreen).  Rio's source is not in this tree; the values are rio's
  `wind.c`/`rio.c` as known, set in one place in `xs_xdisplay.c`.
- Host test (9 checks, 0 failures): keysym names both ways including a vendor
  keysym, case conversion for ASCII and Latin-1, and rio's resource string
  parsed and matched by an Xt-style lookup.
- Xt's missing functions: 71 of 130 (was 102), counted from the compiled
  objects' symbol tables.  An earlier count grepped the source for definitions
  at the start of a line and missed definitions written `char *Name(`.
- Latent: `StrKeysym.o` and `KeysymStr.o` define `XStringToKeysym` and
  `XKeysymToString`, which Tk's Plan 9 port also defines.  Tk does not pull those
  objects today; if it ever needs another symbol from them, the link will report
  duplicates, and Tk's copies should then go, as `XFree` and `XGetAtomName` did.
- That list is in the next section; 61 of the 71 are done.

## Properties, selections, events, window operations (applied, not yet built on 9front)

**Xt is 10 functions from linking**, down from 71: colours (`XAllocNamedColor`,
`XLookupColor`, `XQueryColor`, `XFreeColors`), `XCreatePixmap`, and keyboard
mapping (`XDisplayKeycodes`, `XGetKeyboardMapping`, `XGetModifierMapping`,
`XFreeModifiermap`, `XRefreshKeyboardMapping`).  Each of those needs a design
decision rather than a stub, so they are the next batch.

- **Properties** (`xs_prop.c`): a list per window, freed with the window.  The
  X request units are kept exactly -- offset and length in 32-bit units,
  `bytes_after` in bytes, data always NUL-terminated, delete-on-complete-read
  with `PropertyDelete` -- because Xt's selection code reads in pieces and a
  unit slip returns the wrong bytes rather than failing.  Format-32 data is
  `long`, as Xlib holds it in client memory (4 bytes under kencc).
- **Selections** (`xs_sel.c`): ownership is a table, the protocol is the events:
  `SelectionClear` to an old owner, `SelectionRequest` to the owner, or
  `SelectionNotify` with property `None` when nobody owns it.  rio's snarf
  buffer is connected now; see *Selections and /dev/snarf* below.
- **Events** (`event.c`): `XPeekEvent`, `XEventsQueued`, `XPutBackEvent`,
  `XIfEvent`, `XCheckIfEvent`, `XFilterEvent`, `XSendEvent`; Map/Unmap/Destroy/
  ConfigureNotify to `StructureNotifyMask` and to the parent's
  `SubstructureNotifyMask` -- Xt's shell waits for a `ConfigureNotify` after a
  geometry request and would otherwise sit out its 5-second WM timeout.
  **Fixed**: every event carried libdraw's `Display*` in `xany.display`; it is
  the X display now (`xs_xdisplay()`).  *A known overlap*: X's `InputFocus` is
  1 and so is the root's id, so `XSendEvent` to the root goes to the focus.
- **Windows** (`window.c`): `XConfigureWindow` (one ConfigureNotify per call),
  `XMapRaised`, `XMapSubwindows`, `XWithdrawWindow`/`XIconifyWindow` (unmap; no
  window manager), `XChangeWindowAttributes` (background and event mask),
  `XClearArea`, `XTranslateCoordinates`.
- **Display** (`xs_xdisplay.c`): the screen now HAS a visual -- TrueColor,
  depth 24, masks `0xFF0000/0x00FF00/0x0000FF`, a colormap id -- where before
  `root_visual` was NULL and `DefaultVisual()` would have crashed the first
  toolkit to ask.  Depth 1 is listed for bitmaps.  `XDisplayName`,
  `XDisplayOfScreen`, `XScreenNumberOfScreen`, `XMaxRequestSize`,
  `XNextRequest`, `XListDepths`, `XMatchVisualInfo`; `XQueryFont`,
  `XUnloadFont`, and font bounds now carry the libdraw font's width.
- **No-ops that answer success** (`xs_misc.c`): error handler (kept and
  returned), `XSynchronize`, connection watches, all eight grab calls
  (`GrabSuccess` -- rio already sends this process all its input), cursors
  (an id that keeps the shape, for a later libdraw `Cursor`), locale, and font
  sets (none returned, nothing missing; Xaw uses them only for
  `international`).  `XmbTextListToTextProperty` is the string-list form.
- Imported unchanged from libX11 1.8.7 for the WM hints: `SetHints.c`,
  `SetNrmHint.c`, `SetTxtProp.c`, `WMProps.c`, `PropAlloc.c`, `WMGeom.c`,
  `ParseGeom.c`, `TextToStr.c`, `StrToText.c`, `Xatomtype.h`.
- **Instruments**: every changed file compiles warning-free under the
  host-built kencc (`sys/lib/tests/hostkencc/out/bin/6c -J -p -Fw`), which
  caught one real error (`XConfigureWindow` used before its declaration, an
  implicit-`int` call) that gcc's syntax check had passed.
  `sys/lib/tests/xshim-prop-xcheck.sh` is 15 checks, 0 failures; its control
  is recorded in the file.  **Tk**: a host symbol simulation of Tk's link still
  pulls only `xs_atom`, `xs_clip`, `xs_gc`, `xs_region`, with no duplicates --
  although Tk's Plan 9 layer defines about thirty of the functions added here,
  none is in an object Tk pulls.  So this batch should not move the Tk gate;
  a gate run is still the confirmation.

## Colours, pixmaps, keys; Xt runs (headless on the host; not yet on 9front)

**Xt links with nothing missing, and the whole stack runs headless on the
build host.** Xt, xshim and the `xshimxt` demo were built with gcc against a
libdraw stand-in that draws nothing, logs text and feeds scripted events.
The run gave: start-up and resources; realize and the shell's geometry
handshake; Expose; the 1 s `XtAppAddTimeOut` tick; key translations for `a`,
Shift-`A` (state 0x1), `^C` (keysym `c`, state 0x4), `€` (a pool keycode,
keysym `U20AC`) and Up; `<Btn1Down>` at the right window-relative position;
and `q` leaving the main loop with exit 0. *Sound for Xt's logic, VOID for
drawing and for real rio input* -- the stand-in's values for `Kup` and its
friends are not authoritative.

- **Colours** (`xs_color.c`, X headers only): Tk's `xcolors.c` name table and
  `XParseColor`, copied with credit, plus `XAllocColor`, `XAllocNamedColor`,
  `XLookupColor`, `XQueryColor(s)`, `XFreeColors` and `XCreate/FreeColormap`
  on the one TrueColor visual. The pixel is `0xRRGGBB`.
- **Pixmaps** (`xs_pixmap.c`): ids `0x40000000+n`, backed by libdraw images
  (RGB24, or GREY1 at depth 1). `xs_target` returns the `Image*` to draw on --
  the screen for a window, the image itself for a pixmap -- so every drawing
  call works on both; `xs_ink` makes depth-1 pixel 1 white. `XCopyArea` copies
  between any pair.
- **Keyboard** (`xs_key.c`): keycodes 8-255. ASCII sits at its own code, with
  the capital as the shifted keysym. Latin-1 is at 160-255, then BackSpace,
  Tab, Return, Escape, the arrows, Home/End/Prior/Next/Insert/Print, the
  modifiers (Shift 23, Control 24, Mod1 25), Delete and F1-F12. Every other
  rune is given a slot from a round-robin pool (26-31, 140-159), and a
  reassignment sends `MappingNotify`. Plan 9 sends a capital or a control
  character, never a modifier press, so a capital arrives as the letter with
  `ShiftMask` and `^A`-`^Z` as the letter with `ControlMask`.
  `XLookupString` follows Xlib's case rule and returned UTF-8 -- **Latin-1
  now, see the Xaw section**, which also gives Latin-1 and pool keycodes their
  keysym in both columns.
- **Key focus, fixed by the headless run.** Keys went to the focus window
  (the top-level, i.e. Xt's shell). The shell selects no `KeyPress`, so the
  event climbed to the root and was dropped -- *no widget below a shell could
  ever have seen a key*. X's rule is now applied: start from the window under
  the pointer when it is the focus window or inside it, else from the focus
  window. **This is now pointer-focus within the client**: rio is
  click-to-type, so a key typed while the pointer is outside the X window
  reaches only the shell. Xt's `XtSetKeyboardFocus` is the remedy for an
  application that wants otherwise.
- **Xt patches** (`sys/src/external/xt/src`):
  - `NextEvent.c`: the display has no descriptor (`ConnectionNumber` is -1),
    so the wait runs in 10 ms `select` slices, calling `XEventsQueued` between
    slices (`DpyIoWait`). The `FD_SET`/`FD_CLR` calls are guarded against -1.
  - `Shell.c`: renames a `static Boolean true` (`true` is a C23 keyword in
    kencc).
  - `Display.c`: adds one cast that kencc demanded.
  - `Intrinsic.h`: **the timer, input, work-proc, signal and block-hook ids
    are `unsigned long long`, and so is `XtArgVal`**, because Xt stores
    pointers in them and `long` is 32 bits under kencc. The installed copy
    carries `#pragma lib` for `libXt.a`.
- **Headers**: `X11/SM` and `X11/ICE` are copied from libSM 1.2.3 and libICE
  1.0.10, because `Shell.h` includes `SMlib.h` unconditionally. *gcc had been
  finding the host's copies*, and only kencc showed they were missing.
- **The host harness's own fault, worth knowing before reusing it**: APE's
  `va_list` is kencc's `char*`. A gcc build against APE headers therefore
  hands glibc's `vsnprintf` the wrong type, and Xt crashed in `XtAsprintf`.
  Putting a `stdarg_arch.h` that includes gcc's own `stdarg.h` ahead of the APE
  headers fixes it. *A crash in a varargs function is the harness until shown
  otherwise.*
- **Remaining benign kencc warnings in Xt**: small integers round-tripped
  through pointers, and hashes. One is not benign in principle:
  `EventUtil.c` uses a widget pointer as an `XContext` key (`(Window) w`, 32
  bits). It is unique only while the heap stays below 4 GB.
- **Demo**: `sys/src/ape/demo/xshimxt`, Xt with no widget set.

## First 9front run of xshimxt: Xt's resource overlay (fixed, CONFIRMED on 9front)

`./6.out` died at once with `fault read addr=0x3c00000001 pc=0x3c00000001`,
a jump through two 32-bit values read as one pointer. **The cause is
`XrmResource` in `IntrinsicP.h`.** Upstream declares its quark fields
`long`, so the struct overlays `XtResource` only where `long` is
pointer-sized. Under kencc it is 32 bytes against 48, and
`_XtCompileResourceList` rewrites every class's resource array in place
through it. The arithmetic gives the exact `pc`: at offset 24,
`xrm_default_addr` reads `resource_size` and `resource_offset` of a size-1
resource at offset 60, and for an `XtRCallProc` default Xt calls that value.
The fields are `intptr_t` now in both copies. It has to be `intptr_t` and
not `long long`, which would break the overlay the other way on 386.
`sys/lib/tests/xtlayout-xcheck.sh --control` passes on the fix and fails all
7 checks on the old layout.

**Xt must be rebuilt from clean**: no mkfile lists a header as a
dependency, so `mk install` would keep the stale objects.

The other `sizeof(long)` sites in Xt (`Resources.c`, `Varargs.c`,
`Selection.c`) dispatch on size and fall through to pointer-sized arms, so
they stay correct under LLP64. Selection's format-32 element is
`sizeof(long)` = 4, which is what `xs_prop.c` stores.

**Confirmed on 9front after a clean rebuild of libXt.** The window draws, the
clock ticks once a second through `XtAppAddTimeOut`, and `j` is shown as
keycode 106, state 0, through the translation table. Button 1 is reported
window-relative (36,74). **So the first Xt program on Plan 9 runs** on
libxshim and libdraw alone, with no widget set yet.

## Xaw (libXaw 1.0.16) and Xmu (1.1.3), native fonts (headless on the host; not yet on 9front)

**Xaw runs on xshim, headless on the build host.** `sys/src/ape/demo/xawdemo`
has a Form with a Label, three Commands, a radio pair of Toggles and an
editable AsciiText. A scripted run did all of the following and exited 0:
- the Count callback fired;
- the toggles moved the radio group (`count 2 (large)`);
- a click placed the insertion point in the text;
- typing `Ã`, `Ж` and `€`, then BackSpace, edited it one character at a time;
- Copy read the text back through `XtGetValues`;
- Quit exited.

*Sound for Xaw's and Xt's logic and for the text paths; VOID for real
drawing and real rio input*, as for xshimxt. **All 134 objects (xshim 46,
Xmu 44, Xaw 44) compile under the host kencc** (`6c -J -p`), with gcc agreeing.

**Imports, unchanged but for the sites named below**:
`sys/src/external/xaw` (libXaw 1.0.16) and `sys/src/external/xmu` (libXmu
1.1.3, sha256 `5bd9d4ed...87a62e`). From libX11 1.8.7 come `RdBitF.c`,
`GetNrmHint.c`, `StBytes.c`, `GetRGBCMap.c` and `SetRGBCMap.c`.
`Makefile.*` were dropped. The mkfiles are `sys/src/ape/lib/{xmu,xaw}`, out
of the default build like `xt`.
- **Headers**: `X11/Xaw` and `X11/Xmu` are installed. Every non-P public
  header carries `#pragma lib`, so an Xaw program names no library.
  `Simple.h` includes `Xmu/Converters.h`, so libXmu always comes along.
- **`CloseHook.c` builds against upstream's own `CloseHook.h`**
  (`-I$XMUSRC/include` first). The installed copy drops its `Xlibint.h`,
  which nothing outside libXmu needs and which CloseHook.c does need, for
  `XESetCloseDisplay`.
- **`X11/extensions/shape.h` and `X11/xpm.h` are stand-ins.** SHAPE is
  absent: `XShapeQueryExtension` answers False and Xaw already handles that.
  XPM has no reader: `XpmReadFileToPixmap` answers `XpmOpenFailed`, so a
  bitmap file still loads through `XReadBitmapFile` while an `.xpm` does not.

### Xlib added to xshim for Xaw

The additions, by area:
- **Drawing**: points, polylines, segments, `XFillPolygon` and `XCopyPlane`
  (`xs_draw2.c`), and bitmaps from data.
- **Window operations**: `XReparentWindow`, `XQueryTree`, `XGetInputFocus`,
  `XGetWindowAttributes`, background pixmaps (tiled by `xs_cleararea`) and
  border setters.
- **GC**: the setters (stored; FillTiled draws SOLID, so an insensitive
  Label does not grey yet).
- **Properties**: `XRotateWindowProperties`.
- **Events**: `XPeekIfEvent` and `XWarpPointer`.
- **Cursors**: glyph and pixmap cursors (ids only).
- **Font sets** (`xs_fontset.c`) and the extension hooks (`XAddExtension`,
  `XESetCloseDisplay`, run by `XCloseDisplay`).

### Native fonts (`xs_xlfd.c`, `xs_font.c`, `xs_fontset.c`)

**X font names resolve to `/lib/font/bit` files.** The catalogue is every
`<family>/*.font`. Height and ascent come from the file's first line; bold
and italic come from the file name; the family decides mono versus
proportional. Each file gets a synthesized XLFD:
`-plan9-<family>-<weight>-<slant>-normal--<px>-<pt>-75-75-<c|p>-0-iso10646-1`.

A request resolves, in order:
1. a path;
2. `WxH`;
3. `fixed`, which is 6x13, else a mono face;
4. `variable`, which is lucidasans 13;
5. an XLFD or a pattern, scored on size, weight, slant and family. Aliases
   are tried first: helvetica can become lucidasans or dejavusans, and times,
   courier, lucidatypewriter and new century schoolbook have aliases too.

`XListFonts` lists `fixed` and `variable` first. **A name that matches
nothing is refused**, not substituted; only `fixed` and `variable` fall back,
to the display's default font. A font's `FONT` property is its XLFD, which is
how Xaw's text widgets find a name. **A font set is one font**: the first
base name that loads.

**In the demo run**, `-*-helvetica-bold-r-normal--14-*` came back as
lucidasans bold and the 12px medium request as typelatin1.7.

### Text encoding: core calls are Latin-1, the locale calls are UTF-8

***THIS WAS WRONG BEFORE XAW AND ONLY XAW COULD SHOW IT.*** xshim had made
`XDrawString`, `XTextWidth` and `XLookupString` UTF-8. Under X, all three
are **8-bit, a byte a character**. Xaw's AsciiText measures and paints its
buffer a byte at a time, so a typed `Ã` was two characters to it, and the
redraw began **in the middle of the character**. The label looked right only
because a Label paints the whole string in one call.

The rule now:
- **The core calls widen a byte to a rune.** Latin-1 is an iso10646 font's
  first 256 code points.
- **`XLookupString` gives one Latin-1 byte**, and no text for anything above
  U+00FF (the keysym is still set), as Xlib does.
- **The locale's text is UTF-8**, from the `Xmb`/`Xutf8` lookups (`Xwc` gives
  a wide character) and the font sets.
- **xshim's default resources set `*international: true`**, so an Xaw text
  widget runs MultiSrc/MultiSink on font sets and takes any character. That
  is the site default a UTF-8 X installation sets in its app-defaults.
  `-xrm '*international: false'` gives the 8-bit mode, which inserts `Ã` as
  one byte and `Ж` as nothing, as a real server would.

### The input method exists now

`XOpenIM` answered NULL, and Xaw printed `Input Method Open Failed` on every
start. On a real server Xlib's built-in local IM opens even with no IM server
running, so a NULL from XOpenIM is a failure in every client's eyes.
- **The IM is a local one with the Root style only.**
  `XGetIMValues(XNQueryInputStyle)` returns that one style, and an IC records
  nothing.
- **`XGetICValues(XNFilterEvents)` writes 0** rather than leaving the
  caller's variable unwritten. Any other name is returned as not understood.

**Tk is unaffected.** Its backend defines its own `XOpenIM`/`XCreateIC` and
does not pull `xs_xlib.o`. That was checked by a simulation of 6l's archive
pull over Tk's objects (the four xshim objects it loads, before and after,
are `xs_atom`, `xs_clip`, `xs_gc` and `xs_region`).

### Keyboard: Latin-1 and Unicode capitals kept their case only with Shift

A keycode at 160-255 had an empty second column, so Xlib's case rule supplied
one. An unshifted lookup then took the LOWER case, and U+00C3 came back as
U+00E3. The pool keycodes had the same fault, because `XConvertCase` knows
Unicode case too (U+0416 became U+0436). Both now carry the keysym in both
columns. `xshim-test.c` asserts it, and its scratch twin failed 2 cases
against the committed `xs_key.c`.

### VendorShell: a widget set's must win, and 6l has no link order

Xt's `Shell.c` names `vendorShellClassRec` as its shells' superclass, and Xaw
defines its own, a superset. On Unix the set's copy wins by `-lXaw -lXt` or by
interposition. **6l scans libraries in the order their `#pragma lib` lines
first appear**, and a program includes `<X11/Intrinsic.h>` before any widget
header. So scanning libXt pulled `Shell.o` and then Xt's `Vendor.o`, and Xaw's
was a redefinition. The host link said exactly that:
`multiple definition of vendorShellClassRec`.

**The fix uses a 6l property: an object pulled out of an ARCHIVE appends its
own `#pragma lib` lines to the END of the list** (`6l/obj.c`: `ldobj` ->
`addlib`, and `loadlib` loops to the growing `libraryp`). Xt's `Vendor.c` is
now `libXtvendor.a` (`sys/src/ape/lib/xtvendor`), and `Shell.c` carries the
pragma for it. That library therefore joins the list only when `Shell.o` is
loaded, after every library the program named, so Xaw's VendorShell is found
first when Xaw is there and Xt's otherwise.
- **Build order**: xshim, xt, xtvendor, xmu, xaw. **An Xt-only program
  (`xshimxt`) now needs libXtvendor.a built too.**
- **Not measured on 9front.** The 6l reading is from source, and the host
  harness can only emulate it, by leaving Xt's `Vendor.o` out of the gcc link.
  *Predicted*: xawdemo links with no `redefinition`, and xshimxt still links.
  *Refuted by*: `redefinition: vendorShellClassRec` (the appended library is
  not last), or `undefined: vendorShellClassRec` in xshimxt (library pragmas
  are not followed).
- ***THE FIRST 9front LINK GAVE THAT SHAPE*** -- `multiple initialization`
  for `vendorShellClassRec` and `vendorShellWidgetClass`. The DATA 6l
  printed was XAW's (`XawVendorShellRealize`, `XawVendorShellExtResize`), so
  Xt's copy had been loaded first. **The leading reading is not the ordering
  but a STALE MEMBER**: `ar` keeps members by name, so a `libXt.a` built
  before `Vendor.$O` left `OFILES` still holds it, neither `clean` nor
  `install` removes it, and it is pulled with `Shell.$O` while libXt is
  scanned. *This tree's own rule about renamed sources, one directory
  over.* `lib/xt/mkfile` now runs `ar d $LIB Vendor.$O` before every archive
  update. ***CONFIRMED on 9front***: removing `libXt.a` before
  `mk install` in `lib/xt` was enough, and xawdemo then linked and ran.
  So the ordering reading stands: the appended `libXtvendor.a` is searched
  after Xaw.
- **xawdemo runs on 9front**: the Form layout, the XLFD fonts resolved to
  native ones, Count's callback, the radio pair and typing into the
  AsciiText all work. Its two visible gaps, no widget borders and a selected
  `small` toggle that drew nothing on the first expose, turned out to be one
  missing piece of the server. See the next section.

### Borders, the server's half of an exposure, and cursors (headless on the host; not yet on 9front)

**An X server paints a window's border and background BEFORE it sends the
Expose, and xshim never did.** The window code queued Exposes and left the
pixels alone, so only a widget that cleared its own window ever showed a
background. *That was the missing `small`.* Xaw shows a set Command or Toggle
by SWAPPING its colours with `XtSetValues` (`XawCommandToggle`): the window
background becomes the old foreground, and Label then draws its text in the
old background colour. A toggle created set has the swap applied before it is
realized. Its first Expose therefore found an unpainted white window, and
Label drew white text on it. **Clicking repaired it**, because `XtSetValues`
on a realized widget calls `XSetWindowBackground` and then `XClearArea`, which
xshim did honour.

- **`xs_exposerect(w, r)`** (`draw.c`) is the server's job for an absolute
  rectangle. For each viewable window under it, parents first and children
  bottom first, it paints the border, then the background, then queues an
  Expose for the part of the inside that `r` covers. Map exposes the window's
  subtree. Unmap, destroy and lower expose what the window covered of its
  parent. A move, resize, border-width or stacking change exposes the parent
  under the old and the new outer rectangles. A rio resize exposes the whole
  tree from the root, which is now painted white like rio's own window.
  *This is more than a server with backing store would send and never
  less.*
- **Backgrounds follow X.** `XCreateWindow` with no background attribute is
  background **None**, which is never painted. It was white before, but it
  was never painted either, so nothing that worked can change. ParentRelative
  paints the nearest ancestor's background, tiled from that ancestor's origin.
  `XCreateSimpleWindow` takes the pixel as before.
- **Borders**: `xs_win` gained `bw`, `bdpixel` and `bdpix`, appended to the
  struct. A window's x,y is its border's corner, so `xs_win_abs` adds `bw` at
  each level and the inside starts `bw` further in. The border is the ring
  between the outer rectangle and the inside, in the border pixel or the
  border pixmap tiled from the window's origin. A pointer on the border
  belongs to the window (`xs_win_outer` in the hit test), with negative
  coordinates, as in X. `XSetWindowBorder`/`BorderPixmap` repaint at once
  with no Expose. CWBorderWidth, `XSetWindowBorderWidth`, `XGetGeometry`,
  `XGetWindowAttributes` and ConfigureNotify all carry the width now. The
  colour Xaw draws with is xshim's default `*borderColor`, rio's DGreygreen.
- **Still NOT done: clipping by children and siblings.** A parent's drawing
  lands on its children and overlapping siblings paint over each other. That
  was so before, and xawdemo's Form draws nothing of its own.
- **Cursors** (`xs_cursor.c`, moved out of `xs_misc.c`): each X cursor
  becomes a libdraw `Cursor`. It is kept as the two planes X paints,
  foreground and background, and the libdraw `set` (black) and `clr` (white)
  planes are built from whichever colour is dark, so `XRecolorCursor` works.
  Plan 9 has no cursor font, so the shapes toolkits ask for are drawn here:
  the I-beam, the watch, the crosshair, the four-way and two-way resize
  arrows, the corners, the hand, X_cursor and the target. Each gets a
  one-pixel outline made from its own pixels, which is what X's cursor-font
  masks are. **`left_ptr` and every unknown shape are rio's own arrow**
  (`esetcursor(nil)`). Glyph cursors read the source character as the shape,
  since every toolkit's glyph cursor comes from the cursor font. Pixmap
  cursors come from the depth-1 pixmaps' bits, cut to the 16x16 square that
  keeps the hot spot. **Which cursor shows is X's rule**: the window under the
  pointer or its nearest ancestor with one, with a pointer grab's cursor
  overriding it until `XUngrabPointer`. `esetcursor` is called only on a
  change.
- **Measured headless**: the draw log of a host xawdemo run shows the set
  toggle's inside painted `#000000` before its label is drawn, and a
  `#55aaaa` ring around every widget. Pointer moves give the I-beam over the
  AsciiText (24 pixels, hot spot 4,8) and the arrow elsewhere.
  `xshim-test` gained B1-B8 (border geometry, inside origin, Expose on map,
  and the parent exposed by a destroy, border included) and C1-C6. 0
  failures. B4 and B8 fail against the old code, which kept every border
  at 0.
- **Tk is untouched**: the archive-pull simulation over Tk's 130 objects
  loads only `xs_atom`, `xs_clip`, `xs_gc` and `xs_region` from libxshim,
  none of which changed, and Tk defines its own cursor functions.
- **The headless harness's own limit**: the host libdraw's `draw` only logs.
  So the log shows what is painted and in what order, and nothing about
  whether it looks right. That is 9front's to say.

### Fill styles (headless on the host; not yet on 9front)

**FillTiled, FillStippled and FillOpaqueStippled draw their pattern now.**
They drew solid before, so an insensitive Xaw widget did not grey out.
`xs_gcsrc` (`draw.c`) picks the source every GC-coloured primitive draws with:
- **FillSolid**: the foreground.
- **FillTiled**: the tile pixmap's own image, replicated for the call.
- **FillStippled**: an RGBA32 image of the stipple, the foreground where it
  is 1 and transparent where it is 0.
- **FillOpaqueStippled**: the same with the background for 0.

*Building the stipple as alpha is what makes it one mechanism*: libdraw's
`line`, `poly`, `fillpoly` and `string` take a source but no mask, and the
alpha does the masking for all of them.

The pattern is anchored at the drawable's origin plus the GC's tile-stipple
origin. libdraw aligns the source point with the primitive's anchor (r.min,
p0, the first point, the text point), so `xs_gcsp` computes it from that
anchor. Image text stays solid whatever the style, as X defines it, and a
style whose pixmap is missing draws solid. The RGBA32 bytes are written a, b,
g, r, i.e. little-endian `r8g8b8a8`, the same order `xs_colour`'s
`(pixel << 8) | 0xFF` relies on.
- **Unmeasured where it matters**: there is no `XGetImage` to read the pixels
  back, and the host libdraw draws nothing, so `xshim-test`'s F1-F6 only say
  that each style draws. **xawdemo's new Dim button is the measurement.** It
  toggles Count's sensitivity. Xaw then draws the label with a TILED GC (a
  2x2 fg/bg checker from `XmuCreateStippledPixmap`) and sets the window's
  border to a stippled border pixmap. *Predicted*: Count's text and border
  turn into a checker of black and white. *Refuted by*: solid text (the GC
  path was not taken), or invisible or wrongly coloured text (the RGBA byte
  order is wrong).
- **Tk**: `xs_gc.c` changed only in a comment.

### Crossing events, the implicit grab, button motion (headless on the host; not yet on 9front)

**xshim generated no EnterNotify or LeaveNotify at all**, so no Xaw
button ever highlighted on hover. Command's translations start with
`<Enter>: highlight()` and `<Leave>: reset()`, and the reset is also what
cancels a press dragged off the button. Two neighbours were missing from
the same pointer path.
- **Crossings** (`event.c`, `crossing`): when the deepest window under the
  pointer changes, events go along the path with X's details. Into a child,
  the window left gets Inferior and the one entered Ancestor; out to a parent
  it is the reverse. Between unrelated windows it is Nonlinear, and every
  window passed through gets Virtual or NonlinearVirtual, with `subwindow`
  naming the child on the path. Only a window selecting the mask gets one:
  crossings never propagate. The first event comes in from the root.
- **The implicit grab**: a press with no other button down grabs the
  pointer for the window that received it. Until the last release, motion
  and releases go to that window wherever the pointer is, and only it hears
  crossings (owner_events False). The release then makes the crossings the
  grab held back, as X's NotifyUngrab ones, but sent with mode NotifyNormal.
  *Without it a text selection or scrollbar drag stopped at the widget's
  edge.*
- **Motion masks**: motion went only to `PointerMotionMask`. It now goes to
  `ButtonMotionMask` and `Button1MotionMask`..`Button3MotionMask` while that
  button is down, which is what Xt's `<Btn1Motion>` selects. Button, motion
  and crossing events carry `state` (Button1Mask upwards, the buttons down
  before the event) and `root`.
- **Measured headless** over xawdemo's Count, from the draw log:
  - hovering draws the highlight rectangle and leaving erases it;
  - press, drag off and release draws set then unset and fires NO callback;
  - a click prints `count 1 (small)`.
  `xshim-test` cannot feed input (it never blocks), so this run is the
  measurement.
- `xshim_types.h` gained `XCrossingEvent` (Xlib's layout) as a member of the
  union, whose size is fixed by its `pad[24]`, plus guarded constants.
  Tk's pull is still the same four objects.

### Selections and /dev/snarf (headless on the host; not yet on 9front)

PRIMARY and CLIPBOARD both map to rio's snarf buffer. xshim acts as if
another X client held it. One buffer for both is deliberate: Plan 9 has one,
Xaw's Text pastes PRIMARY with button 2, and a CLIPBOARD-only bridge would
leave every Athena program unable to paste from rio.

- **Copy.** When the program takes either selection, `XSetSelectionOwner`
  queues a `SelectionRequest` for `UTF8_STRING` to the new owner. The
  requestor is a hidden, unmapped window of xshim's own. The owner answers
  with `XSendEvent`, which hands that one event to `xs_sel_answer` instead of
  the queue. The property's bytes go to the snarf buffer. A refusal of
  `UTF8_STRING` asks again for `STRING`, whose Latin-1 is converted to UTF-8.
  Taking PRIMARY is what selecting text does in X, so **selecting is
  snarfing**, as it is between X programs.
- **Paste.** A conversion of either is answered from the snarf buffer when
  nothing in the process owns it, or when the buffer no longer holds what
  xshim last wrote or read. `TARGETS`, `UTF8_STRING`, `STRING`, `TEXT` and
  `COMPOUND_TEXT` are answered; anything else gets property `None`. `STRING`
  gets `?` for a rune above 0xFF.
- **An outside snarf has to reach the owner BEFORE the press that pastes**,
  because Xt never asks: `XtGetSelectionValue` transfers locally whenever its
  own `ctx->widget && !ctx->was_disowned`. So `pump` calls `xs_sel_poll` on
  every button press and key while the process owns one of the two, and a
  changed buffer queues the old owner's `SelectionClear` ahead of the event.
  *Answering in `XConvertSelection` alone passed for a pure Xlib requestor
  and failed for every Xaw paste* — measured: `type type here` with `ABC` in
  the buffer.
- **The ownership has to remember the buffer as it was**, because Xt's
  `XtOwnSelection` calls `XGetSelectionOwner` at once to confirm. With
  nothing remembered yet, the empty buffer read as an outside snarf, and the
  new owner was cleared before its answer arrived. *That made copy silently
  do nothing*: the snarf file stayed empty, which a paste test alone would not
  have shown.
- **Every queued event now carries a serial** (`xs_serial`: the last request
  issued). Xt drops a `SelectionClear` whose serial is older than the
  `XNextRequest` it took ownership at, so an event stamped 0 was ignored.
  *That was true of the in-process `SelectionClear` from the start*: a
  second widget taking PRIMARY never told the first.
- **Fixed before it shipped**: the snarf write used `OWRITE|OTRUNC`, but
  `lib/ap/include/libc.h` maps `open` to APE's POSIX `open`, where 16 is not
  `O_TRUNC`. A shorter copy left the tail of the longer one (`type o→x`).
  It uses `O_WRONLY|O_TRUNC` now.
- `XCheckTypedEvent` and `XCheckTypedWindowEvent` were missing and are added.
  They are ordinary Xlib, and Motif uses both.
- **Not handled**: Xt's INCR, for a selection above about 256K, is not
  exported. A selection is never offered to rio in a form other than text.

Measured headless:
- xawdemo, drag over `type ` in the AsciiText: the snarf file holds `type `.
- With `héllo→x` in the file, button 2 inserts `héllo→x`, including the
  arrow, which only `UTF8_STRING` can carry.
- With the file overwritten with `ABC→` after the copy, button 2 inserts
  `ABC→`; before the poll it inserted `type `.
- `xshim-test` S1-S11 give 0 failures. **S11's control fires**: without the
  serial stamp it is 1 failure.

**Prediction for 9front, with its refutation.** Selecting text in xawdemo,
then snarf-pasting in a rio window, pastes the selection. Snarfing in rio,
then button 2 in xawdemo, inserts rio's text. Refuted if the rio paste is
stale or empty (copy is broken), or xawdemo inserts its own old selection
(the poll is not reached).

### XPM (`xs_xpm.c`), and the `XDefault*` functions (headless on the host; not yet on 9front)

`XpmReadFileToPixmap` used to answer `XpmOpenFailed`. It is a real reader
now, written for xshim rather than imported: libXpm is mostly the writer and
the XImage paths.
- **Formats.** XPM3 (the C array, with `/* */` and `//` comments skipped
  and `\"` unescaped) and XPM2 (`! XPM2`, then bare lines). Also
  `XpmCreatePixmapFromData`, the form an embedded icon takes.
- **Colours.** The keys are `c`, `g4`, `g` and `m`, tried in that order. A
  value may be several words (`c dark slate grey`). A fallback colour
  returns `XpmColorError`, as libXpm does; that is a warning, so the pixmap
  is still made. `None` is transparent and gives a depth-1 mask. With
  `XpmColorSymbols`, an `s` name gives the caller's pixel or value.
- **Attributes returned:** width, height, the hot spot, cpp, ncolors, and
  with `XpmReturnPixels` the allocated pixels, which `XpmFreeAttributes`
  frees.
- **Pixels are painted as runs of one colour**, a rectangle each, because
  there is no `XPutImage`. The mask gets the same runs with pixel 1.
- **Limits:** 4096 on a side, cpp at most 8, a 64MB file. There is no writer
  and no XImage interface.

`xshim-test` P1-P12 give 0 failures. **All twelve passed on the first run,
so the pixels were read separately**: the host harness's
`XS_DRAWLOG=all` logs draws into pixmaps too. For the 4x3 icon it shows the
mask cleared to 0, then each of the five runs painted in its colour in the
pixmap and with 1 in the mask, with the four transparent corners never
touched.

The test also found **`XDefaultColormap` missing**, and with it the other
eight `XDefault*` function forms Xlib.h declares; the macros were all
there. They are in `xs_xdisplay.c` now. **`default_gc` had never been
set**, so the `DefaultGC` macro answered NULL. `XOpenDisplay` now makes it
with X's defaults (foreground 0, background 1).

### Clipping by children and siblings, and XGetImage/XPutImage (headless on the host; not yet on 9front)

**Until now, a window drew on its children.** Every drawing was clipped to
one rectangle: the window inside its ancestors. Now it is clipped to a list
of rectangles (`xs_cliplist`, at most 64):
- the window's visible rectangle,
- less each mapped child's outer rectangle, unless the GC says
  `IncludeInferiors`,
- less every mapped sibling stacked above the window or above any of its
  ancestors,
- inside the bounding box of the GC's clip region.

That last is the first time the GC's clip mask has been honoured at all. It
is a bounding box because `xs_region.c` (shared with Tk) represents a region
as one. A clip-mask *pixmap* is still not applied.
- **Every draw loops over the list.** That covers rectangles, lines, points,
  polygons, arcs, text, `XCopyArea`, `XCopyPlane` and the new
  `XPutImage`. So does the server's own background and border painting.
  *That painting mattered as much*: `XClearWindow` on a parent used to wipe
  its children until they next redrew.
- **A list that would overflow keeps a rectangle whole**, drawing too much
  rather than too little, as this tree's rule for repairs says.

**`XGetImage`, `XGetSubImage` and `XPutImage` exist now**, because a
clipping test needs pixels to assert on. Motif needs them anyway.
- The XImage half is libX11 1.8.7's own `ImUtil.c`, vendored beside the
  rest. The display now describes its formats to it: depth 24 at 32 bits
  per pixel (libdraw's XRGB32 byte order), depth 1, LSB first, scanlines
  padded to 32.
- The libdraw half moves XRGB32 buffers (`xs_readrgb`/`xs_writergb`).
  Pixels go through `XGetPixel`/`XPutPixel` one at a time.
- A depth-1 image is put in the GC's foreground and background, as X puts an
  XYBitmap.
- `_XReverse_Bytes` is written here, since libX11 keeps it in `PutImage.c`,
  whose `XPutImage` is the wire protocol.

**The host harness keeps pixels now.** `hdl2.c` stores a 0xAARRGGBB buffer
per image and implements `draw` with replicated sources, masks and
premultiplied alpha, plus `loadimage`/`unloadimage` for GREY1, RGB24, XRGB32
and RGBA32. It still draws no lines, polygons or text. **So `XGetImage` is
a real oracle headless**, which earlier sections could not have: the fill
styles were "unmeasured" for want of exactly this. **I7 and I8 now read a
2x1 stipple back**: FillStippled puts the foreground where the bit is 1 and
leaves the window alone where it is 0, and FillOpaqueStippled puts the
background there. Both passed first time; FillTiled is still unread.

`xshim-test` I1-I6 and K1-K5 give 0 failures, and all other sections still
pass. **The control is clipping switched off** (no child, sibling or GC
subtraction), and it gives **4 failures**: K1, K3, K4 and K5, with K1
printing the child's pixel as `ff0000`, the parent's fill. K2
(`IncludeInferiors`) passes either way, as it should.

### LLP64

- **`Actions.c` lost every pointer-sized resource.** Its `set-values()` and
  `convert()` actions keyed their 8-byte slot on `LONG64`, i.e. on `long`
  being 8 bytes. That is rightly undefined under kencc while a pointer is 8,
  so every String resource fell to `bad resource size`. The slot is an
  `XtArgVal` now (`long long`) and is unguarded.
- **The other 39 `conversion of pointer to shorter integer` sites are read
  and benign**: small integers in `XtPointer`s, the `(Window)w` context keys
  (unique while the heap is below 4 GB, as Xt's own), and comparators over
  XIDs.
- **EditresCom.c's `LONG64` arms stay off.** They encode widget ids for the
  editres wire protocol, which needs an external editres client that does
  not exist here. Recorded, not fixed.

### Two kencc front-end bugs Xaw found (`sys/lib/tests/condvoid-test.c`)

Both are in `docs/notes/kencc.md`: `c ? (void *)a : (char *)b` typed
`char *`, and a declared `visible`/`hidden` swallowed in expressions.

### Host harness

`hdl2.c` (scratch) extends the earlier libdraw stand-in:
- **`openfont` reads the font file's header**, so the XLFD path runs for real
  against a fake `/lib/font/bit` (`$XS_FONTROOT`).
- **The script comes from `$XS_SCRIPT`.**
- **An exhausted script exits 3**, so an idle program is a result and not a
  timeout.

Two faults of its own, worth knowing:
- **`xs_xlfd.c` must be compiled with the HOST's headers.** Built against
  APE's `<dirent.h>` and linked against glibc's `readdir`, the catalogue came
  back empty and every font failed. *An empty catalogue is the harness until
  shown otherwise.*
- **Its `stringn` printed n BYTES where libdraw's n is RUNES**, so correct
  multibyte drawing printed as garbage.

## Motif (libXm 2.3.8) on Xt and xshim (runs on 9front)

**Motif runs on xshim, headless on the build host.** `sys/src/ape/demo/xmdemo`
is an `XmMainWindow` with a menu bar (File > Quit), a label, two push buttons,
a radio box, a `XmTextField` and a horizontal `XmScale`. Under the host
harness a scripted run clicks, toggles, types and drags, and gets the right
callback for each: `label: count 1`, `count 2`, `toggle large: set`,
`label: type hereXY`, `scale: 10`, `scale: 20`, then `quit` from the menu,
exit 0. **`scale: 20` is flaky** -- missing in 4 of 6 runs, at this commit
as well as later ones -- because XmScale's auto-repeat timer races the
scripted button release; every other callback is steady. *Sound for Motif's and Xt's logic; VOID for real drawing, fonts and
timing*, the same bargain as Xaw.

- **Import**: `sys/src/external/motif` holds `lib/Xm` (all of it but the
  `Makefile.in`s), `config/util/makestrs.c`, `include/config.h.in`, and the
  licence and notes. sha256 of the tarball `859b7236…ebce7`.
  `XmStrDefs.c` and `XmStrDefs{,22,23,I}.h` are GENERATED by makestrs and
  committed. **They were made with the tree's own Xt `makestrs`**, not the
  tarball's, which is the same program. `Xm.h` is `Xm.h.in` copied, since
  nothing in it is substituted.
- **206 sources, all compile under the host kencc** (`6c -J -p
  -D__STDC__=1`, i.e. pcc's flags) and under gcc. The list is upstream's
  `libXm_la_SOURCES` minus `PrintS.c` (X Print), `EditresCom.c` (libXmu's
  editres), and `Jpeg.c`/`Png.c`. *The kencc harness first lacked
  `-D__STDC__=1`, so Motif compiled its `_NO_PROTO` K&R arms*, with every
  prototype missing and none of the warnings saying so. pcc passes it, so
  that was an instrument fault and not a port one.
- **`config.h` is hand-answered** (`sys/src/ape/lib/xm/config.h`): no Xft,
  Xrender, Xp, JPEG, PNG, Xmu, threads or themes. `vfork` is `fork`.
- **Headers**: 222 public headers (`xm_HEADERS` with `SLIDE_HDRS` and
  `EXTRA_HDRS` expanded, plus `Xm.h`) are installed in `sys/include/ape/Xm`.
  **`Xm.h` carries the `#pragma lib`**, because every other public header
  includes it.
- **VendorShell**: Motif's `VendorS.c` defines `vendorShellClassRec` and
  replaces Xt's, by the `libXtvendor.a` arrangement Xaw already relies on.
- **mkfiles**: `sys/src/ape/lib/xm` and `sys/src/ape/demo/xmdemo`, both out
  of the default build. Build order: `lib/xshim`, `xt`, `xtvendor`, `xm`,
  then `demo/xmdemo`. Motif does not need Xmu.

### Patches to the import

- `ColorObj.c` included `<X11/Xlibint.h>` for one function,
  `XESetCloseDisplay`. xshim's `Display` is its own and installs no
  Xlibint, so the declaration is written out as libX11 has it.
- `XpmI.h`'s non-SYSV arm included only `<strings.h>`, which declares no
  `strcpy`/`strlen` in APE. `<string.h>` now comes first.
- **`TextIn.c` passed `(String *) NULL` as `RingBell`'s `Cardinal *`**, six
  times. That is upstream's bug, harmless on gcc and a type error on kencc.
- **`XmStringI.h`'s `_XmEntryLeftSet`/`_XmEntryRightSet` cast an entry
  POINTER through `(long)`**, which is 32 bits under kencc. A heap address
  above 2 GB would come back sign-extended and above 4 GB truncated. They
  cast straight to `XtPointer` now. This is the one real truncation among
  the 167 `conversion of pointer to shorter integer` sites. The rest are
  small integers in `XtPointer`s, `XmAS_IS` sentinels (`ListIsList`
  compares the low 32 bits against 255, which no aligned pointer has),
  hashes and comparators, and the `(Window)widget` XContext keys. *Those keys
  are unique while the heap is below 4 GB*, which is the same bargain Xt and
  Xaw already strike.

### What Motif found in xshim and libap (`xshim-test` M1–M8)

**Each M case fails against the code before it**, and three of the fixes
were checked by breaking them again, one at a time: closing on the first
`XCloseDisplay` fails exactly M2, absolute root coordinates fail exactly M3,
and a zero property time fails exactly M8.

- **`XCloseDisplay` closed the only display on the first call.** Motif's
  `DragBS.c` opens a second connection, makes its drag window and closes it.
  Every event afterwards carried a nil display, and Xt failed with
  `Couldn't find per display information`. Opens are counted now, and only
  the last close closes.
- **`x_root`/`y_root` were SCREEN coordinates.** X's root window is rio's
  window, so the root coordinates are relative to it. Motif's
  `_XmGetPointVisibility` compares them with `XtTranslateCoords`, decided
  every click was outside its button, and nothing activated. Events and
  `XQueryPointer` use `xs_win_rel(xs_win_root(), …)` now.
- **Every event's time was 0.** `_XmIsEventUnique` treats an event with the
  same serial and time as the last as a duplicate, so a menu item ignored
  the click that should select it. Times are now milliseconds from `nsec()`,
  starting at 1 and never decreasing: input events take the time they were
  read, and a PropertyNotify takes the time of the change.
- **Masked event calls were missing**: `XMaskEvent`, `XWindowEvent`,
  `XCheckMaskEvent` and `XCheckWindowEvent`. They use libX11's
  event-to-mask table, so a ClientMessage or a selection event is never
  selected by any mask (M6).
- **Added**: `XKeysymToKeycode`, plus `XKeycodeToKeysym` and
  `XLookupKeysym`. The last two were declared by `Xlib.h` and defined
  nowhere, the declared-only state again, and M7's first link found it. Also
  added: the screen accessors, `XQueryBestCursor`, `XStoreColor`, the
  colormap-window property pair, `XTextExtents{,16}`, `XmbResetIC`, the
  output-method/context value calls (left to right only),
  `XEqualRegion` (bounding boxes, in `xs_xlib.c` so that Tk's
  `xs_region.o` is untouched), and `XAllowEvents`.
- **libap had no `rindex`**. It is BSD's `strrchr` and is now in
  `<string.h>`. The bare word occurs in `external/` only as an ocaml struct
  member, which a function declaration does not collide with.
- **`<X11/bitmaps/gray>`** (the 2x2 xbm) was missing. `I18List.c` and
  `IconButton.c` include it.

**Tk was untouched by this round**: it then pulled only `xs_atom.o`,
`xs_clip.o`, `xs_gc.o` and `xs_region.o`, and none of those changed. *That
stopped being true with the next section*, where Tk moved onto all of
xshim.

### First 9front run: a libap crash, not an xshim one

xmdemo died with `fault read addr=0x7900000000` and `acid`'s
`src(pc)` put it at `lib/ap/multibyte/wcsrtombs.c:19`, `**ws`. The
fault was one layer down: libap's `wcstombs` was
`wcsrtombs(s, (const wchar_t **)ws, n, 0)` -- the STRING cast to a
pointer-to-pointer, where `mbstowcs` beside it correctly passes `&s` --
so the first two wide characters were read as an address. **Every
`wcstombs` call faulted, length queries included**, and nothing had
called it before. *The host harness could not have seen it for a
reason that has nothing to do with LLP64*: Motif's TextField keeps its
value as wide characters only when `MB_CUR_MAX > 1`, and the harness
ran in the C locale while `apexp-sh` sets `C.UTF-8`. **The fault
address looked like the LLP64 shape and was not** -- it is two `wchar_t`
read as one pointer. `sys/lib/tests/wcstombs-test.c`, `_wcstombsmark`;
its control is the pre-fix file compiled on the host beside glibc's
`wcsrtombs`, which segfaults in section 0.

### The second 9front crash: a pointer stored into a 4-byte `Window`

With `wcstombs` fixed xmdemo died at `pc=0x0`, and the stack said why
rather than where: `*SP` held data, not a return address, so a function
had RETURNED to 0 -- its saved return address overwritten. The words
around SP, printed symbolically (`mem(*SP-0x80, "40a")`), named the
frames: `_XmInitTargetsTable` -> `GetAtomsTable` -> `SetMotifWindow` /
`CreateMotifWindow` / `GetMotifWindow`, all in `DragBS.c`. Both
`GetMotifWindow` and `SetMotifWindow` do

	Window motifWindow;
	XFindContext(dpy, root, ctx, (char **)&motifWindow);

`XFindContext` stores an `XPointer`, 8 bytes; `Window` is `unsigned long`,
8 on the LP64 systems Motif was written for and **4 under kencc**, so four
bytes of the frame past the variable are overwritten. ***The cast is what
hides it*** -- without it the call would not compile -- and the host
harness cannot see it, gcc's `long` being 8. `DataF.c` had the same shape
on a `static Pixmap` (overwriting the static after it rather than a
frame). All three read into an `XPointer` now and narrow afterwards.
`sys/lib/tests/ptrout-sweep.py` asks the question over the whole X stack
and GATES: 3 on the pre-fix files, 0 now. *Its first version reported
I18List.c against a `short value` two functions above the call*, so it
looks for the declaration only within the enclosing function.

**How the stack was read is the reusable part.** xmdemo takes over its
rio window's keyboard, so acid in the same window cannot be typed to after
`cont()`. Two windows: `echo hang > /proc/$pid/ctl; exec ./6.out` in one,
`acid <pid>` in the other. And in acid `SP` is the register's SAVED
LOCATION, so the stack is `mem(*SP, ...)`, not `mem(SP, ...)` -- the
latter prints SP, SS and the FPU control word `0x37f`.

### First working run on 9front

**xmdemo runs on 9front** with both fixes in: Count activates
(`label: count 1`), the text field takes typing and scrolls, Copy puts its
text in the label (`label: type here`), the scale drags and reports
(`scale: 57`), and the radio box calls back. So the root-coordinate and
timestamp rules hold on the real thing, not only in the harness.
File > Quit posts and exits, and the radio box is ONE-OF-MANY:
selecting `large` printed `small: unset` then `large: set`, and back
again, in that order. *Its first screenshot showed `small: set` twice*,
which had been left unread rather than taken as a fault, because which
button was pressed is not in the log.

**The diamonds ARE filled, measured in the harness**: `fillpoly` is
reached for both, white for the unset one and `#cccccc` (the select
colour) for the set one, which is also drawn SUNKEN (dark edge on top).
It reads as unfilled on 9front because the indicator is about eleven
pixels across and the select colour Motif derives from a light-grey
background is itself a light grey. *The harness had stubbed `fillpoly`
and `line` as no-ops*, so until they logged, "is the fill drawn" had no
answer there. ***And the clipped left edge was RIO, not xshim, measured***:
`mdemo:` for `xmdemo:` on 9front, while the harness -- with the clip
rectangle now logged beside every text draw -- put every label inside its
own clip. xmdemo prints each callback to stdout, which is the same rio
window it draws in, and rio writing a line repaints its own text frame,
the ~12-pixel scroll bar strip included, over the left of the widgets.
`./6.out >/tmp/xmdemo.log` gives an intact window. *A demo that reports
to the console it draws in corrupts its own picture*; the demo's header
says to redirect.

***AND TYPING SHOWED UP LATE BECAUSE NOTHING EVER FLUSHED.*** On 9front
characters appeared in xmdemo's text field after a delay, so a key was
pressed again and came out twice (`tTesst typping`). Real Xlib flushes its
output buffer in `XPending`, in `XNextEvent` when it is about to block, and
in `XEventsQueued(..., QueuedAfterFlush)` -- and that last one is the ONLY
flush an Xt program makes before it waits (`NextEvent.c`'s
`XtAppNextEvent`). xshim's three did not flush at all, under a comment
saying `QueuedAfterFlush` was "the same here", so a keystroke's echo sat in
libdraw's buffer until it filled or something else wrote. Now `flushout()`
runs `flushimage` in all three, and only when libdraw HAS buffered drawing,
since Xt asks after every wakeup. **Measured on the host by an A/B over
`event.c`**: two scripted keys into the text field give a `flush` straight
after each echo with the fix and **no flush anywhere in the run** without
it. *The harness could not see this before*: its `flushimage` was a silent
stub and its display had no buffer, so it now marks the buffer dirty on
every draw and logs each flush. **Confirmed on 9front**: after the rebuild xmdemo
answers keys at once. Tk was never affected, its notifier calling
`XFlush` itself; Xaw demos were, by the same route. **Also found**: the
harness's prebuilt xshim objects were stale (`xs_emask` undefined at link),
so a host result is only current after `shimgcc.sh` rebuilds them all.

## Tk on its stock UNIX backend (on 9front: 102 failures against 177)

**Tk no longer has a Plan 9 backend of its own.** `sys/src/external/tk/plan9`
and `tk/xlib` are deleted (about 21000 lines), and `sys/src/ape/lib/tk`
builds upstream's object list from `unix/Makefile.in` -- 76 generic, 30
ttk and 24 `unix/` objects, `FONT_OBJS=tkUnixFont` (core fonts, no Xft) --
over xshim, the same Xlib Xaw and Motif use. `PLAN9` is no longer defined
for Tk, and the five vendored files that had `PLAN9` arms
(`tkUnixDraw.c`, `tkUnixFocus.c`, `tkUnixMenu.c`, `tkIcu.c`,
`tkWindow.c`) are upstream's again. *The old backend kept its own window
table, event ring and mouse/keyboard reader beside xshim's, and defined
102 X functions a second time*, so deleting `xlib/` alone was never
possible: xshim's functions did not know Tk's windows.

- **Why this route and not swapping pieces one at a time**: 23 of the 26
  `unix/` files compiled against xshim's headers on the first try. The
  other three wanted `<X11/XKBlib.h>`, which is new and small
  (`XkbOpenDisplay` answers "no Xkb", so Tk takes its core-keyboard arm,
  and `XkbKeycodeToKeysym` is `XKeycodeToKeysym`).
- **Build files**: `lib/tk/mkfile` rewritten, `lib/tk/tkUuid.h` (upstream
  generates it from the git id; a fixed string here), `tkConfig.h`,
  `tkConfig.sh.proto`, and `cmd/wish/mkfile`. `libtk.a` names
  `libxshim.a` by `#pragma lib`, so `wish` and `tktest` link as before.
- **`<fdset_generic.h>`** gained `fd_mask` and `NFDBITS`, which
  `tkUnixEvent.c` uses for its connection-number select.

### What the stock backend found in xshim (`xshim-test` T1–T11)

**T7–T11 each had their fix broken again on purpose, one edit at a
time, and exactly their own case failed**: the key map, the vanish
crossing, the two-byte font struct, `per_char`, `pointercheck`,
`xs_xerror`, host access and CreateNotify, eight controls.

- **T1, display names.** `XOpenDisplay` answered any name. Tk's `send`
  and `-screen` open a *second* display by name and expect a name that is
  not this display to fail. `:0`, `:0.0` and `unix:0` are this display,
  anything else is refused.
- **T2, serials.** A `ConfigureNotify` caused by a call carried a serial
  below the `NextRequest` taken before the call, and Tk tells an old
  event from a new one by exactly that comparison.
  `xs_serial` is `++request` now.
- **T3/T4, focus.** There were no FocusIn/FocusOut events at all. They
  are generated lazily from `flushexpose()` by X's algorithm (Nonlinear
  between top-levels, Inferior/Ancestor up and down a tree).
- **T5, VisibilityNotify**, when a window and its mapped children become
  viewable, and not before. Tk's `tkwait visibility` is that event.
- **T6, GraphicsExpose/NoExpose** after `XCopyArea`/`XCopyPlane`: a copy
  wholly inside the source is one NoExpose, a copy reaching off its edge
  a GraphicsExpose for the rows with no source. Tk's text and canvas
  scroll by copying and then wait for exactly these.
- **T7, capitals.** Keycodes `'A'`–`'Z'` were also mapped, in column 0,
  so a generated `<Key-H>` found keycode 72, and Tk's case rule
  lowercased it to `h`. The capitals are empty now and a capital is its
  lowercase letter's keycode in the shifted column, which is what a real
  server's map looks like.
- **T8, crossings with no motion.** When the window under the pointer is
  unmapped or destroyed, X sends the crossing events (`xs_event_vanish`,
  run after the UnmapNotify, with the vanishing window's own events
  suppressed); a window MAPPED under a still pointer gets an Enter and
  its parent a Leave Inferior (`pointercheck()` beside `focuscheck()`);
  and `XWarpPointer` crosses. `event.test` went from 23 failures to 0.
- **T9, every font measured as 0 wide.** Fonts were listed under an
  `iso10646-1` name only, and loaded as a one-byte struct with no
  `per_char`, so Tk's `tkUnixFont.c` -- which measures from `per_char` --
  got 0 for every character. Every font is now listed twice: the
  `iso8859-1` name is one byte with a 256-entry `per_char` (0 for C0 and
  C1), the `iso10646-1` name is two bytes (`max_byte1` 255) with none.
  The aliases (`fixed` …) and the FONT property resolve to the one-byte
  form, **because Motif draws any font whose `max_byte1` is not 0 with
  `XDrawString16`**, so a two-byte default would garble every Motif label.
  A charset in a LISTING pattern is honoured; resolving a name still
  ignores it. And a literal family lists the alias family it would load
  (`-*-helvetica-*` lists lucidasans), so Tk's font matching stopped
  falling back to `fixed`. `entry.test` and `spinbox.test` went from 22
  failures each to 0.
- **T10, protocol errors and host access.** xshim raised no X errors at
  all. `xs_xerror(code, major, resource)` builds an `XErrorEvent` with a
  proper serial and calls the installed handler (none installed: dropped);
  `XChangeProperty` on a window that does not exist is the first user,
  BadWindow -- it is how Tk's `send` learns an interpreter's window is
  gone. `XListHosts` said access control was OFF, and Tk's `ServerSecure`
  then refused every `send`; it answers ON with no hosts, which is the
  truth: the "server" is inside the process and no other client can
  connect.
- **T11, CreateNotify** to a parent selecting SubstructureNotify. Tk's
  embedding finds its container's wrapper by it, so without it every
  embedded toplevel stayed 1x1.
- **Also**: the cursor font (`XCreateFontCursor`'s font name is an alias
  now), `XCopyGC`, `XKeycodeToKeysym`'s Xkb twins, and `QLength` kept in
  step with the event queue.

### Harness

The headless harness gained `XS_SCREEN=WxH` (default 400x300; the Tk suite
wants 1400x1000, since `wm.test` places windows past 400) and
`XS_QUIET`. **`xs_xlfd.c` must be compiled with the HOST headers after
every `shimgcc.sh` run**, as above, or the catalogue is empty and every
font is the stub -- which this round's first suite run measured as 122
failures before the cause was seen.

### Tk's suite, headless on the host

Every file in its own `tktest`, 240 s each, at 1400x1000: **97 files,
all exit 0, `Total 10010 Passed 9062 Skipped 866 Failed 82`.** By name
against the retired backend's 177: **60 are in both, 117 are gone, and 22
are new** -- and every new one is classified, none of them a Tk bug:

- **cross-process (12)**: `send-8.1`, `8.18`, `8.19`, `10.18`, `10.19`,
  `12.2`, and `focus-1.1`/`1.3`/`1.12`/`3.5`/`3.6`/`5.1`'s focus of a
  child process (part). They use `childTkProcess`, and xshim's server is
  inside the process.
- **window manager (6)**: `wm-stackorder-5.2`, `wm-transient-4.1`/`8.1`,
  `unixWm-51.7`/`51.9`/`53.2`.
- **harness (4)**: `canvas-23.1`/`23.3` read drawn pixels back, which the
  host harness does not draw; `font-44.1`/`44.2` want a second size of
  `times`, which its catalogue has not got.

*Read the 117 with care*: some were the old backend's bugs, and some may
only pass because the harness answers questions a real display would
answer differently (it draws nothing). The 9front run is the measurement.
`Total` is 17 lower than the 9front baseline's 10027, uninvestigated --
**so compare by name, not by count**, as the rule above already says.

Getting here took three runs: 122 failures with an empty font catalogue
(the host-header rule), 109 with fonts but before the crossing, `send`
and CreateNotify fixes, 82 after.

**The 9front baseline has to be re-measured**, and compared by NAME
against `docs/notes/tk-baseline-failing.txt` (177, the retired backend).
The host numbers are not that baseline: the harness draws nothing, has
one size of `times`, and runs every file in its own process.

### On 9front: runs 6, 7 and 8

**`Total 9416 Passed 8031 Skipped 1357 Failed 28`, twice, failing names
identical** (`tmp/tk-runall-xshim6.out`, `-xshim7.out`). Against the
retired backend's 177 that looks like a large win and is **not yet
comparable**: 611 fewer tests ran than the 10027 baseline, because
**12 files ended in `Test file error`** -- and they are ONE failure.

`bell.test` is first and starts a child `tktest`; the child died, the
file aborted with Tk's `testutils` "child" domain still imported, and
every later file importing it answered `domain "child" was already
imported` (`clipboard`, `focus`, `safePrimarySelection`, `select`,
`send`, `systray`, `unixEmbed`, `unixSelect`, `winSend`; `visual` the
same for "colors"). *Eleven file errors that read as eleven bugs and are
a cascade from the first.*

**Why the child died is two faults, and run 7 measured the first fix
failing.** rio lets one process per window open `/dev/mouse`. xshim's
`inputmask()` already fell back to keyboard-only events for a process
that cannot -- and run 7 printed its notice and then, on the next line,
`draw: einit: can't open mouse` anyway: **libdraw's `einit` opened the
mouse UNCONDITIONALLY**, whatever event mask it was given, so the
fallback could never have worked. `sys/src/ape/lib/draw/event.c` opens
it only for `Emouse` now; `mousefd` -1 makes `emoveto`'s write and
`ereadmouse`'s read fail quietly, and nothing else reads it. *The
fallback was tested on the host, where `einit` is a stub.* And the
notice itself was the second fault: **Tcl's `exec` reads ANY stderr
output as failure**, and the child's results came back as
`1 {xshim: no mouse for this process ...`, so it prints only under
`XS_VERBOSE` now.

***AND RUN 8 MEASURED THE NEXT LOCK, ONE DEVICE OVER***: identical
totals, the same twelve file errors, and the child now says `draw:
events: can't open consctl: file in use: '/dev/consctl'`. **The mouse
fix worked** -- the message moved -- and `/dev/consctl` is rio's
one-per-window too, held by the parent that put the window in raw mode.
*A keyboard-only fallback was the wrong shape*: a second process in a
window owns no input in it at all. `inputmask()` answers 0 now, and
`waitevent` sleeps rather than spinning on `eread(0)`, which returns at
once. **The harness cannot test that path**: its `ecanread`/`eread`
stand-ins ignore the mask, so it only shows that a normal process still
gets its events (it does; `xshim-test` 0).

**Next run is the first that can be compared**: it should run the 611
tests and end with no `Test file error`. The tests that genuinely need a
second process with a mouse (or `send` between them) will fail, and
then the comparison by name against `tk-baseline-failing.txt` is the
measurement. Rebuild order: `lib/draw`, `lib/xshim`, then RELINK
`tktest` (`cmd/wish`), since a library change does not reach a built
binary.

### On 9front: run 9, the first comparable one

**`Total 10027 Passed 9070 Skipped 855 Failed 102`**
(`tmp/tk-runall-xshim9.out`), every file run, **no `Test file
error`**. `Total` is the retired backend's to the digit, so the two
are the same population and the comparison by name is valid: **80
failures shared, 97 fixed, 22 new**. The 102 names are
`docs/notes/tk-xshim-baseline-failing.txt`, the baseline from here on.

***The 22 new are EXACTLY the 22 the headless host run predicted***,
name for name: `send` 6 and `focus` 6 (cross-process -- xshim's
"server" lives inside each process, so nothing is shared between two
`tktest`s), `unixWm-51.7/51.9/53.2`, `wm-transient-4.1/8.1` and
`wm-stackorder-5.2` (window-manager behaviour xshim does not model),
and `canvas-23.1/23.3`, `font-44.1/44.2`. *The last four were filed on
the host as harness artefacts, since its libdraw draws nothing* -- 9front
really draws and they fail anyway, so they are real and unread.

The 80 shared are mostly the same two limits: `select` 23, `unixEmbed`
18, `unixSelect` 14, `focus` 10, `unixWm` 5, `clipboard` 4, and six
singletons (`wm-colormapwindows`, `winWm`, `textDisp`, `text`,
`pkgconfig`, `filebox`).

**`canvas-23.1`/`23.3` are FIXED; `font-44.1`/`44.2` are a platform
limit.** The canvas pair was xshim's `XDrawRectangle`: X's outline of
(x, y, w, h) runs THROUGH (x, y) and (x+w, y+h), so a thin one covers
w+1 by h+1 pixels and `w == 0` is a vertical line -- xshim drew w by h
and returned early on a zero side, so Tk's one-pixel-wide rectangle
vanished from `.c image`. It now draws X's shape, line width included
(an outer box less an inner one, which is what a mitred wide line
round a rectangle is). Host: `canvas.test` 2 failures -> 0, and
`canvRect`, `canvText`, `frame`, `entry`, `button`, `listbox` and
`text` identical before and after. **The font pair is the font SET**:
Tk reports a font's size from its XLFD pixel field, and xshim offered
only libdraw's bitmap fonts, each at the sizes on disk -- so `{times
-13}` at `tk scaling 0.5` came back as the nearest one (14 px, so 28
pt where 26 is wanted). A real X server passes because it has
SCALABLE fonts (pixel size 0 in the name). *Not faked*: echoing the
requested size would have passed with 14-pixel glyphs behind it.

### Scalable fonts through fontsrv

**xshim now offers every font fontsrv serves as an X scalable font**
(`xs_xlfd.c`; `$XS_FONTSRV`, default `/mnt/font`, `off` disables).
Listed with pixel and point size 0; a name asking for N pixels opens
`/mnt/font/<font>/<N>a/font`, which fontsrv renders at exactly N, and
the FONT property then carries N -- *honestly*, since the glyphs are
that size. The family is the fontsrv name lower-cased with its style
suffix and punctuation removed (`DejaVuSerif-BoldItalic.ttf` is
dejavuserif, bold, italic). **Two rules decide which font a client
gets**:
- **An exact bitmap still wins**, as it does in Tk's own scoring: a
  family's alias chain is walked and a bitmap of the requested size is
  taken at once; otherwise the first SCALABLE family in the chain is,
  and only without one does the nearest bitmap answer. The alias
  chains gained the common TrueType names (DejaVu, Liberation, Noto,
  Go) for that reason.
- ***A scalable font reached through an alias is LISTED AND REPORTED
  UNDER THE FAMILY ASKED FOR***, as an X server's `fonts.alias` entry
  is. The first version listed it as itself and Tk then chose an
  18-pixel bitmap `times` over an exact `dejavuserif`, because Tk
  penalises a family mismatch (9000) far above any size difference --
  *font-44 kept failing with fontsrv present*, and `font actual
  {times ...} -family` would have said dejavuserif (`font-40.5`,
  `45.3`). Bitmap aliases keep their own names, as before.

**Measured on the host only** (9front not yet), against a FAKE fontsrv
directory whose font files carry only a size header:
`sys/lib/tests/fontsrv-xcheck.sh` links the real `xs_xlfd.c`, 11
cases, 0 failures, and **its control is the same binary with
`XS_FONTSRV=off`**, where the cases needing fontsrv must come out the
old way (times 13 -> the 14-pixel bitmap) -- also 0. In the headless
Tk harness `font.test` goes **2 -> 0** with the fake fontsrv, and
`unixFont`, `text`, `entry`, `canvText`, `listbox`, `button`, `menu`,
`fontchooser` and `message` are unchanged or better. ***`textDisp`
goes 1 -> 3 and that is newly MEASURED, not newly broken***: its
`haveBigFontTwiceLargerThanTextFont` constraint now holds, so 17
skipped tests run, and the two that fail (`9.8`/`9.9`, `2.15` where
`2.1[678]` is wanted) depend on real glyph widths the fake fontsrv
does not have. *Only 9front, with real fonts, can answer them.*

### fontsrv for every APExp session

**`apexp-sh` starts its own fontsrv**, so xshim's scalable fonts do not
depend on whether the machine runs one. The pieces:

- **Fonts in the tree**: `sys/lib/fonts` gains NotoSans Bold/Italic,
  NotoSerif Regular/Bold/Italic and NotoSansMono Regular/Bold (from
  `notofonts.github.io`, hinted TTF, 4.5MB) beside the NotoSans-Regular
  already there, with `OFL.txt`. Noto because `notosans`, `notoserif`
  and `notosansmono` were already in xshim's helvetica/times/courier
  alias chains.
- **`sys/lib/fonts/fontsrv.map`** names them. The first word is the
  `/mnt/font` directory name, and xshim derives family and style from
  it, so `NotoSans-Bold` is helvetica bold.
- **fontsrv `-f map`**: the map was hardcoded to `/sys/lib/fontsrv.map`.
  A RELATIVE font path in a map is now taken relative to the map's own
  directory, so the tree's map needs no absolute path and works wherever
  the tree is checked out.
- **fontsrv `-s ''` posts nothing.** apexp-sh mounts it at `/mnt/font`
  inside the namespace `rfork en` already made private, so the session
  sees APExp's fonts and the rest of the system sees its own (or none).
  Posting would have collided with a system `/srv/font` and left an
  entry behind; unposted, the server goes away with the session.
- **`$cputype/bin/fontsrv` by path**, because stock 9front's fontsrv has
  no `-f` and would answer with its usage.

`fontsrv-xcheck.sh` has a third mode, **`noto`**, whose fake fontsrv
holds exactly the names in the map -- **read out of the map, not
transcribed** -- and asks where helvetica, times and courier land, plain,
bold and italic: 9 cases, 0 failures. Its control renames two map
entries and fires 3. *One of its first cases was wrong*: courier at 13
answered the `pelm` 13 bitmap, which is the rule working (an exact
bitmap beats fontsrv), so the case asks for 15. ***CONFIRMED ON 9front***: a fresh `apexp-sh` and `ls /mnt/font` list
all eight map names, so fontsrv built with `-f`, the relative paths
resolved, and the empty `-s` mounted without posting. *Whether xshim
then draws with them is the next question* (a relinked `tktest` or
xmdemo). Before that run: **fontsrv's two changes are not compiled here** (no native
headers on the host); `mappath` was checked standalone with gcc.


### On 9front: run 11, the first with fontsrv

`Total 10027 Passed 9064 Skipped 853 Failed 110` against run 10's 100.
By name: **`font-44.1`/`44.2` FIXED** -- the scalable fonts work on
9front -- and **12 new**: `font-38.5`/`38.6`/`40.2`, `frame-12.3`,
`scale-8.8`/`8.9`, `textDisp-9.2`/`9.8`/`9.9`, `textTag-16.2`/`16.6`/`16.7`.

***THE FIRST THREE NAME THE BUG: `font actual *-times-xyz-...` ANSWERED
`lucida`.*** Tk lists `-*-times-*`, is shown the scalable face under the
name `times` (see `renamed`), picks it at the size it wants and LOADS
`-plan9-times-...--12-...` -- and `fromxlfd` then walked the alias list
`times, lucida, ...` and returned lucida's EXACT 12 bitmap, because "an
exact bitmap beats a scalable font" was applied to ANY family in the
list. So the list offered one family and the load gave another. The same
walk made **courier 10 answer `fixed`/`pelm` and courier 20 the mono
face** -- two families for one Tk font across `font configure -size`,
which is `frame-12.3`'s shape. *The host harness has no `lucida`
bitmaps, so it could not show it*; `fontsrv-xcheck`'s `N6` had already
met the courier half and was moved to 15 as "the rule working".

**Fixed**: an exact bitmap wins only when it is the ASKED-FOR family
itself; another family's exact bitmap -- even the first the catalogue
has -- comes after a scalable face. Without fontsrv nothing changes.
`fontsrv-xcheck.sh` gains a lucida 12 bitmap and **N10** (times 12 is
NotoSerif) and **N11** (courier 13 is NotoSansMono): the old code fails
**both**, the first version of the fix failed N11 (pelm was the FIRST
family the catalogue had, which the first version still trusted). Host
regression over 13 font-heavy Tk files, with and without a fake fontsrv
holding the map's names: **identical failing names before and after**.

**The other nine are NOT explained.** `scale-8.8` (`identify` answers
`{}` at every point), `textDisp-9.2` (`2.15` where `2.1[678]` is
allowed) and the `textTag-16.x` pick tests depend on real Noto METRICS,
which the host's fake fonts do not have; all pass headless. Some may be
the same family split (Tk's default font is helvetica, and lucidasans
had exact bitmaps), some the tests' tolerances being tuned to X's fonts.
**Run 12 decides**, and the baseline stays at run 10's 100 until then.

### On 9front: run 12, and the fix for run 11 withdrawn

`Total 10027 Passed 9038 Skipped 853 Failed 136`. The three font-family
tests passed (and `textTag-16.2`/`16.6`/`16.7`), and **32 new failures
came with them**: 16 `textWind`, 12 `textDisp`, `font-10.9`,
`unixfont-8.5`, `frame-14.1`, `fontchooser-4.2`. ***That was the fix's
own reach***: an alias family's exact bitmap no longer beating a
scalable face moved **TkDefaultFont (helvetica -12) and TkFixedFont
(courier -12) off the lucidasans/pelm bitmaps onto Noto**, and the text
tests' expected pixel positions are tuned to the bitmaps --
`textWind-1.4` answers `+29` for `+28`, `textDisp-3.1` a line height of
26 for 24. *The fix moved every program's default font to answer three
tests about a reported NAME.*

**So it is withdrawn, and the name is fixed where the name is**: the
exact alias bitmap wins again, and `xs_fontxlfd` now names any font
reached through the alias table for the family ASKED FOR, bitmap as
well as scalable -- which is what an X server's font alias does, and
all Tk reads the family back from. `times` at 12 is lucida's bitmap
called `-plan9-times-...`. `fontsrv-xcheck` N10-N14 check both halves,
and **each of the two earlier versions fails exactly two of them** --
the original the NAMING (N11, N13), run 12's the CHOICE (N10, N12).

***AND NAMING THE FONT FOR ITS ALIAS BROKE THE FONT CHOOSER, ON THE
HOST, BEFORE THE VM SAW IT.*** `fontchooser-4.2`/`4.3`/`4.4` failed
headless with the fake fontsrv: `tk::fontchooser::Configure -font
TkDefaultFont` reads the family back (`helvetica` now) and selects it in
a listbox filled from `font families`, which is `XListFonts("*")` --
and that listed only NATIVE names, so `helvetica` was in no list and OK
applied nothing. *Run 12's version had already shown it on 9front*
(`fontchooser-4.2` is in its list) for the scalable face it renamed.
**An X server lists its alias families**, so a wildcard-family pattern
now lists each X alias family under its own name too (`aliasnames`),
offering exactly what `aliased()` shows for a literal one; a family the
catalogue holds natively is skipped. `fontsrv-xcheck` N15/N16, which
fail with that one call removed.

**`unixfont-8.5`/`font-10.9` are worth keeping in mind**: under run 12
`font metrics TkFixedFont -fixed` answered 0 for Noto Sans Mono, i.e.
Tk's `per_char` scan found two different non-zero widths in a monospaced
face served by fontsrv. With the bitmaps back TkFixedFont no longer
reaches it; a program asking for courier at a size with no bitmap still
does. Unmeasured: which characters differ.

**Expected for run 13**: run 11's list less `font-38.5`/`38.6`/`40.2`,
about 107. The `scale-8.x`/`textDisp-9.x`/`textTag-16.x` set comes back
because they ask for sizes no bitmap has (bigger, bold) and get Noto,
which is the feature `font-44.x` needs; they measure metrics, not a bug.

### On 9front: run 13, and fontsrv's leading

`Total 10027 Passed 9067 Skipped 853 Failed 107`, every file ran.
**The prediction held to the name**: run 11's list less
`font-38.5`/`38.6`/`40.2`, nothing new, every one of run 12's 32 text
regressions gone. Against run 10 (100) it is `font-44.1`/`44.2` fixed
and ten new, and the ten are now the baseline file's subject
(`tk-xshim-baseline-failing.txt` is run 13's 107).

**The ten have one cause, and it is not Tk's tolerance.** Each asks for
a size only Noto has -- `{Helvetica -24}`, `{Helvetica -12 bold}`,
courier 20 -- and APExp's fontsrv writes every `.font` file's height
as `(ascender - descender) * 1.35` (`freetype.c:77`, inherited), the
extra 35% going into the ascent. The SUBFONTS are drawn at the true
ascender/descender (`mksubfont`), so it is pure leading: right for
Plan 9's own text, where libdraw spaces lines by the font height, and
wrong for an X client, which reads a font's ascent and descent as the
face's and adds its own spacing. Noto Sans at 12/24/27px is 17/33/37
tall and 23/45/50 with the leading (computed from the TTFs' `hhea`).
***`frame-12.3` reads it to the pixel***: its result is
`(h2-h1) - (y2-y1)`, `h1` the 13px courier bitmap, and courier 20 at
27px is 50 with the leading -- **50 - 13 = 37, the exact failure**, with
`y2-y1` 0 because a label that tall cannot move the inner frame of a
40px `place`d box. Without the leading it is 37 tall and fits.

fontsrv takes **`-l leading`** now (default 1.35, so the system's own
use is unchanged; `fontsrv(4)` and its README say so) and `apexp-sh`'s
session fontsrv passes **`-l 1`**. *xshim does not undo the factor
itself*, deliberately: it would have to know which fontsrv served the
font, and stock 9front's is a different program.

**Not built here** -- fontsrv needs Plan 9's own `<libc.h>`, which this
host has not got -- and unmeasured on 9front. **Prediction for run
14**: `frame-12.3` passes; `scale-8.8`/`8.9` probably (true Noto Sans
Bold 12px is 17, X's helvetica 15, and `identify` at y=28 has some
slack); the three `textDisp-9.x` and three `textTag-16.x` are
uncertain, since true Noto at 24px is still 33 against X helvetica's
~28 and wider. **Refuted if** `frame-12.3` still fails, which would
mean the leading was not the cause or the session fontsrv was not the
one answering -- `ps | grep fontsrv` shows its arguments.

### On 9front: run 14, with `fontsrv -l 1`

`Total 10027 Passed 9069 Skipped 853 Failed 105`, every file ran.
Against run 13 **`scale-8.8`/`8.9` pass and nothing is new**; the
baseline file is run 14's 105.

**`frame-12.3` still fails, so its stated refutation condition FIRED --
and the number moved from 37 to 24, which is what says why.** 24 is
exactly courier 20 without the leading (37) less the 13px bitmap: the
leading WAS the cause of the 37, and `y2-y1` is still 0. The test's
arithmetic gives the second cause: `y1` was 15 with a 13px label, so
`y = linespace + 2`; at 37 the inner frame would start at 39 inside a
`place`d 40px box with a 2px border, leaving it **-1 pixels tall**, and
`tkPack.c:751` UNMAPS a content window whose height is `<= 0`, so its
`winfo y` never moves. X's courier at 20pt is about 1.1 em tall and
fits; Noto Sans Mono is 1.362 em by design and does not. *A metrics
test, then, but read to the pixel rather than assumed* -- and the
refutation condition was right to fire, since "the leading" was only
half of it.

**So the seven left beyond run 10 are all Noto's own proportions**:
`frame-12.3` (taller), three `textDisp-9.x` (wider: the wrap lands at
`2.15` where `2.1[678]` is allowed) and three `textTag-16.x` (a
24-pixel helvetica line, taller). None is xshim's or fontsrv's to
fix: they would pass with Adobe's metrics and fail with any other
face, which is why upstream already globs some of them.


## A window-manager policy: a top-level fills the rio window

**Before**, xshim had no window manager and a top-level got exactly the
size it asked for: xfile's `XFile.geometry: 480x320` sat in the corner of
the rio window and did not follow a rio resize, which repainted the root
and resized nothing. **Now** xshim answers as a one-window tiling manager
(`window.c`, `managed()`/`fill()`/`xs_wm_refill()`): a MANAGED window -- a
child of the root, not override-redirect, with no `WM_TRANSIENT_FOR` -- is
put at 0,0 and sized to the root, outer edge to outer edge, when it is
MAPPED, whenever the client configures it while mapped (the request is
refused and the `ConfigureNotify` reports what it has), and on every rio
resize (`eresized` in `display.c`). Clients learn it the way they learn
any manager's decision: Xt's `Shell.c` ConfigureNotify arm takes width and
height from any such event and resizes its child, and Tk's wrapper window
does the same. Popups (override-redirect) and dialogs (transient) keep
their own geometry. A user choice, "always fill" over an opt-in switch.

- **`xs_win` gained `override`**, APPENDED; `XChangeWindowAttributes`
  (and so `XCreateWindow`) stores `CWOverrideRedirect` now, where it was
  accepted and dropped. `XGetWindowAttributes` still reports `False`,
  because it reads the tree through `xs_winattrs` and nothing needs it.
- **`xshim-test` had eight top-levels whose cases depend on exact
  geometry** (pointer, crossing, focus); they are override-redirect now,
  through a `rootwin()` helper, which is what such a test does under any
  real manager. Section **W** checks the policy: W1 unmapped keeps its
  geometry, W2/W3 map fills and notifies, W4 a mapped resize is refused
  and notified, W5 transient and W6 override-redirect keep theirs, W7 a
  non-top-level is never managed.
- **Expected to move Tk's suite**: every Tk toplevel is managed now, so
  `wm geometry` and `winfo` tests that expect the requested size will see
  the rio window's. Re-measure against run 14 (105) by NAME.

### On 9front, with xfile: three faults

The policy worked in `xshim-test` and not in xfile: a small window in the
corner, a menu bar without texts and an empty file list; a rio resize mended
the first two. Seen in rio on the emulated 9front (`local-9front.md`,
Graphics), and all three were xshim's:

- **The event queue held 64 events and dropped the newest in silence.** Motif
  creates and maps some hundred windows before it reads its first event, so
  the `ConfigureNotify` that sizes the shell and the menu bar's Exposes were
  lost. The queue grows now (`qroom()` in `event.c`), and `XEventsQueued`
  reads at most 64 device events in one call, so that a fast mouse cannot keep
  it there. `Q2` queues 300.
- **`XGetGeometry` failed for a pixmap and wrote nothing.** xfile asks its icons
  how large they are and laid out the list from what was on the stack: the
  names were drawn at y=-10608. `Q1`.
- **A GC's pixmap clip mask was ignored**, so every icon had a black strip and
  the "up" arrow was a black square. `xs_maskdraw()` applies it in
  `XFillRectangle`, `XCopyArea` and `XPutImage` (`Q3`-`Q5`). **Not** in
  `XCopyPlane`, text and lines, which nothing here has asked for.

xfile fills its window from the start now, lists its files and follows a
resize.

**Tk's images on a canvas were missing**, or a corner of them was all that
showed: the clip origin was not added to a clip REGION, and `XSetRegion` plus
`XSetClipOrigin` is how Tk draws every photo. Labels and buttons draw at the
origin and looked right. And regions were bounding boxes with stubs beside them
(`XUnionRegion` did nothing, `XPolygonRegion` was nil), so a photo with holes had
black ones. `xs_region.c` keeps lists of rectangles now, and `xs_maskdraw()` makes a
mask of one that is more than a box (text and lines still use the box).
`region-xcheck.sh` checks them against a grid of pixels on the host; `Q6`, `Q7`.
`xshim-test` is 141 of 141 on 9front. Tk's suite saw none of this: it asks
Tk for coordinates and not the screen for pixels.

## Run 15, in the lab, before 0.7: 106 of 10027

The first run since a top-level fills the rio window, fonts are shared and masks work
(`tmp/tk-runall-xshim15.out`: 88 files, then the nine that want `$PATH`, which the
first start did not set). By name the baseline's 105 without `filebox-7.1-0`, and two
that come and go: `unixSelect-1.1` and `1.13`. They select in one process and read in
another at once. The text gets to `/dev/snarf` when the owner's event loop runs, and
the reader can be there before it; X would ask the owner.

- **`XS_NOFILL=1`** leaves a top-level the size it asked for. The suite needs it:
  with the window filled, `bind-34.1` and `canvWind-1.1` to `1.4` fail as well.
- **Fonts**: an open font is shared, and the last 12 closed ones are kept with their
  widths. Each button and label opened its font anew and measured 200 characters.
- **A 96-point font** did not load: linux-abiemu refused an image wider than 16384.

## After 0.7: one program with curses and X11

NetHack with `-DCURSES_GRAPHICS` and `-DX11_GRAPHICS` did not link:
`redefinition: eresized`, and `XSetIOErrorHandler` undefined.

- **`eresized` is the PROGRAM's to define**, as libdraw has it, and two libraries
  defined it: xshim and PDCurses. Now `lib/draw/eresized.c` holds a default that
  calls `_eresizedhook` (declared in our `<event.h>`), and each library sets the
  hook just before its `einit()`. The default is alone in its file, and the hook
  is in `event.c`, so a program with an `eresized` of its own still links; it then
  gets the resizes and the library does not. A library that draws must not define
  `eresized`. With neither, the default reattaches to the window.
- **`XSetIOErrorHandler`** keeps the handler and returns the old one. It is never
  called: there is no connection that could be lost.

`cursesx11-test.c`, in two builds (plain and `-DOWN_ERESIZED`); against the old
libraries it does not link.

**And `<event.h>` and `<keyboard.h>` are our own copies now.** They included
9front's, whose `#pragma lib "libdraw.a"` is 9front's native library. With xshim
before curses on the link, 6l looked there for `runestringnbg` before it came
back to APE's libdraw, and a native object brought 9front's `libc.a`: `malloc`,
`free` and `ctime` defined twice. The order of the libraries decides it, and
curses or xshim alone never showed it.
