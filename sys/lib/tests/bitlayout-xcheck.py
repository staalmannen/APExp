#!/usr/bin/env python3
# bitlayout-xcheck -- does kencc lay out bit-fields as gcc does? Host, GATES.
#
#	hostkencc/hostkencc.sh && python3 bitlayout-xcheck.py [seed [structs]]
#
# Random structs of bit-fields, unnamed ones, zero widths and ordinary members
# go through gcc -m64 and 6c -J, gcc -m32 and 8c -J; the sizes and alignments
# must be the same. With CPFE=path-of-a-cpfe-for-this-machine EDG's front end
# is asked as well: it folds its own sizes into the C that kencc compiles, and
# a rule that only one of the two knows is memory written by the wrong name.
# `--control' leaves out -J: kencc must then refuse some and differ in the others.
#
# sualign-model.py and bitinit-model.py ask models of functions that are gone
# since 0.8 (`follow', gbitagg()); this asks the compiler.
import os, random, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
BIN = os.path.join(HERE, 'hostkencc', 'out', 'bin')
args = [a for a in sys.argv[1:] if a != '--control']
CONTROL = '--control' in sys.argv
random.seed(int(args[0]) if args else 1)
N = int(args[1]) if len(args) > 1 else 1500
if not os.path.exists(os.path.join(BIN, '6c')):
	sys.exit('no %s/6c: run hostkencc/hostkencc.sh' % BIN)

T = [('char', 8), ('unsigned char', 8), ('short', 16), ('unsigned short', 16),
	('int', 32), ('unsigned', 32), ('long long', 64), ('unsigned long long', 64)]

def struct(i):
	m, named = [], 0
	for j in range(random.randint(1, 6)):
		t, w = random.choice(T)
		r = random.random()
		if r < .3:
			m.append('%s m%d;' % (random.choice(['char', 'short', 'int', 'double', 'long long']), j))
		elif r < .4:
			m.append('%s : %d;' % (t, random.randint(1, w)))
			continue
		elif r < .47:
			m.append('%s : 0;' % t)
			continue
		else:
			m.append('%s b%d : %d;' % (t, j, random.randint(1, w)))
		named = 1
	if not named:
		m.append('int m9;')
	return 'struct S%d { %s };' % (i, ' '.join(m))

S = [struct(i) for i in range(N)]
d = tempfile.mkdtemp()
def src(name, al):
	with open(os.path.join(d, name), 'w') as f:
		f.write('\n'.join(S) + '\nint z[] = {\n' + ',\n'.join(
			'sizeof(struct S%d)*100 + %s(struct S%d)' % (i, al, i) for i in range(N)) + ' };\n')
src('l.c', '_Alignof')
src('l.cpp', 'alignof')

def gcc(m):
	s = subprocess.run(['gcc', '-w', m, '-S', '-o', '-', 'l.c'], cwd=d, capture_output=True, text=True, check=True).stdout
	return [int(x) for x in re.findall(r'\.long\s+(\d+)', s[s.index('\nz:'):])[:N]]
def kencc(c):
	s = subprocess.run([os.path.join(BIN, c)] + ([] if CONTROL else ['-J']) + ['-n', '-S', 'l.c'], cwd=d, capture_output=True, text=True).stdout
	v = {int(a): int(b) for a, b in re.findall(r'DATA\s+z\+(\d+)\(SB\)/4,\$(-?\d+)', s)}
	for l in [l for l in s.split('\n') if l.startswith('l.c:')][:3]:
		print('    ' + l)
	return [v.get(4*i, 0) for i in range(N)]
def cpfe(t):
	subprocess.run([os.environ['CPFE'], '--c++14', '--target', t, '--clear_flag=use_predefined_macro_file',
		'--gen_c_file_name=e.c', 'l.cpp'], cwd=d, capture_output=True)
	s = re.sub(r'(?m)^#.*$', '', open(os.path.join(d, 'e.c')).read())
	return [int(x) for x in re.findall(r'\d+', re.search(r'int z\[\d+\] = \{([^;]*)\}', s).group(1))]

bad = 0
def compare(what, a, b):
	global bad
	x = [i for i in range(N) if a[i] != b[i]]
	print('%-14s %d structs, %d differ' % (what, N, len(x)))
	for i in sorted(x, key=lambda i: len(S[i]))[:3]:
		print('    %s gcc %d/%d, not %d/%d' % ((S[i],) + divmod(a[i], 100) + divmod(b[i], 100)))
	bad += len(x) != 0

for m, k, t in [('-m64', '6c', 'win64'), ('-m32', '8c', 'win32')]:
	g = gcc(m)
	compare('gcc%s %s' % (m, k), g, kencc(k))
	if 'CPFE' in os.environ:
		compare('gcc%s cpfe' % m, g, cpfe(t))
if CONTROL:
	print('control: ' + ('fires' if bad else 'DID NOT FIRE'))
	sys.exit(not bad)
sys.exit(bad)
