#!/usr/bin/env python3
"""apdup-sweep.py -- two sources of one name in different directories of libap.

    python3 sys/lib/tests/apdup-sweep.py            # GATES
    python3 sys/lib/tests/apdup-sweep.py --control

libap.a is one archive and `ar' knows a member by its file name only, so of
string/strxfrm.c and locale/strxfrm.c just the one built last is in it, and
nothing says so.  That one did not terminate its result; and _perror(), which
<error.h> declares, was gone altogether, behind stdio/error.c.

An arch/ file in place of a C one is what that directory is for.  Library
directories of other archives have one directory each.
"""
import collections, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../..'))
AP = os.path.join(ROOT, 'sys/src/ape/lib/ap')

def objs(mkfile):
    s = re.sub(r'(?m)^#.*\n', '', open(mkfile, errors='replace').read())
    m = re.search(r'(?m)^OFILES[ \t]*=((?:.*\\\n)*.*)', s)
    return re.findall(r'([\w.-]+)\.\$O\b', m[1]) if m else []

def sweep(extra=()):
    d = collections.defaultdict(set)
    for r in sorted(os.listdir(AP)):
        m = os.path.join(AP, r, 'mkfile')
        if r != 'arch' and os.path.exists(m):
            for n in objs(m): d[n].add(r)
    for n, r in extra: d[n].add(r)
    if len(d) < 500: sys.exit('only %d objects: the mkfiles were not read' % len(d))
    bad = sorted((n, sorted(v)) for n, v in d.items() if len(v) > 1)
    for n, v in bad: print('%s.$O: %s' % (n, ' '.join(v)))
    print('apdup-sweep: %d objects, %d names twice' % (len(d), len(bad)))
    return len(bad)

if '--control' in sys.argv:
    n = sweep([('strlen', 'control')])
    sys.exit(print('control: ' + ('fired' if n == 1 else 'DID NOT FIRE')) or n != 1)
sys.exit(sweep() > 0)
