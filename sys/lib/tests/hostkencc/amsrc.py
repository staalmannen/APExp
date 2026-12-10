#!/usr/bin/env python3
"""amsrc.py -- the translation units of one program in a Makefile.am.

    python3 -I amsrc.py <path/to/Makefile.am> <program>

Prints one source path per line, in the order automake would link them.

FROM: `cxxapp-host.sh', which derives a package's object list from the
package's OWN build file -- "derive from the authority", the rule that
cost four rounds when it read `OBJECTS=' while unrar's link rule said
`unrar: $(OBJECTS) $(UNRAR_OBJ)'.

**For automake the authority is not a link rule.**  automake WRITES the
link rule, so there is no `re2c: ...' line in `Makefile.am' at all; what
says which files make the program is

    <prog>_SOURCES          the ordinary sources
    nodist_<prog>_SOURCES   the generated ones

and both expand variables that expand variables (`re2c_SOURCES' is
`src/main.cc $(re2c_HDR) $(re2c_SRC)').  *A one-level expansion answers
`src/main.cc' and nothing else*, which is a result-shaped non-result of
exactly the family this harness keeps finding in itself.

**Headers are dropped**, because `_SOURCES' carries them too and they
are not translation units.

---- WHAT THIS DELIBERATELY DOES NOT DO -----------------------------

It does not evaluate `if'/`endif' conditionals: every arm's `+=' is
taken.  For the question asked here -- "which files does this program
need" -- a superset is the safe direction, since a file that should not
have been compiled shows up as a COMPILE ERROR and a file wrongly left
out shows up as nothing at all.  The arms that matter are reported by
`--list' so the caller can see what was folded in.

It does not expand `$(srcdir)` or any other automake-substituted
variable; a name it cannot expand is left as written and so will fail
to resolve, loudly, in the caller.
"""

import os
import re
import sys

ASSIGN = re.compile(r'^([A-Za-z_][A-Za-z_0-9]*)\s*(\+?=)\s*(.*)$')
VAR = re.compile(r'\$[({]([A-Za-z_][A-Za-z_0-9]*)[)}]')

# `_SOURCES' lists headers beside the sources; only these are compiled.
SRCEXT = ('.cc', '.cpp', '.cxx', '.c', '.C')


def logical_lines(path):
    """Yield each logical line, continuations joined.

    A physical-line reader is the fault this file exists to avoid: the
    harness's first object list took one physical line of a variable
    that ran over five, and reported 9 of 44 as a tidy count.
    """
    buf = ''
    with open(path, encoding='utf-8', errors='replace') as f:
        for raw in f:
            raw = raw.rstrip('\n')
            if raw.endswith('\\'):
                buf += raw[:-1] + ' '
                continue
            yield buf + raw
            buf = ''
    if buf:
        yield buf


def read_vars(path, conditional=None):
    """Variables, and (into `conditional') the names assigned inside an
    `if'/`endif' arm.

    The arms are NOT evaluated -- automake's conditions come from
    `configure' and there is none here -- but what was assigned inside
    one is recorded, because for `_SOURCES' a superset is safe and for
    `-D' flags it is NOT.  See `defines()'.

    ***PER ASSIGNMENT, NOT PER VARIABLE, AND THE FIRST VERSION WAS PER
    VARIABLE.***  `AM_CXXFLAGS' is appended to both outside the arm
    (`-DRE2C_STDLIB_DIR') and inside it (`-DRE2C_DEBUG'), so marking
    the NAME threw away a define the program really does take -- and
    the run then reported `RE2C_STDLIB_DIR was not declared', a
    finding manufactured by the reader.  `conditional' collects the
    TEXT of the conditional assignments instead.
    """
    vars_, depth = {}, 0
    for line in logical_lines(path):
        if line[:1] in ('\t', '#'):
            continue
        s = line.strip()
        if s.startswith('if ') or s.startswith('if!'):
            depth += 1
            continue
        if s == 'endif' or s.startswith('endif '):
            depth = max(0, depth - 1)
            continue
        if s == 'else' or s.startswith('else '):
            continue
        m = ASSIGN.match(line)
        if not m:
            continue
        name, op, val = m.group(1), m.group(2), m.group(3)
        val = val.split('#', 1)[0]
        if depth and conditional is not None:
            conditional.update(val.split())
        if op == '+=':
            vars_[name] = vars_.get(name, '') + ' ' + val
        else:
            vars_[name] = val
    return vars_


def defines(path, prog):
    """The `-D' flags that apply to THIS program, and no other.

    ***THE FLAGS OF THE OTHER PROGRAMS ARE IN THE SAME FILE.***  re2c's
    `Makefile.am' builds twelve binaries, and eleven of them carry

        re2go_CXXFLAGS = $(AM_CXXFLAGS) -DRE2C_LANG=Lang::GO ...

    so a scrape of every `-D' in the file hands `re2c' an EMPTY
    `RE2C_LANG' and `RE2C_PROG' -- names it is supposed to take the
    defaults of from `src/options/opt.h', and which then expand to
    nothing inside `opts.parse(argv, input, RE2C_LANG)'.  *That is this
    harness's own fault number four, which its header already warns
    about, arriving through a different build system.*  Only
    `AM_CXXFLAGS' and `<prog>_CXXFLAGS' are read.

    **And a flag behind `if DEBUG' is left OUT**, with a note.  For
    sources a superset is the safe direction; for defines it is not --
    `-DRE2C_DEBUG' switches on eight `dump_*' files' bodies, so taking
    it measures a configuration nobody builds and disagrees with the
    mkfile for no reason.
    """
    cond = set()
    vars_ = read_vars(path, cond)
    out, skipped = [], []
    for v in ('AM_CXXFLAGS', '%s_CXXFLAGS' % prog):
        if v not in vars_:
            continue
        for w in expand(vars_, vars_[v]):
            if not w.startswith('-D'):
                continue
            if w in cond:
                skipped.append(w)
                continue
            # A `$(var)' autoconf would have substituted: the value is
            # unknowable here.  re2c's one case is a path prefix
            # concatenated at run time, so the value cannot change
            # whether a file compiles -- but a define that silently
            # VANISHED could, which is why it is marked and kept.
            out.append(VAR.sub('AMSRC-UNSUBSTITUTED', w))
    if skipped:
        sys.stderr.write('amsrc: left out (inside an if/endif arm): %s\n'
                         % ' '.join(sorted(set(skipped))))
    return out


def expand(vars_, text, seen=None):
    """Expand $(x) recursively, in order, with cycle protection."""
    if seen is None:
        seen = set()
    out = []
    for word in text.split():
        m = VAR.fullmatch(word)
        if m:
            name = m.group(1)
            if name in seen or name not in vars_:
                out.append(word)        # unexpandable: pass it through
                continue
            out.extend(expand(vars_, vars_[name], seen | {name}))
        else:
            out.append(word)
    return out


def main(argv):
    if len(argv) == 4 and argv[1] == '--defines':
        path, prog = argv[2], argv[3]
        if not os.path.isfile(path):
            sys.stderr.write('amsrc: no such file: %s\n' % path)
            return 2
        print(' '.join(defines(path, prog)))
        return 0
    if len(argv) != 3:
        sys.stderr.write(__doc__)
        return 2
    path, prog = argv[1], argv[2]
    if not os.path.isfile(path):
        sys.stderr.write('amsrc: no such file: %s\n' % path)
        return 2
    vars_ = read_vars(path)

    words = []
    for v in ('%s_SOURCES' % prog, 'nodist_%s_SOURCES' % prog):
        if v in vars_:
            words.extend(expand(vars_, vars_[v]))
    if not words:
        sys.stderr.write(
            'amsrc: %s names no %s_SOURCES -- is "%s" the program?\n'
            % (path, prog, prog))
        return 2

    seen, srcs = set(), []
    for w in words:
        if not w.endswith(SRCEXT):
            continue
        if w in seen:
            continue
        seen.add(w)
        srcs.append(w)
    if not srcs:
        sys.stderr.write('amsrc: %s_SOURCES expands to no source file\n' % prog)
        return 2
    print('\n'.join(srcs))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
