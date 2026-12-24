/*
 * gzip, gunzip and zcat, with the options that scripts give to GNU's.
 *
 * Plan 9 has a gzip of its own, which knows none of `-d', `-dc' and
 * `--best': GNU tar's `z' and automake's `make dist' need them.  The
 * compression is zlib's.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include <zlib.h>

enum { Bufsz = 65536, Pathsz = 4096 };

static char *argv0;
static char *suffix = ".gz";
static int decompress, tostdout, force, keep, test, quiet, verbose, list;
static int noname = -1;		/* -n, or -N; by default what each does best */
static int recursive;
static int level = 6;
static int status;		/* 1 an error, 2 a warning */

static unsigned char ibuf[Bufsz], obuf[Bufsz];

static void
warn(char *name, char *why)
{
	fprintf(stderr, "%s: %s: %s\n", argv0, name, why);
	status = 1;
}

/* 0 at the end of the file, -1 if it failed */
static int
fill(int fd, char *name)
{
	int n;

	do
		n = read(fd, ibuf, sizeof ibuf);
	while(n < 0 && errno == EINTR);
	if(n < 0)
		warn(name, strerror(errno));
	return n;
}

static int
put(int fd, unsigned char *p, int n, char *name)
{
	int m;

	while(n > 0){
		m = write(fd, p, n);
		if(m < 0 && errno == EINTR)
			continue;
		if(m <= 0){
			warn(name, strerror(errno));
			return -1;
		}
		p += m;
		n -= m;
	}
	return 0;
}

static int
def(int in, int out, char *iname, char *oname, struct stat *st, long long *tot)
{
	z_stream z;
	gz_header h;
	char *base;
	int n, flush, r;

	memset(&z, 0, sizeof z);
	if(deflateInit2(&z, level, Z_DEFLATED, 15+16, 9, Z_DEFAULT_STRATEGY) != Z_OK){
		warn(iname, "out of memory");
		return -1;
	}
	memset(&h, 0, sizeof h);
	h.os = 3;
	if(noname != 1 && st != NULL && S_ISREG(st->st_mode)){
		base = strrchr(iname, '/');
		h.name = (Bytef*)(base ? base+1 : iname);
		h.time = st->st_mtime;
	}
	deflateSetHeader(&z, &h);
	r = 0;
	do{
		n = fill(in, iname);
		if(n < 0){
			r = -1;
			break;
		}
		flush = n == 0 ? Z_FINISH : Z_NO_FLUSH;
		z.next_in = ibuf;
		z.avail_in = n;
		do{
			z.next_out = obuf;
			z.avail_out = sizeof obuf;
			deflate(&z, flush);
			if(put(out, obuf, sizeof obuf - z.avail_out, oname) < 0){
				r = -1;
				break;
			}
		}while(z.avail_out == 0);
	}while(r == 0 && flush != Z_FINISH);
	tot[0] = z.total_in;
	tot[1] = z.total_out;
	deflateEnd(&z);
	return r;
}

/* out < 0: only test */
static int
inf(int in, int out, char *iname, char *oname, long long *tot)
{
	z_stream z;
	int n, r, e, members;

	memset(&z, 0, sizeof z);
	if(inflateInit2(&z, 15+16) != Z_OK){
		warn(iname, "out of memory");
		return -1;
	}
	tot[0] = tot[1] = 0;
	r = -1;
	e = Z_OK;
	members = 0;
	for(;;){
		if(z.avail_in == 0){
			n = fill(in, iname);
			if(n < 0)
				break;
			if(n == 0){
				/* between two members is a good place to end */
				if(members > 0 && z.total_in == 0)
					r = 0;
				else
					warn(iname, "unexpected end of file");
				break;
			}
			tot[0] += n;
			z.next_in = ibuf;
			z.avail_in = n;
		}
		/* tapes are padded with zeros */
		if(members > 0 && z.total_in == 0){
			while(z.avail_in > 0 && *z.next_in == 0){
				z.next_in++;
				z.avail_in--;
			}
			if(z.avail_in == 0)
				continue;
		}
		if(z.total_in == 0 && z.next_in[0] != 0x1f){
			if(members == 0){
				if(force && tostdout && decompress){
					/* zcat -f: as it is */
					do{
						if(put(out, z.next_in, z.avail_in, oname) < 0)
							break;
						tot[1] += z.avail_in;
						n = fill(in, iname);
						z.next_in = ibuf;
						z.avail_in = n > 0 ? n : 0;
					}while(n > 0);
					r = 0;
				}else
					warn(iname, "not in gzip format");
				break;
			}
			if(!quiet)
				fprintf(stderr, "%s: %s: decompression OK, "
					"trailing garbage ignored\n", argv0, iname);
			if(status == 0)
				status = 2;
			r = 0;
			break;
		}
		z.next_out = obuf;
		z.avail_out = sizeof obuf;
		e = inflate(&z, Z_NO_FLUSH);
		n = sizeof obuf - z.avail_out;
		tot[1] += n;
		if(out >= 0 && put(out, obuf, n, oname) < 0)
			break;
		if(e == Z_STREAM_END){
			members++;
			inflateReset(&z);
		}else if(e != Z_OK && !(e == Z_BUF_ERROR && z.avail_in == 0)){
			warn(iname, z.msg && strcmp(z.msg, "incorrect header check") == 0 ?
				"not in gzip format" : "invalid compressed data");
			break;
		}
	}
	inflateEnd(&z);
	return r;
}

static void
ratio(char *name, long long a, long long b, char *what)
{
	/* a compressed, b not */
	fprintf(stderr, "%s:\t%5.1f%%%s%s\n", name,
		b > 0 ? 100.0*(b-a)/b : 0.0, what[0] ? " -- replaced with " : "", what);
}

/* the size is in the last four bytes, modulo 2^32, as GNU's is */
static void
listone(int fd, char *name, struct stat *st)
{
	unsigned char b[4];
	unsigned long u;
	static int head;

	if(!head && !quiet)
		printf("%19s %19s  ratio uncompressed_name\n", "compressed", "uncompressed");
	head = 1;
	if(lseek(fd, -4, SEEK_END) < 0 || read(fd, b, 4) != 4){
		warn(name, "not in gzip format");
		return;
	}
	u = b[0] | b[1]<<8 | b[2]<<16 | (unsigned long)b[3]<<24;
	printf("%19lld %19lld %5.1f%% %.*s\n", (long long)st->st_size, (long long)u,
		u > 0 ? 100.0*((double)u-st->st_size)/u : 0.0,
		(int)(strlen(name) - (strlen(name) > strlen(suffix) ? strlen(suffix) : 0)), name);
}

/* NAME.gz -> NAME, NAME.tgz -> NAME.tar; 0 if it is none of these */
static int
strip(char *in, char *out)
{
	static char *tab[][2] = {
		{".gz", ""}, {".z", ""}, {".Z", ""}, {"-gz", ""},
		{".tgz", ".tar"}, {".taz", ".tar"}, {".svgz", ".svg"},
	};
	int i, n, m;

	n = strlen(in);
	m = strlen(suffix);
	if(n > m && strcmp(in+n-m, suffix) == 0){
		sprintf(out, "%.*s", n-m, in);
		return 1;
	}
	for(i = 0; i < sizeof tab/sizeof tab[0]; i++){
		m = strlen(tab[i][0]);
		if(n > m && strcmp(in+n-m, tab[i][0]) == 0){
			sprintf(out, "%.*s%s", n-m, in, tab[i][1]);
			return 1;
		}
	}
	return 0;
}

static void
dofile(char *name)
{
	char path[Pathsz], oname[Pathsz+8], cmd[Pathsz+16];
	struct stat st, ost;
	struct utimbuf ut;
	long long tot[2];
	int in, out, r, n;
	FILE *p;

	if(strcmp(name, "-") == 0){
		if(list){
			warn("stdin", "cannot list a pipe");
			return;
		}
		if(!decompress && !force && isatty(1)){
			fprintf(stderr, "%s: compressed data not written to a terminal. "
				"Use -f to force compression.\n", argv0);
			status = 1;
			return;
		}
		if(decompress)
			r = inf(0, test ? -1 : 1, "stdin", "stdout", tot);
		else
			r = def(0, 1, "stdin", "stdout", NULL, tot);
		if(r == 0 && verbose)
			ratio("stdin", tot[decompress ? 0 : 1], tot[decompress ? 1 : 0], "");
		return;
	}
	if(strlen(name) + strlen(suffix) >= sizeof path){
		warn(name, "name too long");
		return;
	}
	strcpy(path, name);
	if(stat(path, &st) < 0){
		if(decompress){
			strcat(path, suffix);
			if(stat(path, &st) < 0){
				warn(path, strerror(ENOENT));
				return;
			}
		}else{
			warn(name, strerror(errno));
			return;
		}
	}
	if(S_ISDIR(st.st_mode)){
		if(recursive){
			/* ls: a DIR would stay open for every level */
			snprintf(cmd, sizeof cmd, "ls -A '%s'", path);
			if(strchr(path, '\'') != NULL || (p = popen(cmd, "r")) == NULL){
				warn(name, "cannot read the directory");
				return;
			}
			n = strlen(path);
			while(fgets(oname, sizeof oname, p) != NULL){
				oname[strcspn(oname, "\n")] = 0;
				if(n + 1 + strlen(oname) < sizeof path){
					sprintf(path + n, "/%s", oname);
					dofile(path);
					path[n] = 0;
				}
			}
			pclose(p);
			return;
		}
		if(!quiet)
			fprintf(stderr, "%s: %s is a directory -- ignored\n", argv0, name);
		if(status == 0)
			status = 2;
		return;
	}
	if(!tostdout && !test && !list){
		if(decompress){
			if(!strip(path, oname)){
				if(!quiet)
					fprintf(stderr, "%s: %s: unknown suffix -- ignored\n",
						argv0, path);
				if(status == 0)
					status = 2;
				return;
			}
		}else{
			n = strlen(path) - strlen(suffix);
			if(!force && n > 0 && strcmp(path+n, suffix) == 0){
				if(!quiet)
					fprintf(stderr, "%s: %s already has %s suffix -- unchanged\n",
						argv0, path, suffix);
				if(status == 0)
					status = 2;
				return;
			}
			sprintf(oname, "%s%s", path, suffix);
		}
		if(!force && stat(oname, &ost) == 0){
			warn(oname, "already exists; not overwritten");
			return;
		}
	}
	in = open(path, O_RDONLY);
	if(in < 0){
		warn(path, strerror(errno));
		return;
	}
	if(list){
		listone(in, path, &st);
		close(in);
		return;
	}
	if(test)
		out = -1;
	else if(tostdout){
		out = 1;
		strcpy(oname, "stdout");
	}else{
		out = open(oname, O_WRONLY|O_CREAT|O_TRUNC, st.st_mode & 0777);
		if(out < 0){
			warn(oname, strerror(errno));
			close(in);
			return;
		}
	}
	if(decompress)
		r = inf(in, out, path, oname, tot);
	else
		r = def(in, out, path, oname, &st, tot);
	close(in);
	if(out > 1){
		if(close(out) < 0){
			warn(oname, strerror(errno));
			r = -1;
		}
		if(r < 0){
			unlink(oname);
			return;
		}
		ut.actime = st.st_atime;
		ut.modtime = st.st_mtime;
		utime(oname, &ut);
		if(!keep && unlink(path) < 0)
			warn(path, strerror(errno));
	}
	if(r < 0)
		return;
	if(verbose && test)
		fprintf(stderr, "%s:\t OK\n", path);
	else if(verbose)
		ratio(path, tot[decompress ? 0 : 1], tot[decompress ? 1 : 0],
			out > 1 ? oname : "");
}

static void
usage(FILE *f)
{
	fprintf(f, "usage: %s [-cdfhklnNqrtvV123456789] [-S suffix] [file ...]\n"
		"  -c, --stdout      write on standard output, keep the files\n"
		"  -d, --decompress  decompress\n"
		"  -f, --force       overwrite; compress to a terminal\n"
		"  -k, --keep        keep the files\n"
		"  -l, --list        list compressed files\n"
		"  -n, --no-name     no name and time in what is compressed\n"
		"  -N, --name        name and time (as by default)\n"
		"  -q, --quiet       no warnings\n"
		"  -r, --recursive   the files in directories\n"
		"  -S, --suffix=SUF  SUF for .gz\n"
		"  -t, --test        test compressed files\n"
		"  -v, --verbose     say what is done\n"
		"  -1, --fast ... -9, --best\n", argv0);
}

static void
version(void)
{
	printf("gzip (APExp) with zlib %s\n", zlibVersion());
	exit(0);
}

static void
option(int c)
{
	switch(c){
	case 'a': case 'D': case 'T':	/* -D and -T are Plan 9's */
		break;
	case 'c': tostdout = 1; break;
	case 'd': decompress = 1; break;
	case 'f': force = 1; break;
	case 'h': usage(stdout); exit(0);
	case 'k': keep = 1; break;
	case 'l': list = decompress = 1; break;
	case 'n': noname = 1; break;
	case 'N': noname = 0; break;
	case 'q': quiet = 1; verbose = 0; break;
	case 'r': recursive = 1; break;
	case 't': test = decompress = 1; break;
	case 'v': verbose = 1; quiet = 0; break;
	case 'V': case 'L': version();
	default:
		if(c >= '1' && c <= '9'){
			level = c - '0';
			break;
		}
		fprintf(stderr, "%s: invalid option -- '%c'\n", argv0, c);
		usage(stderr);
		exit(1);
	}
}

static struct { char *name; int c; } longopt[] = {
	{"ascii", 'a'}, {"stdout", 'c'}, {"to-stdout", 'c'}, {"decompress", 'd'},
	{"uncompress", 'd'}, {"force", 'f'}, {"help", 'h'}, {"keep", 'k'},
	{"list", 'l'}, {"license", 'L'}, {"no-name", 'n'}, {"name", 'N'},
	{"quiet", 'q'}, {"silent", 'q'}, {"recursive", 'r'}, {"rsyncable", 'a'},
	{"synchronous", 'a'}, {"test", 't'}, {"verbose", 'v'}, {"version", 'V'},
	{"fast", '1'}, {"best", '9'},
};

static void
longoption(char *s)
{
	int i, j, n;

	n = strlen(s);
	j = -1;
	for(i = 0; i < sizeof longopt/sizeof longopt[0]; i++){
		if(strcmp(s, longopt[i].name) == 0){
			j = i;
			break;
		}
		if(strncmp(s, longopt[i].name, n) == 0)	/* abbreviated */
			j = j < 0 ? i : -2;
	}
	if(j < 0){
		fprintf(stderr, "%s: unrecognized option '--%s'\n", argv0, s);
		usage(stderr);
		exit(1);
	}
	option(longopt[j].c);
}

static void
setsuffix(char *s)
{
	if(s == NULL || s[0] == 0 || strlen(s) > 30 || strchr(s, '/') != NULL){
		fprintf(stderr, "%s: invalid suffix '%s'\n", argv0, s ? s : "");
		exit(1);
	}
	suffix = s;
}

/* one word of options; *next is the word after it, which -S may take */
static int
word(char *s, char *next)
{
	if(s[1] == '-'){
		if(strncmp(s, "--suffix", 8) == 0 && (s[8] == '=' || s[8] == 0)){
			setsuffix(s[8] ? s+9 : next);
			return s[8] == 0;
		}
		longoption(s+2);
		return 0;
	}
	while(*++s){
		if(*s == 'S'){
			setsuffix(s[1] ? s+1 : next);
			return s[1] == 0;
		}
		option(*s);
	}
	return 0;
}

int
main(int argc, char **argv)
{
	int i, n, files, opts;
	char *e, *w;

	e = strrchr(argv[0], '/');
	argv0 = e ? e+1 : argv[0];
	if(strcmp(argv0, "gunzip") == 0 || strcmp(argv0, "uncompress") == 0)
		decompress = 1;
	else if(strcmp(argv0, "zcat") == 0 || strcmp(argv0, "gzcat") == 0)
		decompress = tostdout = 1;

	/* of the options in $GZIP, as GNU's does, only the harmless */
	if((e = getenv("GZIP")) != NULL && (e = strdup(e)) != NULL)
		for(w = strtok(e, " \t\n"); w != NULL; w = strtok(NULL, " \t\n"))
			if(w[0] == '-' && w[1] >= '1' && w[1] <= '9' && w[2] == 0
			|| strcmp(w, "-n") == 0 || strcmp(w, "--best") == 0
			|| strcmp(w, "--fast") == 0 || strcmp(w, "--no-name") == 0)
				word(w, NULL);

	/* options may come after files */
	files = 0;
	opts = 1;
	for(i = 1; i < argc; i++){
		if(opts && strcmp(argv[i], "--") == 0){
			opts = 0;
			continue;
		}
		if(opts && argv[i][0] == '-' && argv[i][1] != 0){
			n = word(argv[i], argv[i+1]);
			i += n;
		}else
			argv[++files] = argv[i];
	}
	if(files == 0)
		dofile("-");
	for(i = 1; i <= files; i++)
		dofile(argv[i]);
	if(fflush(stdout) != 0)
		status = 1;
	return status;
}
