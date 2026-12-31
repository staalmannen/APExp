#!/usr/bin/env python3
"""merge.py A B OUT -- one C file out of cpfe's output for a 64-bit and for a
32-bit host: `#ifndef EDG32' A's lines `#else' B's lines `#endif'.
A may be such a file already: its 32-bit arms are dropped first, so A can be OUT.

cpfe numbers its names (__1234_5_x, __T5678), and the numbers of two runs
differ.  B's are renamed to A's where the lines say which is which; a line
that would need two names for one is a difference.  So, by construction and
checked at the end: without EDG32 the text is A's, character for character,
and with it B's with its names renamed one to one."""
import re,sys,subprocess,tempfile,os
ID=re.compile(r'__T\d+\b|__\d+(?=_\d+_)|(?<=__)\d+(?=_\b)')
LINE=re.compile(r'#line \d+(?: ".*")?$')
def norm(l):
    return '#' if LINE.match(l) else ID.sub(lambda m:'\1T' if m.group()[2:3]=='T' else '\1N',l)
def ids(l): return [] if LINE.match(l) else ID.findall(l)
def key(t): return ('T',t) if t.startswith('__T') else ('N',t.lstrip('_'))
def shorten(l):
    if not LINE.match(l): return l
    l=re.sub(r'"/[^"]*/((?:src|lib_src|include_c\+\+|include_c99)/)',r'"\1',l)
    return re.sub(r'"[^"]*/(?:386/include/ape|(sys/include/ape))/',lambda m:'"ape-sys/' if m.group(1) else '"ape-arch/',l)
def arm(L,w):
    r=[];on=True;s=False
    for l in L:
        if l=='#ifndef EDG32': s=True;on=not w
        elif l=='#ifdef EDG32': s=True;on=w
        elif s and l=='#else': on=not on
        elif s and l=='#endif': s=False;on=True
        elif on: r.append(l)
    return r
def main(fa,fb,fo):
    A=arm(open(fa,errors='surrogateescape').read().split('\n'),False); B=[shorten(l) for l in open(fb,errors='surrogateescape').read().split('\n')]
    d=tempfile.mkdtemp()
    for n,L in (('a',A),('b',B)):
        with open(d+'/'+n,'w',errors='surrogateescape') as f: f.write('\n'.join(map(norm,L))+'\n')
    out=subprocess.run(['diff','--speed-large-files',d+'/a',d+'/b'],capture_output=True,text=True,errors='surrogateescape').stdout
    # pairs of equal lines
    pair=[]; i=j=0
    for m in re.finditer(r'^(\d+)(?:,(\d+))?([acd])(\d+)(?:,(\d+))?$',out,re.M):
        a1,a2,c,b1,b2=m.groups(); a1=int(a1);a2=int(a2 or a1);b1=int(b1);b2=int(b2 or b1)
        ea=a1 if c=='a' else a1-1
        while i<ea: pair.append((i,j)); i+=1;j+=1
        i=a1 if c=='a' else a2; j=b1 if c=='d' else b2
    while i<len(A) and j<len(B): pair.append((i,j)); i+=1;j+=1
    assert i==len(A) and j==len(B)
    # names: votes, then one to one
    from collections import Counter
    v=Counter()
    for a,b in pair:
        x,y=ids(A[a]),ids(B[b]); assert len(x)==len(y)
        for p,q in zip(x,y): v[key(q),key(p)]+=1
    to={};fr={}
    for (q,p),n in sorted(v.items(),key=lambda t:-t[1]):
        if q not in to and p not in fr: to[q]=p; fr[p]=q
    used={k[1] for l in A for k in map(key,ids(l))}
    def new(k):
        if k not in to:
            n=k[1].lstrip('_T'); c=1
            while True:
                t=('__T' if k[0]=='T' else '')+'9'*c+n
                if t not in used: break
                c+=1
            used.add(t); to[k]=(k[0],t); fr[to[k]]=k
        return to[k][1]
    def ren(l):
        if LINE.match(l): return l
        def r(m):
            s=m.group(); t=new(key(s)); return t if s.startswith('__T') or not s.startswith('__') else '__'+t
        return ID.sub(r,l)
    R=[ren(l) for l in B]
    keep=[(a,b) for a,b in pair if A[a]==R[b] or LINE.match(A[a]) and LINE.match(B[b])]
    # a #line on its own between two differences is no help
    o=[];i=j=0;nd=0
    def hunk(a0,a1,b0,b1):
        nonlocal nd
        x=A[a0:a1]; y=[l for l in R[b0:b1] if not LINE.match(l)]
        if not x and not [l for l in y if l.strip()]: return
        nd+=1
        if x and y: o.extend(['#ifndef EDG32']+x+['#else']+y+['#endif'])
        elif x: 
            if all(LINE.match(l) or not l.strip() for l in x): o.extend(x)
            else: o.extend(['#ifndef EDG32']+x+['#endif'])
        else: o.extend(['#ifdef EDG32']+y+['#endif'])
    for a,b in keep+[(len(A),len(B))]:
        if a>i or b>j: hunk(i,a,j,b)
        if a<len(A): o.append(A[a])
        i=a+1;j=b+1
    # check
    assert arm(o,False)==A
    t=lambda L:[l for l in L if not LINE.match(l) and l.strip()]
    assert t(arm(o,True))==t(R)
    back={p[1] if p[0]=='T' else p[1]:q for q,p in to.items()}
    assert len({v for v in to.values()})==len(to)
    open(fo,'w',errors='surrogateescape').write('\n'.join(o))
    print(os.path.basename(fa),len(A),'->',len(o),nd)
main(*sys.argv[1:4])
