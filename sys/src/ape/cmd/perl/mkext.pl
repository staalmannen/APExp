# mkext.pl -- perl's extensions, linked into perl
#
# Plan 9 has no dlopen, so an extension is a part of the perl binary or it
# does not exist.  miniperl runs this three times over the list below:
#
#	mkext.pl make $PERLSRC		ext/NAME/NAME.c, one directory each,
#					and Errno.pm, XSLoader.pm, DynaLoader.pm,
#					lib.pm in ext/lib
#	mkext.pl main $PERLSRC		perlmain.c, whose xs_init() names them
#	mkext.pl install $PERLSRC DIR	their .pm files
#
# The constants come from each extension's own Makefile.PL, run with a
# WriteMakefile() that does nothing.  To add an extension: a line in @ext
# and its NAME in EXTS in the mkfile (`main' compares the two).

# this file runs under miniperl, which has not been told of any library
my ($cmd, $src, $arg);
BEGIN {
	($cmd, $src, $arg) = @ARGV;
	unshift @INC, map { "$src/$_" }
		'ext/ExtUtils-Miniperl/lib', 'dist/ExtUtils-ParseXS/lib',
		'cpan/ExtUtils-Constant/lib', 'dist/Exporter/lib',
		'dist/PathTools/lib', 'dist/PathTools', 'dist/Carp/lib',
		'dist/constant/lib', 'cpan/Text-ParseWords/lib',
		'cpan/File-Path/lib', 'cpan/parent/lib', 'dist/base/lib', 'ext/re', 'cpan/Text-Tabs/lib',
		'lib';
	# the one that will be installed, not $PERLSRC's
	require './Config.pm';
	$INC{'Config.pm'} = './Config.pm';
	# a cross build runs an installed perl, and one from before `re' was
	# linked in cannot load it; ParseXS wants only the pragma
	*re::bootstrap = sub { 1 } if $^O eq 'plan9'
		&& defined &DynaLoader::boot_DynaLoader
		&& !defined &re::bootstrap;
}
use strict;
use warnings;

# module, its directory, the .pm that has the version, other C files, defines
my @ext = (
	['DynaLoader', 'ext/DynaLoader', undef, xs => 'dl_none.xs'],
	['attributes', 'ext/attributes', 'attributes.pm'],
	['B', 'ext/B', 'B.pm'],
	['Cwd', 'dist/PathTools', 'Cwd.pm',
		def => ['DOUBLE_SLASHES_SPECIAL 0']],
	['Data::Dumper', 'dist/Data-Dumper', 'Dumper.pm'],
	['Digest::MD5', 'cpan/Digest-MD5', 'MD5.pm'],
	['Digest::SHA', 'cpan/Digest-SHA', 'lib/Digest/SHA.pm'],
	['Fcntl', 'ext/Fcntl', 'Fcntl.pm'],
	['File::Glob', 'ext/File-Glob', 'Glob.pm', c => 'bsd_glob.c'],
	['Hash::Util', 'ext/Hash-Util', 'lib/Hash/Util.pm', def => ['PERL_EXT']],
	['IO', 'dist/IO', 'IO.pm', c => 'poll.c'],
	['List::Util', 'cpan/Scalar-List-Utils', 'lib/List/Util.pm',
		def => ['PERL_EXT']],
	['MIME::Base64', 'cpan/MIME-Base64', 'lib/MIME/Base64.pm'],
	['mro', 'ext/mro', 'mro.pm'],
	['Opcode', 'ext/Opcode', 'Opcode.pm'],
	# else it makes macros of <math.h>'s functions, which HUGE_VAL calls
	['POSIX', 'ext/POSIX', 'lib/POSIX.pm', def => ['Inf Inf', 'NaN NaN']],
	# a second copy of the regexp compiler and engine, with its debug output;
	# mkfile compiles re_*.c with the same three names
	['re', 'ext/re', 're.pm', def => [qw(PERL_EXT_RE_BUILD
		PERL_EXT_RE_DEBUG PERL_EXT PERL_EXT_RE_STATIC)],
		copy => [qw(regcomp.c regcomp_invlist.c regcomp_study.c
			regcomp_trie.c regcomp_debug.c regexec.c)]],
	['Socket', 'cpan/Socket', 'Socket.pm'],
	['Storable', 'dist/Storable', 'lib/Storable.pm'],
	['Sys::Hostname', 'ext/Sys-Hostname', 'Hostname.pm'],
	# what libap has; its Makefile.PL finds out with test programs
	['Time::HiRes', 'dist/Time-HiRes', 'HiRes.pm', const => 'fallback',
		def => [qw(TIME_HIRES_NANOSLEEP TIME_HIRES_CLOCK
			TIME_HIRES_CLOCK_GETTIME TIME_HIRES_CLOCK_GETRES
			TIME_HIRES_CLOCK_NANOSLEEP TIME_HIRES_CLOCKID_T
			TIME_HIRES_UTIME HAS_FUTIMENS HAS_UTIMENSAT
			TIME_HIRES_STAT_ST_XTIM), 'TIME_HIRES_STAT 4']],
	['Time::Piece', 'cpan/Time-Piece', 'Piece.pm'],
);

# no C in these
my @pure = qw(ext/ExtUtils-Miniperl ext/FileCache ext/File-Find ext/IPC-Open3
	ext/PerlIO-scalar ext/Pod-Html
	ext/Tie-Hash-NamedCapture ext/Tie-Memoize cpan/Config-Perl-V
	cpan/IO-Zlib cpan/Memoize cpan/Term-Cap dist/ExtUtils-ParseXS
	dist/Safe dist/if);

sub flat { my $n = shift; $n =~ s/:://g; $n }

sub slurp
{
	my $f = shift;
	open my $fh, '<', $f or die "$f: $!";
	binmode $fh;
	local $/;
	my $s = <$fh>;
	return defined $s ? $s : '';
}

sub spew
{
	my ($f, @s) = @_;
	open my $fh, '>', $f or die "$f: $!";
	binmode $fh;
	print $fh @s;
	close $fh or die "$f: $!";
}

sub ls
{
	my $d = shift;
	opendir my $dh, $d or die "$d: $!";
	return sort grep { !/^\./ } readdir $dh;
}

sub mkdirs
{
	my $p = '';
	for(split m,/,, shift){
		$p .= "$_/";
		mkdir $p, 0777 if $p ne '/' && !-d $p;
	}
}

# the numbers that $VERSION and $XS_VERSION get, as xs_version_bootcheck sees them
sub version
{
	my $s = slurp(shift);
	return ($1, $1) if $s =~ /^package\s+[\w:]+\s+([\d._]+);/m;
	my ($v) = $s =~ /^\s*(?:our\s+)?\$(?:\w+::)*VERSION\s*=\s*["']?([\d._]+)/m
		or die "no version";
	(my $xv = $v) =~ tr/_//d if $s !~ /\$XS_VERSION\s*=\s*\$VERSION/
		&& $s =~ /\$VERSION\s*=~\s*tr|\$VERSION\s*=\s*eval/;
	return ($v, defined $xv ? $xv : $v);
}

sub make
{
	require ExtUtils::ParseXS;
	require ExtUtils::Constant;
	require Cwd;
	my $top = Cwd::getcwd();
	my $abs = $src =~ m,^/, ? $src : "$top/$src";

	unshift @INC, "$abs/lib";
	s,^\Q$src\E/,$abs/, for @INC;
	for my $e (@ext){
		my ($mod, $dir, $pm, %o) = @$e;
		my $name = flat($mod);
		my $w = "$top/ext/$name";
		print "ext/$name\n";
		mkdirs($w);
		chdir $w or die "$w: $!";
		for my $f (ls("$abs/$dir")){
			spew($f, slurp("$abs/$dir/$f"))
				if $f =~ /^typemap$|\.(xs|[ch])$/ && -f "$abs/$dir/$f";
		}
		if(-d "$abs/$dir/src"){
			mkdirs("$w/src");
			spew("src/$_", slurp("$abs/$dir/src/$_"))
				for grep { /\.[ch]$/ } ls("$abs/$dir/src");
		}

		for my $f (@{$o{copy} || []}){
			(my $to = $f) =~ s/^reg/re_/;
			spew($to, slurp("$abs/$f"));
		}
		if(($o{const} || '') eq 'fallback'){
			spew($_, slurp("$abs/$dir/fallback/$_"))
				for 'const-c.inc', 'const-xs.inc';
		} elsif(-f "$abs/$dir/Makefile.PL"
		&& slurp("$abs/$dir/Makefile.PL") =~ /^WriteConstants/m){
			constants($abs, "$abs/$dir/Makefile.PL");
		}

		# Devel::PPPort's, for older perls than the one it is built with
		spew('ppport.h', "/* mkext.pl */\n");
		my ($xs) = $o{xs} || grep { /\.xs$/ } ls('.');
		my @map = grep { -f $_ } "$abs/lib/ExtUtils/typemap", "$w/typemap";
		my $p = ExtUtils::ParseXS->new;
		$p->process_file(filename => $xs, output => "$name.tmp",
			typemap => \@map, prototypes => 0, linenumbers => 0);
		die "$xs: errors\n" if $p->report_error_count;

		my @def = @{$o{def} || []};
		if(defined $pm){
			my ($v, $xv) = version("$abs/$dir/$pm");
			unshift @def, qq(VERSION "$v"), qq(XS_VERSION "$xv");
		}
		chdir $w;
		spew("$name.c", (map { "#define $_\n" } @def), slurp("$name.tmp"),
			$o{c} ? "\n#include \"$o{c}\"\n" : ());
		unlink "$name.tmp";
		chdir $top or die "$top: $!";
	}

	mkdirs("ext/lib");
	chdir "ext/lib" or die "ext/lib: $!";
	runpl("$abs/dist/XSLoader/XSLoader_pm.PL");
	runpl("$abs/ext/DynaLoader/DynaLoader_pm.PL");
	runpl("$abs/dist/lib/lib_pm.PL", sub { s/^chdir dirname\(\$0\);//m });
	errno("$abs/../../../include/ape/errno.h", "$abs/ext/Errno/Errno_pm.PL");
	chdir $top;
}

# run a Makefile.PL for its WriteConstants() alone
sub constants
{
	my ($abs, $f) = @_;
	no warnings 'once';
	$INC{'ExtUtils/MakeMaker.pm'} = $f;
	local *ExtUtils::MakeMaker::import = sub {
		no strict 'refs';
		*{caller() . '::WriteMakefile'} = sub {};
	};
	local $ENV{PERL_CORE} = 1;	# Socket asks the compiler nothing then
	local @ARGV = ('PERL_CORE=1');	# B: perl's own headers
	my $s = slurp($f);
	# B looks for them two directories up
	$s =~ s/File::Spec->catdir\(File::Spec->updir, File::Spec->updir\)/'$abs'/;
	{ package Makefile; eval "no strict; $s; 1" or die "$f: $@"; }
}

# Errno_pm.PL asks cpp for the numbers; the header is plain, so read it here
sub errno
{
	my ($h, $pl) = @_;
	my %e;

	for(split /\n/, slurp($h)){
		next unless /^#\s*define\s+(E\w+)\s+(\w+)/;
		$e{$1} = exists $e{$2} ? $e{$2} : $2;
	}
	die "$h: no errors\n" if keys %e < 50;
	spew('errno.out', map { qq("$_" [[$e{$_}]]\n) } sort keys %e);
	# no check of the architecture: /sys/lib/perl is every one's, and so is
	# <errno.h>
	local $ENV{PERL_BUILD_EXPAND_CONFIG_VARS} = 1;
	runpl($pl, sub {
		s/= get_files\(\);/= ('$h');/ or die "$pl: changed\n";
		s/open\(CPPO,"\$cpp < errno.c \|"\)/open(CPPO, '<', 'errno.out') or die "errno.out: \$!"/g
			or die "$pl: changed\n";
	});
	unlink 'errno.out';
}

# run one of the scripts that write a .pm into the current directory
my $pkg = 0;
sub runpl
{
	my ($f, $edit) = @_;
	local $_ = slurp($f);
	local $0 = $f;
	local @ARGV = ();
	$edit->() if $edit;
	$pkg++;
	eval "package Run$pkg; no strict; $_\n; 1" or die "$f: $@";
	select STDOUT;
}

sub main_c
{
	require ExtUtils::Miniperl;
	my %in = map { $_ => 1 } split ' ', $arg;
	my @no = grep { !delete $in{flat($_->[0])} } @ext;
	die "mkfile and mkext.pl differ: @{[map { flat($_->[0]) } @no]} @{[%in]}\n"
		if @no || %in;
	ExtUtils::Miniperl::writemain(\"perlmain.c", map { $_->[0] } @ext);
}

sub copy
{
	my ($from, $to) = @_;
	if(-d $from){
		copy("$from/$_", "$to/$_") for grep { !/\.t$/ && $_ ne 't' } ls($from);
		return;
	}
	(my $d = $to) =~ s,/[^/]*$,,;
	mkdirs($d);
	unlink $to;
	spew($to, slurp($from));
}

# lib/ is as it will be; a .pm beside it goes where its package line says
sub install
{
	for my $d ((map { $_->[1] } @ext), @pure){
		copy("$src/$d/lib", $arg) if -d "$src/$d/lib";
		for my $f (grep { /\.p(m|od)$/ } ls("$src/$d")){
			my ($p) = slurp("$src/$d/$f") =~ /^\s*package\s+([\w:]+)/m;
			next unless defined $p && $f =~ /\.pm$/;
			$p =~ s,::,/,g;
			copy("$src/$d/$f", "$arg/$p.pm");
		}
		(my $n = $d) =~ s,.*/,,;
		copy("$src/$d/$n", "$arg/$n") if $n eq 'B' || $n eq 'Memoize';
	}
	copy("ext/lib/$_", "$arg/$_") for ls('ext/lib');
}

{
	make => \&make, main => \&main_c, install => \&install,
}->{$cmd}->();
