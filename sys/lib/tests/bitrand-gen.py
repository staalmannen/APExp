#!/usr/bin/env python3
# bitrand-gen -- random programs that read, write and initialise bit-fields.
#
#	python3 bitrand-gen.py SEED [FUNCTIONS] >x.c
#	clang -w -fwrapv -o x x.c && ./x >x.ref		on the host
#	pcc -o x x.c && ./x | diff - x.ref		on Plan 9
#
# Each line is a hash of everything one function saw. The reference is clang,
# not gcc: gcc gives a field of more than 32 bits a type of its own width (so
# that -x.f of 40 bits has 40 bits), clang, EDG and kencc give it its declared
# type. For 386: clang -m32, or --target=i386-linux-gnu -ffreestanding.
# bitrand-test.c has the output of seeds 1 to 3 with clang's answers in it.
import random,sys
seed=int(sys.argv[1]); random.seed(seed); NS=int(sys.argv[2]) if len(sys.argv) > 2 else 25
T=[('signed char',8,1),('unsigned char',8,0),('short',16,1),('unsigned short',16,0),('int',32,1),('unsigned',32,0),('long long',64,1),('unsigned long long',64,0)]
o=['#include <stdio.h>','#include <string.h>','typedef unsigned long long U;','static U h; static int calls;',
'static void mix(U v){ h = (h ^ v) * 1099511628211ULL; h ^= h >> 29; }',
'static void mem(void *p, int n){ unsigned char *c = p; while(n-- > 0) mix(*c++); }',
'static int two(int v){ calls++; return v; }']
main=[]
for i in range(NS):
    m=[];F=[]
    for j in range(random.randint(2,7)):
        r=random.random()
        if r<.2: t=random.choice(['char','short','int','long long']); m.append('%s m%d;'%('signed '+t if t=='char' else t,j)); F.append(('m%d'%j,64 if 'long' in t else 32 if t=='int' else 16 if t=='short' else 8,1,0))
        elif r<.3: t,w,s=random.choice(T); m.append('%s : %d;'%(t,random.choice([0,random.randint(1,w)])))
        else:
            t,w,s=random.choice(T); n=random.choice([random.randint(1,w),1,w,random.randint(1,w)]); m.append('%s b%d : %d;'%(t,j,n)); F.append(('b%d'%j,n,s,1))
    if not F: m.append('int b9 : 7;'); F.append(('b9',7,1,1))
    S='struct S%d'%i
    o.append('%s { %s };'%(S,' '.join(m)))
    def val(n=64):
        r=random.random()
        if r<.3: return str(random.randint(-9,9))
        if r<.6: return str(random.randint(-2**31+1,2**31-1))
        return '%dLL'%random.randint(-2**62,2**62)
    ini=', '.join(val() for f in F)
    des=list(F); des=[f for f in des if random.random()<.6] or des[:1]
    dini=', '.join('.%s = %s'%(f[0],val()) for f in des)
    o.append('static %s s%d = { %s }, d%d = { %s }, a%d[2] = { { %s }, { %s } };'%(S,i,ini,i,dini,i,ini,', '.join(val() for f in F)))
    o.append('static %s *gp%d(void){ calls++; return &a%d[1]; }'%(S,i,i))
    dump=lambda e:' '.join('mix(%s%s);'%(e,f[0]) for f in F)
    b=['%s l = { %s }, *p = &a%d[0], z; int i; long long v = %s; int w = %s; unsigned u = %s;'%(S,ini,i,val(),str(random.randint(-99,99)),str(random.randint(0,2**32-1))+'U')]
    b.append('mix(sizeof(%s)); mem(&s%d, sizeof s%d); mem(&d%d, sizeof d%d); mem(a%d, sizeof a%d);'%((S,)+(i,)*6))
    b.append(dump('s%d.'%i)+dump('d%d.'%i)+dump('a%d[1].'%i)+dump('l.'))
    b.append('memset(&z, w, sizeof z); '+dump('z.'))
    for k in range(14):
        f=random.choice(F); g=random.choice(F)
        lv=random.choice(['l.','p->','s%d.'%i,'a%d[i].'%i,'gp%d()->'%i,'z.'])
        L=lv+f[0]; G=random.choice(['l.','p->','z.'])+g[0]
        rhs=random.choice(['v','w','u',G,'two(w)','%s + w'%G,'(%s, w)'%'l.%s = 1'%0 if 0 else 'two(5) + %s'%G,'(z.%s = w)'%g[0],'!%s'%G,'~%s'%G,'-%s'%G,'(%s < w)'%G,'(%s > -1)'%G])
        narrow=f[3] and f[1]<32
        op=random.choice(['=','=','=','+=','-=','&=','|=','^=','*=','/=','%=','<<=','>>=','++','--','p++','p--','r'])
        if op in('+=','-=','*=','<<=','++','--','p++','p--') and not narrow: op='='   # signed overflow
        if op=='*=': rhs='%d'%random.randint(2,9)
        if op in('+=','-='): rhs=random.choice(['w','7','two(3)'])
        if op in('/=','%='): rhs=random.choice(['7','3U','13LL','-5'] if f[1]!=1 else ['1','3'])
        if op in('<<=','>>='): rhs=str(random.randint(0,min(f[1]-1,3)))
        if op=='<<=' : op='='; rhs='(U)%s << 2'%G
        if op=='++' or op=='--': e=op+L
        elif op[0]=='p' and len(op)==3: e=L+op[1:]
        elif op=='r': e='%s ? %s : w'%(L,G)
        else: e='%s %s %s'%(L,op,rhs)
        b.append('i = %d; '%random.randint(0,1)+random.choice(['%s;'%e if op!='r' else 'mix(%s);'%e,'mix(%s);'%e,'if(%s) mix(3); else mix(4);'%e,'v ^= (%s);'%e])+' mix(calls);')
    b.append('z = l; '+dump('l.')+dump('z.')+dump('p->')+'mem(a%d, sizeof a%d); mem(&s%d, sizeof s%d); mix(v);'%(i,i,i,i))
    o.append('static void t%d(void){\n\t%s\n}'%(i,'\n\t'.join(b)))
    main.append('h = %d; t%d(); printf("%%d.%%d %%llx\\n", %d, %d, h);'%(i+1,i,seed,i))
o.append('int main(void){ %s return 0; }'%' '.join(main))
print('\n'.join(o))
