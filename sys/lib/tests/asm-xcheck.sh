#!/bin/sh
# asm-xcheck.sh -- does the assembler in 6c and 8c (cc/x86enc.c) encode what
# GNU as does?  Runs on the build host: needs gcc, objdump and
#	sh hostkencc/hostkencc.sh 6c 8c
#
# Every instruction below goes through both, and objdump reads both back: two
# encodings of one instruction are the same, but not two instructions.
# --control breaks one opcode of ours and must find it.
here=$(cd "$(dirname "$0")" && pwd)
bin=$here/hostkencc/out/bin
tmp=${TMPDIR:-/tmp}/asmx.$$
mkdir -p "$tmp" || exit 1
trap 'rm -rf "$tmp"' EXIT
[ -x "$bin/6c" ] || { echo "asm-xcheck: no $bin/6c"; exit 1; }
python3 - "$bin" "$tmp" "$1" <<'PY'
import sys, re, subprocess, os
bin, tmp, mode = sys.argv[1:4]

both = '''
%s $5,%%ecx|%s $500,%%ecx|%s $5,%%al|%s $200,%%bl|%s $-1,%%cx|%s $1000,%%cx|%s %%ecx,%%edx|%s %%cl,%%dl
%s %%ah,%%bh|%sl $5,(%%ebx)|%sb $5,4(%%ebx)|%sw $500,400(%%ebx,%%esi,4)|%s (%%esp),%%eax|%s %%eax,8(%%ebp)
%s %%cx,(,%%edx,8)|%s 0x1234,%%ecx|%s %%edi,(%%ebp)|%s %%dl,-129(%%esp,%%ecx,2)
'''.replace('\n','|').split('|')
alu = [x % o for o in 'add or adc sbb and sub xor cmp'.split() for x in both if x]
cc = 'o no b c nae ae nc nb e z ne nz be na a nbe s ns p pe np po l nge ge nl le ng g nle'.split()
L = list(alu)
L += '''movl $5,%ecx;movb $5,%ch;movw $5,%cx;movl $0xffffffff,%eax;movl %eax,(%ecx);movb (%ecx),%al;movb %ah,%dl;movw %cx,2(%eax)
testl %eax,%ecx;testb $1,%cl;testw $256,%cx;testl $1,4(%eax);testl (%ecx),%eax;xchgl %eax,%ecx;xchgb %al,(%ecx);xchgl (%ecx),%edx;xchgw %ax,%bx
leal 4(%eax,%ecx,2),%edx;leal (,%ecx,8),%edx;leaw 4(%ecx),%dx
bswap %eax;bswapl %edi;bswap %ebp;bsfl %eax,%ecx;bsrl (%eax),%ecx;bsfw %ax,%cx;tzcntl %eax,%ecx;lzcntl %eax,%ecx;popcntl %eax,%ecx;popcnt %ax,%cx
cmpxchgl %ecx,(%edx);cmpxchgb %cl,(%edx);cmpxchgw %cx,(%edx);xaddl %eax,(%ecx);xaddb %al,%bl;cmpxchg8b (%esi);lock cmpxchgl %ecx,(%edx);lock;incl (%eax)
imull %ecx,%edx;imull $3,%ecx,%edx;imull $300,%ecx,%edx;imull $3,%ecx;imull (%eax),%ecx;imulw $300,%cx,%dx;imull %ecx
shldl $3,%eax,%ecx;shrdl %cl,%eax,%ecx;shldl %cl,%edx,4(%eax);shrdw $3,%ax,%cx
btl $3,%eax;btl %ecx,%eax;btsl %ecx,(%eax);btrl $3,(%eax);btcl %ecx,%eax;lock btsl $5,(%ecx);btw $3,%ax
movbe %eax,(%ecx);movbe (%ecx),%eax;crc32b %cl,%eax;crc32l %ecx,%eax;crc32w %cx,%eax;rdrand %eax;rdseed %ecx
movzbl %al,%ecx;movzbl %ah,%ecx;movzwl %ax,%ecx;movsbl (%eax),%ecx;movswl %cx,%ecx;movzbw %al,%cx;movsbw %al,%cx;movzb %al,%eax;movsx %al,%eax;movzx %cx,%eax;movzwl 2(%eax),%ecx
cbtw;cwtl;cwtd;cltd;cbw;cwde;cwd;cdq;wait;notrack jmp *%REG;cpuid;rdtsc;rdtscp;rdmsr;wrmsr;rdpmc;xgetbv;xsetbv;sysenter;wbinvd;ud2;int3;int $0x80;hlt;nop;pause;ret;leave;cld;std;clc;stc;cmc;cli;sti;sahf;lahf;emms;lfence;mfence;sfence;endbr64;endbr32;pushf;popf
movsb;movsw;movsl;rep movsb;rep; movsl;rep stosl;repne scasb;repe cmpsb;repz cmpsl;lodsb;lodsl;stosw;scasl;repnz scasw
fxsave (%eax);fxrstor (%eax);ldmxcsr (%eax);stmxcsr 4(%eax);clflush (%eax);clflushopt (%eax);prefetchnta (%eax);prefetcht0 (%eax);prefetcht1 (%eax);prefetcht2 (%eax);prefetchw (%eax);invlpg (%eax)
inb %dx,%al;inb $0x60,%al;outb %al,$0x60;outl %eax,%dx;inw %dx,%ax;outw %ax,%dx;inl $4,%eax
push $5;push $500;pushw $5;pushw %ax;popw %cx;jmp *%REG;call *%REG;jmp *(%REG);call *4(%REG)
movhlps %xmm1,%xmm2;movlhps %xmm1,%xmm2;movntps %xmm1,(%eax);movntpd %xmm1,(%eax);movntdq %xmm1,(%eax);lddqu (%eax),%xmm1
movd %eax,%xmm1;movd %xmm1,%eax;movd (%eax),%xmm1;movd %xmm1,(%eax);movq %xmm1,%xmm2;movq (%eax),%xmm3;movq %xmm3,(%eax)
cvtsi2sd %eax,%xmm1;cvtsi2sdl (%eax),%xmm1;cvtsi2ss %ecx,%xmm2;cvttsd2si %xmm1,%eax;cvttss2si (%eax),%ecx;cvtsd2si %xmm1,%eax;cvtss2si %xmm1,%eax
movmskps %xmm1,%eax;movmskpd %xmm1,%eax;pmovmskb %xmm1,%eax;pinsrw $3,%eax,%xmm1;pinsrb $3,%eax,%xmm1;pinsrd $1,(%eax),%xmm1;pinsrd $1,%ecx,%xmm1;pextrb $3,%xmm1,%eax;pextrd $1,%xmm1,%eax;pextrd $1,%xmm1,(%eax)
fnstsw %ax;fnstsw (%eax);fstsw %ax;fstcw (%eax);fnstcw (%eax);fldcw (%eax);fnstenv (%eax);fldenv (%eax);fstenv (%eax);fnsave (%eax);frstor (%eax)
flds (%eax);fldl (%eax);fldt (%eax);fsts (%eax);fstl (%eax);fstps (%eax);fstpl 8(%eax);fstpt (%eax);filds (%eax);fildl (%eax);fildll (%eax);fildq (%eax);fists (%eax);fistl (%eax);fistps (%eax);fistpl (%eax);fistpll (%eax);fistpq (%eax)
fld %st(1);fld %st;fst %st(2);fstp %st(0);fstp %st(1);fxch;fxch %st(3);ffree %st(1);fucom;fucom %st(2);fucomp;fucomp %st(2);fcom;fcom %st(2);fcomp %st(3)
fcomi %st(1),%st;fcomip %st(1),%st;fucomi %st(2),%st;fucomip %st(2),%st;fcomi;fucompp;fcompp'''.replace('rep; movsl','rep;;movsl').replace('\n',';').replace(';;','\0').split(';')
L = [x.replace('\0','; ') for x in L]
for o in 'fadd fmul fsub fsubr fdiv fdivr'.split():
	L += [o+'s (%eax)', o+'l (%eax)', o+' %st(2),%st', o+' %st,%st(2)', o+'p', o+'p %st,%st(3)']
L += 'fcoms (%eax);fcoml (%eax);fcomps (%eax);fcompl (%eax)'.split(';')
L += 'fnclex fclex fninit finit fwait fnop fchs fabs ftst fxam fld1 fldl2t fldl2e fldpi fldlg2 fldln2 fldz f2xm1 fyl2x fptan fpatan fxtract fprem1 fdecstp fincstp fprem fyl2xp1 fsqrt fsincos frndint fscale fsin fcos'.split()
for o in 'not neg mul div idiv inc dec'.split():
	L += [o+'l %ecx', o+'b %cl', o+'w %cx', o+'l (%eax)', o+'b %ah']
for o in 'rol ror rcl rcr shl sal shr sar'.split():
	L += [o+'l $3,%ecx', o+'l $1,%ecx', o+'l %ecx', o+'l %cl,%edx', o+'b %cl,(%eax)', o+'w $3,%cx']
for c in cc:
	L += ['set'+c+' %cl', 'set'+c+' (%eax)', 'cmov'+c+' %ecx,%edx', 'cmov'+c+'l (%eax),%edx', 'cmov'+c+'w %cx,%dx']
sse = '''sqrtps sqrtpd sqrtss sqrtsd rsqrtps rsqrtss rcpps rcpss andps andpd andnps andnpd orps orpd xorps xorpd addps addpd addss addsd
mulps mulpd mulss mulsd subps subpd subss subsd minps minpd minss minsd divps divpd divss divsd maxps maxpd maxss maxsd ucomiss ucomisd comiss comisd
unpcklps unpcklpd unpckhps unpckhpd haddpd haddps cvtps2pd cvtpd2ps cvtss2sd cvtsd2ss cvtdq2ps cvtps2dq cvttps2dq cvtdq2pd cvttpd2dq cvtpd2dq
punpcklbw punpcklwd punpckldq packsswb pcmpgtb pcmpgtw pcmpgtd packuswb punpckhbw punpckhwd punpckhdq packssdw punpcklqdq punpckhqdq pcmpeqb pcmpeqw pcmpeqd
paddq pmullw psubusb psubusw pminub pand paddusb paddusw pmaxub pandn pavgb pavgw pmulhuw pmulhw psubsb psubsw pminsw por paddsb paddsw pmaxsw pxor pmuludq pmaddwd psadbw
psubb psubw psubd psubq paddb paddw paddd pshufb pmaddubsw ptest pabsb pabsw pabsd pmulld aesimc aesenc aesenclast aesdec aesdeclast
psrlw psrld psrlq psraw psrad psllw pslld psllq movaps movapd movups movupd movss movsd movdqa movdqu'''.split()
for o in sse:
	L += [o+' %xmm1,%xmm7', o+' 16(%eax,%ecx,4),%xmm2']
for o in 'movaps movapd movups movupd movss movsd movdqa movdqu movlps movlpd movhps movhpd'.split():
	L += [o+' %xmm2,(%eax)', o+' (%eax),%xmm2']
for o in 'cmpps cmppd cmpss cmpsd shufps shufpd pshufd pshufhw pshuflw roundps roundpd roundss roundsd palignr pclmulqdq aeskeygenassist'.split():
	L += [o+' $3,%xmm1,%xmm2', o+' $3,(%eax),%xmm2']
for o in 'psrlw psrld psrlq psraw psrad psllw pslld psllq psrldq pslldq'.split():
	L += [o+' $5,%xmm3']

def widen(s):
	"the addresses of amd64"
	return re.sub(r'\(([^)]*)\)', lambda m: '('+re.sub(r'%e', '%r', m.group(1))+')', s)

a6 = [widen(x).replace('%REG','%rax') for x in L]
a8 = [x.replace('%REG','%eax') for x in L]
a8 += 'pushl %eax;popl %ecx;pushl (%eax);popl (%eax);incl %eax;pushal;popal;pushfl;popfl;movl %fs:4,%eax;movl %gs:(%ecx),%eax;push %edi;pop %ebp'.split(';')
hi = []
for x in a6:
	y = x.replace('%eax','%r9d').replace('%ecx','%r10d').replace('%edx','%r12d').replace('%rax','%r13').replace('%rcx','%r14').replace('%rbp','%r11').replace('%xmm1','%xmm9').replace('%xmm2','%xmm12').replace('%rbx','%r12').replace('%dl','%r8b').replace('%bl','%sil')
	if y != x and not re.search(r'^(in|out)[bwl] |%[abcd]h|%st,|sysenter', y):
		hi.append(y)
a6 += hi
q = [x.replace('%eax','%rax').replace('%ecx','%rcx').replace('%edx','%r9') for x in alu if '%ecx' in x or '%eax' in x]
q = [re.sub(r'\(%rbx','(%r10',widen(x)) for x in q if 'l ' not in x.split('$')[0]]
a6 += q
a6 += '''movq $5,%rax;movq $-1,%r9;movq $0x123456789,%rax;movabsq $5,%r10;movabs $0x1234567890abcdef,%rcx;movq %rax,(%rcx);movq 8(%rsp),%r15;movq $-5,(%rax);movq $5,8(%r12)
bswapq %rax;bswap %r12;bsfq %rax,%rcx;bsrq %r9,%rcx;popcntq %rax,%r11;tzcntq (%rax),%rcx;cmpxchgq %rcx,(%rdx);xaddq %r9,(%rcx);cmpxchg16b (%rsi);lock cmpxchg16b (%r8);xchgq %rax,(%rcx)
imulq %rcx,%rdx;imulq $3,%rcx,%r9;imulq $300,(%rcx),%rdx;mulq %rcx;mulq (%rax);divq %r9;negq %rax;notq (%r9);incq %r9;decq (%rax);idivq 8(%rax)
shlq $3,%rcx;shrq %cl,%r9;sarq %rax;rolq $13,%rax;shldq $3,%rax,%rcx;shrdq %cl,%rax,%r9;btq $33,%rax;btsq %rax,(%rcx);btrq $40,(%rcx)
leaq 4(%rax,%rcx,2),%r9;leaq (%r12),%rax;leaq (%r13),%rax;leaq (%rsp),%rax;leaq (%r12,%r13,2),%rax;leaq 0x12345678(%r12),%rax;leal (%rax,%rax),%ecx
movzbq %al,%rcx;movzwq %ax,%rcx;movsbq %al,%rcx;movswq (%rax),%rcx;movslq %eax,%rcx;movslq (%rax),%r9;movsbl %sil,%eax;movb %sil,%al;movb %r9b,(%rax);movb %bpl,%spl;movzbl %dil,%eax;movzb %sil,%rax
cltq;cqto;cdqe;cqo;callq *%rax;jmpq *(%rax);syscall;swapgs;pushfq;popfq;leaveq;retq;movsq;rep movsq;rep stosq;repne scasq;lodsq;cmpsq
pushq %rax;popq %r9;push %r12;pushq (%rax);popq 8(%r9);pushq $5;pushq $500;pushw $5
movq %rax,%xmm1;movq %xmm1,%rax;movq %r9,%xmm9;movd %rax,%xmm1;cvtsi2sdq %rax,%xmm1;cvtsi2sd %r9,%xmm8;cvttsd2si %xmm1,%rax;cvttsd2siq %xmm9,%r9;cvtsi2ssq (%rax),%xmm1;pinsrq $1,%rax,%xmm1;pextrq $1,%xmm9,%rax
cmovneq %rax,%rcx;cmovlq (%rax),%r9;cmovbeq %r9,%rcx;testq %rax,%rax;testq $5,%r9;movbeq (%rax),%rcx;crc32q %rcx,%rax;crc32b (%rax),%rcx;rdrand %r9;rdrand %rax
movq %fs:0,%rax;movl %gs:0x14,%eax;movq %fs:(%rax),%rcx;movl %eax,%fs:8(%r9);movups %xmm1,%fs:(%rax)
addb %r9b,%sil;setne %sil;setb %r10b;cmpb $5,%dil;shrb $1,%sil;xaddb %sil,(%rax);cmpxchgb %dil,(%rax);notb %bpl'''.replace('\n',';').split(';')

def run(*c):
	return subprocess.run(c, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)

def dis(raw, bits):
	f = tmp+'/raw'
	open(f,'wb').write(raw)
	r = run('objdump','-D','-w','-b','binary','-m','i386:x86-64' if bits == 64 else 'i386', f).stdout
	out = []
	for l in r.splitlines():
		m = l.split('\t')
		if len(m) >= 3:
			out.append(re.sub(r'\s+',' ',m[2]).strip().replace('nopw 0x0(%rax,%rax,1)',''))
	return out

def gas(lst, bits):
	"every instruction between two marks, in one go; one by one if it fails"
	f = tmp+'/g.s'
	mark = '.byte 0xeb,0x6d,0x61,0x72,0x6b'
	open(f,'w').write('\n'.join(x+'\n'+mark for x in lst)+'\n')
	r = run('as','--%d'%bits,'-O0','-o',tmp+'/g.o',f)
	if r.returncode:
		bad = set(int(m) for m in re.findall(r'g\.s:(\d+): Error', r.stdout))
		drop = [lst[(b-1)//2] for b in bad]
		print('xcheck: GNU as refuses', drop)
		sys.exit(1)
	run('objcopy','-O','binary','-j','.text',tmp+'/g.o',tmp+'/g.bin')
	return open(tmp+'/g.bin','rb').read().split(b'\xebmark')[:-1]

def ours(lst, cc):
	f = tmp+'/k.c'
	mark = '.byte 0xeb,0x6d,0x61,0x72,0x6b'
	out = b''
	for i in range(0, len(lst), 100):
		body = '\n'.join(x+'\n'+mark for x in lst[i:i+100])
		open(f,'w').write('void f(void)\n{\n\t__asm__("%s");\n}\n' % body.replace('\n','\\n'))
		r = run(bin+'/'+cc,'-J','-p','-S',f)
		if 'asm:' in r.stdout:
			# find them all
			for x in lst[i:i+100]:
				open(f,'w').write('void f(void)\n{\n\t__asm__("%s");\n}\n' % x)
				r = run(bin+'/'+cc,'-J','-p','-S',f)
				m = re.search(r'asm: .*', r.stdout)
				if m:
					print('FAIL: %s: %s: %s' % (cc, x, m.group(0)))
					global bad
					bad += 1
			return None
		out += bytes(int(x)&255 for x in re.findall(r'BYTE\s+\$(-?\d+),', r.stdout))
	return out.split(b'\xebmark')[:-1]

bad = 0
env = dict(os.environ)
os.environ['PATH'] = bin+':'+env['PATH']
for lst, bits, cc6 in (a6, 64, '6c'), (a8, 32, '8c'):
	k = ours(lst, cc6)
	if k is None:
		continue
	g = gas(lst, bits)
	if len(g) != len(lst) or len(k) != len(lst):
		print('FAIL: %s: %d instructions, %d from gas, %d of ours' % (cc6, len(lst), len(g), len(k)))
		bad += 1
		continue
	if mode == '--control':
		k[7] = bytes([k[7][0]^8]) + k[7][1:]
	same = n = 0
	for x, a, b in zip(lst, g, k):
		if a == b:
			same += 1
			continue
		da, db = dis(a, bits), dis(b, bits)
		if da != db or not da or '(bad)' in ' '.join(db):
			print('FAIL: %s: %s: gas %s [%s], ours %s [%s]' % (cc6, x, a.hex(), '; '.join(da), b.hex(), '; '.join(db)))
			n += 1
	bad += n
	print('asm-xcheck: %s: %d instructions, %d the same bytes, %d another encoding, %d wrong' % (cc6, len(lst), same, len(lst)-same-n, n))
if mode == '--control':
	print('asm-xcheck: the control', 'fires' if bad == 2 else 'DOES NOT FIRE')
	sys.exit(bad != 2)
print('asm-xcheck: %d failures' % bad)
sys.exit(bad != 0)
PY
