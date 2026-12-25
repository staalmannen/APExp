#!/usr/bin/env python3
"""posix-sweep.py -- which POSIX functions does a built libap.a define?

    python3 sys/lib/tests/posix-sweep.py libap.a            # on Linux, with gcc
    python3 sys/lib/tests/posix-sweep.py --control libap.a

The list is what glibc's headers declare under _XOPEN_SOURCE=700 (gcc
-aux-info); "defined" is a name in the archive's own symbol table, so neither
side is transcribed. It reports and does not gate: some names cannot exist on
Plan 9, and a name says nothing about what the function does.

It does not see what is only a macro in glibc, nor the ndbm functions unless
the host has <ndbm.h>. --control takes printf and open out of the archive's
table: both must then be reported.
"""
import os, re, subprocess, sys, tempfile
HDRS = '''aio arpa/inet complex ctype dirent dlfcn errno fcntl fenv float
fmtmsg fnmatch ftw glob grp iconv inttypes langinfo libgen limits locale math
monetary mqueue net/if netdb netinet/in netinet/tcp nl_types poll pthread pwd
regex sched search semaphore setjmp signal spawn stdio stdlib string strings
sys/ipc sys/mman sys/msg sys/resource sys/select sys/sem sys/shm sys/socket
sys/stat sys/statvfs sys/time sys/times sys/types sys/uio sys/un sys/utsname
sys/wait syslog termios time ulimit unistd utime utmpx wchar wctype wordexp'''.split()
GROUPS = [('message queues', r'mq_'), ('System V IPC', r'(shm(at|ctl|dt|get)|sem(ctl|get|op)|msg(ctl|get|rcv|snd)|ftok)$'),
    ('utmpx', r'.*utx|pututx'), ('dynamic loading', r'dl(open|sym|close|error)$'),
    ('pseudoterminals', r'(grantpt|unlockpt|ptsname|posix_openpt)$'),
    ('locale_t (_l)', r'.*_l$'), ('threads', r'pthread_|clock_getcpuclockid')]
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../..'))

def posix():
    with tempfile.TemporaryDirectory() as d:
        open(d+'/t.c', 'w').write(''.join('#include <%s.h>\n' % h for h in HDRS))
        subprocess.run(['gcc', '-std=c11', '-D_XOPEN_SOURCE=700', '-fsyntax-only',
            '-aux-info', d+'/a', d+'/t.c'], check=True)
        t = open(d+'/a').read()
    out = set()
    for l in t.split('\n'):
        l = l.split('*/ extern ', 1)
        if len(l) < 2: continue
        m = re.search(r'\b(?!int\b|void\b)([a-z]\w*) \(', re.sub(r'__attribute__.*', '', l[1]))
        if m and not m[1].endswith('_np'): out.add(m[1])
    return out

def archive(p):
    b = open(p, 'rb').read()
    if b[:8] != b'!<arch>\n' or b[8:17] != b'__.SYMDEF': sys.exit(p+': not a Plan 9 library')
    d = b[68:68+int(b[56:66])]; s = set(); i = 0
    while i < len(d)-5:
        e = d.index(b'\0', i+5); s.add(d[i+5:e].decode('latin1')); i = e+1
    return s

def headers(arch='amd64'):
    t = ''
    for r in ('sys/include/ape', arch+'/include/ape'):
        for dp, ds, fs in os.walk(os.path.join(ROOT, r)):
            ds[:] = [x for x in ds if x != 'c++']
            for f in fs:
                if f.endswith('.h') and f != 'libv.h':
                    t += open(os.path.join(dp, f), errors='replace').read() + '\n'
    if not t: sys.exit('no headers under '+ROOT)
    return re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)

a = [x for x in sys.argv[1:] if x != '--control']
if len(a) != 1: sys.exit(__doc__)
P, S, H = posix(), archive(a[0]), headers()
if '--control' in sys.argv: S -= {'printf', 'open'}
macro = set(re.findall(r'^\s*#\s*define\s+(\w+)', H, re.M))
decl = set(re.findall(r'\b(\w+)\b\s*\)?\s*\(', H))
miss = sorted(P - S - macro)
if '--control' in sys.argv:
    ok = {'printf', 'open'} <= set(miss)
    print('control', 'fired' if ok else 'DID NOT FIRE'); sys.exit(not ok)
print('posix-sweep: %d functions, %d present, %d missing' % (len(P), len(P)-len(miss), len(miss)))
left = miss
for g, r in GROUPS:
    h = [n for n in left if re.match(r, n)]; left = [n for n in left if n not in h]
    print('\n%s (%d): %s' % (g, len(h), ' '.join(h)))
print('\nother (%d): %s' % (len(left), ' '.join(left)))
print('\nmissing, yet declared by a header: ' + ' '.join(n for n in miss if n in decl))
print('\ndefined, but no header declares it: ' + ' '.join(sorted(n for n in P & S if n not in decl | macro)))
