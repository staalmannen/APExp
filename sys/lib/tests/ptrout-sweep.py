#!/usr/bin/env python3
"""
ptrout-sweep.py -- a POINTER-sized out-parameter cast onto a narrower
variable.  GATES.

xmdemo died on 9front with `fault read addr=0x0 pc=0x0`: a function
returned to address 0.  Motif's DragBS.c reads the drag window back with

	Window motifWindow;
	XFindContext(dpy, root, ctx, (char **)&motifWindow);

XFindContext stores an XPointer -- 8 bytes -- and Window is `unsigned
long`, which is 8 bytes on every LP64 system Motif was written for and
4 under kencc.  So four bytes of the frame beyond the variable were
overwritten, and the saved return address was among them.  *The cast is
what hides it*: without `(char **)` the compiler would refuse the call.
gcc on the build host cannot show it either, its `long` being 8.

So the question is a TEXT one: `(T **) &x` where T is a pointer-ish type
(char, XPointer, XtPointer, caddr_t, void, String) and x is declared, in
the SAME FUNCTION, as one of the X ID or integer typedefs that are
narrower than a pointer here.  The declaration is looked for only back to
the start of the enclosing function, because the first version took the
last declaration anywhere above the call and reported I18List.c's
`(char**) &value` against a `short value` two functions earlier.

LIMITS: it reads text, not types -- a typedef it does not list is not
seen, and a variable declared on a line with others before it only in
the simple `T a, b, x;` form.  It covers the X stack (Xt, Xaw, Xmu,
Motif, Tk, libX11's imported parts and xshim), which is where `XPointer`
out-parameters live.

--control stages the PRE-FIX DragBS.c and DataF.c out of git and must
report all three sites; a sweep that reports nothing on them proves
nothing on the tree.

usage: ptrout-sweep.py [--control]
"""
import glob, os, re, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.dirname(os.path.abspath(__file__)))))
if not os.path.isdir(os.path.join(ROOT, 'sys', 'src', 'ape')):
    sys.exit('ptrout-sweep: cannot find the APExp root from ' + ROOT)

DIRS = ['sys/src/external/motif/lib/Xm', 'sys/src/external/xt/src',
        'sys/src/external/xaw/src', 'sys/src/external/xmu/src',
        'sys/src/external/tk/generic', 'sys/src/external/tk/unix',
        'sys/src/external/x11/src', 'sys/src/ape/lib/xshim']

NARROW = (r'(?:Window|Pixmap|Atom|XID|Cursor|Colormap|Font|Drawable|GContext|'
          r'KeySym|Time|int|long|unsigned|unsigned\s+long|unsigned\s+int|'
          r'Cardinal|Boolean|Bool|Position|Dimension|short|char|XContext|'
          r'XrmQuark|Pixel)')
CAST = re.compile(r'\(\s*(?:char|XPointer|XtPointer|caddr_t|void|'
                  r'unsigned\s+char|String)\s*\*\s*\*\s*\)\s*&\s*'
                  r'([A-Za-z_]\w*)\b(?!\s*(?:\[|->|\.))')
FUNCSTART = re.compile(r'^\{', re.M)


def scan(path, src):
    out = []
    for m in CAST.finditer(src):
        var = m.group(1)
        pre = src[:m.start()]
        starts = list(FUNCSTART.finditer(pre))
        body = pre[starts[-1].start():] if starts else pre
        # the parameter list sits just above the `{`, so take a little more
        if starts:
            body = pre[max(0, starts[-1].start() - 800):]
        decl = re.compile(r'^[ \t]*(?:static\s+|register\s+)?' + NARROW +
                          r'[ \t]+(?:[\w \t,]*?,\s*)?' + re.escape(var) +
                          r'\s*[;,=\[)]', re.M)
        ds = list(decl.finditer(body))
        if ds:
            out.append('%s:%d %s  <- %s' % (path, pre.count('\n') + 1,
                       m.group(0), ds[-1].group(0).strip()))
    return out


def tree():
    hits = []
    for d in DIRS:
        for f in sorted(glob.glob(os.path.join(ROOT, d, '*.c'))):
            hits += scan(os.path.relpath(f, ROOT),
                         open(f, errors='replace').read())
    return hits


def control():
    want = {'DragBS.c': 2, 'DataF.c': 1}
    ok = True
    for name, n in want.items():
        rel = 'sys/src/external/motif/lib/Xm/' + name
        # the last commit that still had the cast, i.e. the fix's parent
        rev = subprocess.run(['git', '-C', ROOT, 'log', '-n1', '--format=%H',
                              '-S', 'XPointer	found', '--', rel],
                             capture_output=True, text=True).stdout.strip()
        if not rev:
            rev = subprocess.run(['git', '-C', ROOT, 'log', '-n1',
                                  '--format=%H', '-S', 'found_pixmap', '--',
                                  rel], capture_output=True,
                                 text=True).stdout.strip()
        if not rev:
            print('control: cannot find the fixing commit for ' + rel)
            return 1
        old = subprocess.run(['git', '-C', ROOT, 'show', rev + '^:' + rel],
                             capture_output=True, text=True,
                             errors='replace').stdout
        got = scan(name + '@pre-fix', old)
        for g in got:
            print('  ' + g)
        print('control %s: %d found, %d wanted' % (name, len(got), n))
        ok = ok and len(got) == n
    print('control: ' + ('FIRES' if ok else 'DID NOT FIRE'))
    return 0 if ok else 1


if __name__ == '__main__':
    if sys.argv[1:] == ['--control']:
        sys.exit(control())
    hits = tree()
    for h in hits:
        print(h)
    print('ptrout-sweep: %d finding(s)' % len(hits))
    sys.exit(1 if hits else 0)
