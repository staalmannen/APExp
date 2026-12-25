# perl-ext-test.pl -- the extensions that sys/src/ape/cmd/perl links in
#
#	perl perl-ext-test.pl
#
# There is no dlopen, so before mkext.pl perl had none of them, and `use
# Fcntl', `use POSIX' or `use List::Util' failed. autoconf and automake need
# most of these. The exit status is the number of failures; a perl elsewhere
# passes it too.
use strict;
use warnings;

my $fails = 0;
my $tmp = ($ENV{TMPDIR} || '/tmp') . "/plext.$$";

sub check
{
	my ($name, $ok) = @_;
	print $ok ? "PASS" : "FAIL", ": $name\n";
	$fails++ unless $ok;
}

# each on its own, so that one that does not load hides no other
sub try
{
	my ($name, $code) = @_;
	my $ok = eval $code;
	print "\t$@" if $@;
	check($name, $ok);
}

$| = 1;

try('Fcntl', q{use Fcntl qw(:DEFAULT :flock :seek :mode);
	O_CREAT() != 0 && LOCK_EX() == 2 && SEEK_END() == 2 && S_ISDIR((stat '.')[2])});
try('Fcntl: sysopen O_EXCL', q{use Fcntl;
	(sysopen(my $a, $tmp, O_RDWR|O_CREAT|O_EXCL) ? 1 : 0) == 1
	&& !sysopen(my $b, $tmp, O_RDWR|O_CREAT|O_EXCL) && $!{EEXIST}});
unlink $tmp;
try('Errno', q{use Errno qw(ENOENT :POSIX);
	!open(my $f, '<', '/no/such') && $! == ENOENT && $!{ENOENT} && !$!{EPERM}});
try('re, pragma', q{use re 'eval'; my $c = 'b+'; 'abbc' =~ /a(??{ $c })c/});
try('re, functions', q{use re qw(is_regexp regexp_pattern);
	is_regexp(qr/x/) && (regexp_pattern(qr/a.b/i))[1] =~ /i/});
try('re, the engine with debug output', q{open(my $e, '>&', \*STDERR) or die $!;
	open(STDERR, '>', $tmp) or die $!;
	my $ok = eval q{use re 'debug'; 'xabcabcy' =~ /(?:abc){2}(y|z)$/ && $1 eq 'y'};
	open(STDERR, '>&', $e) or die $!;
	$ok && -s $tmp > 100});
unlink $tmp;
try('Text::Wrap', q{use Text::Wrap; $Text::Wrap::columns = 11;
	wrap('', ' ', 'hello big world') eq "hello big\n world"});
try('IO::File', q{use IO::File;
	my $f = IO::File->new($tmp, 'w') or die $!;
	$f->print("one\ntwo\n"); $f->close or die $!;
	$f = IO::File->new($tmp, 'r'); my @l = $f->getlines; $f->close;
	@l == 2 && $l[1] eq "two\n"});
unlink $tmp;
try('IO::Pipe, fork, wait', q{use IO::Pipe;
	my $p = IO::Pipe->new; my $pid = fork;
	if(!$pid){ $p->writer; print $p "child\n"; close $p; require POSIX; POSIX::_exit(3); }
	$p->reader; my $l = <$p>; waitpid $pid, 0;
	$l eq "child\n" && $? >> 8 == 3});
try('IO::Select', q{use IO::Select; use IO::Handle;
	pipe(my $r, my $w) or die $!; $w->autoflush(1);
	my $s = IO::Select->new($r);
	my $before = $s->can_read(0); print $w "x";
	!$before && $s->can_read(5)});
try('POSIX: floor, strtol, strftime', q{use POSIX ();
	POSIX::floor(-1.5) == -2 && (POSIX::strtol('0x1f', 16))[0] == 31
	&& POSIX::strftime('%Y-%m-%d', gmtime 86400) eq '1970-01-02'});
try('POSIX: limits', q{use POSIX qw(DBL_MAX DBL_EPSILON INT_MAX HUGE_VAL);
	INT_MAX == 2147483647 && 1 + DBL_EPSILON > 1 && HUGE_VAL > DBL_MAX});
try('POSIX: sigaction', q{use POSIX qw(:signal_h); my $n = 0;
	sigaction(SIGUSR1, POSIX::SigAction->new(sub { $n++ })) or die $!;
	kill USR1 => $$; select undef, undef, undef, 0.1; $n == 1});
try('POSIX: dup2, uname', q{use POSIX ();
	defined POSIX::dup2(1, 9) && POSIX::close(9) && (POSIX::uname())[0] ne ''});
# perl's own signal table: it had the numbers of Linux
try('signal names are those of <signal.h>', q{use POSIX (); use Config;
	my %n; @n{split ' ', $Config{sig_name}} = split ' ', $Config{sig_num};
	$n{TERM} == POSIX::SIGTERM() && $n{CHLD} == POSIX::SIGCHLD()
	&& $n{PIPE} == POSIX::SIGPIPE() && $n{ALRM} == POSIX::SIGALRM()});
try('kill TERM kills with TERM', q{use POSIX ();
	my $pid = fork; if(!$pid){ sleep 20; POSIX::_exit(0) }
	select undef, undef, undef, 0.3;
	kill TERM => $pid; waitpid $pid, 0; ($? & 127) == POSIX::SIGTERM()});
try('$SIG{ALRM}', q{my $n = 0; local $SIG{ALRM} = sub { $n = 1 };
	alarm 1; select undef, undef, undef, 3; $n});
try('File::Glob, glob()', q{use File::Glob ':bsd_glob';
	mkdir $tmp or die $!;
	for(qw(b.c a.c a.h)){ open my $f, '>', "$tmp/$_" or die $! }
	my @g = glob "$tmp/*.c"; my @b = bsd_glob "$tmp/{a,b}.c";
	unlink glob "$tmp/*"; rmdir $tmp or die $!;
	"@g" eq "$tmp/a.c $tmp/b.c" && @b == 2});
try('File::Temp', q{use File::Temp qw(tempfile tempdir);
	my $d = tempdir(CLEANUP => 1); my ($h, $n) = tempfile(DIR => $d);
	print $h "x"; close $h; -s $n == 1});
try('File::Find', q{use File::Find; my $n = 0;
	mkdir $tmp; mkdir "$tmp/d"; open my $f, '>', "$tmp/d/f"; close $f;
	find(sub { $n++ }, $tmp); unlink "$tmp/d/f"; rmdir "$tmp/d"; rmdir $tmp; $n == 3});
try('Cwd', q{use Cwd qw(getcwd abs_path); getcwd() =~ m,^/, && abs_path('.') eq getcwd()});
try('List::Util', q{use List::Util qw(first sum max reduce uniq shuffle);
	sum(1..10) == 55 && max(3, 9, 2) == 9 && first { $_ > 4 } (1..9)
	and (reduce { $a * $b } 1..5) == 120 && uniq(1, 1, 2) == 2});
try('Scalar::Util', q{use Scalar::Util qw(blessed reftype looks_like_number weaken);
	my $o = bless [], 'X'; my $w = $o; weaken $w; undef $o;
	!defined $w && looks_like_number('1e5') && !looks_like_number('x')});
try('Data::Dumper', q{use Data::Dumper; $Data::Dumper::Sortkeys = 1;
	$Data::Dumper::Indent = 0; Dumper({ a => [1, 'x'], b => undef })
	eq q($VAR1 = {'a' => [1,'x'],'b' => undef};)});
try('Storable', q{use Storable qw(dclone nstore retrieve);
	my $d = { a => [1 .. 5], n => 1.5, big => 2**40 };
	nstore($d, $tmp); my $r = retrieve($tmp); unlink $tmp; my $c = dclone($d);
	$r->{big} == 2**40 && $c->{a}[4] == 5 && $r->{n} == 1.5});
try('Digest::MD5', q{use Digest::MD5 'md5_hex';
	md5_hex('abc') eq '900150983cd24fb0d6963f7d28e17f72'
	&& md5_hex('a' x 1000) eq 'cabe45dcc9ae5b66ba86600cca6b8ba8'});
try('Digest::SHA', q{use Digest::SHA qw(sha1_hex sha256_hex sha512_hex);
	sha1_hex('abc') eq 'a9993e364706816aba3e25717850c26c9cd0d89d'
	&& sha256_hex('abc') eq 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'
	&& sha512_hex('abc') =~ /^ddaf35a193617aba.*a54ca49f$/});
try('MIME::Base64', q{use MIME::Base64;
	encode_base64('Hello, World', '') eq 'SGVsbG8sIFdvcmxk'
	&& decode_base64('SGVsbG8=') eq 'Hello'});
try('Time::HiRes', q{use Time::HiRes qw(time sleep usleep);
	my $t = time; sleep 0.2; usleep 100000; my $e = time - $t; $e > 0.25 && $e < 3});
try('Time::Piece', q{use Time::Piece;
	Time::Piece->strptime('2024-02-29', '%Y-%m-%d')->yday == 59});
try('Socket', q{use Socket;
	inet_ntoa(inet_aton('127.0.0.1')) eq '127.0.0.1'
	&& (unpack_sockaddr_in(pack_sockaddr_in(80, INADDR_LOOPBACK)))[0] == 80});
try('Sys::Hostname', q{use Sys::Hostname; hostname() ne ''});
try('Hash::Util', q{use Hash::Util 'lock_keys'; my %h = (a => 1); lock_keys(%h);
	!eval { $h{b} = 1; 1 }});
try('B', q{use B 'svref_2object'; svref_2object(\&check)->GV->NAME eq 'check'});
try('mro, attributes', q{use mro 'c3'; use attributes;
	@{mro::get_linear_isa('IO::File')} >= 3});
try('Safe, Opcode', q{use Safe; my $s = Safe->new;
	$s->reval('2+3') == 5 && !defined $s->reval('system "true"') && $@ =~ /trapped/});
try('named captures', q{'k=v' =~ /(?<k>\w)=(?<v>\w)/; $+{k} . $+{v} eq 'kv'
	&& do { require Tie::Hash::NamedCapture; 1 }});
try('open to a string', q{open my $f, '<', \"a\nb\n" or die $!; my @l = <$f>; @l == 2});
try('IPC::Open3', q{use IPC::Open3; my $p = open3(my $in, my $out, undef, 'cat');
	print $in "hi\n"; close $in; my $l = <$out>; waitpid $p, 0; $l eq "hi\n"});
try('JSON::PP', q{use JSON::PP; decode_json('{"a":[1,2]}')->{a}[1] == 2});

print "perl-ext-test: $fails failure(s)\n";
exit $fails;
