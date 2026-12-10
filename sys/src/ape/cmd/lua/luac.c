/*
 * luac for APExp -- a Lua 5.5 compiler built on the PUBLIC API only.
 *
 * Why this file exists: upstream's luac.c ships in the release tarball
 * and NOT in the github repository that sys/src/external/lua was taken
 * from, so the only luac.c in this tree was lhf's standalone one for
 * Lua 5.3 (sys/src/external/luac, `luac.c,v 1.74 2015`).  It reaches
 * into Lua's internals -- `L->top+(i)` and the Proto layout -- and Lua
 * 5.5 changed both: `L->top` is a StkIdRel UNION now, so kencc answered
 * `incompatible types: "UNION _6_" and "INT" for op "ADD"`.
 *
 * Everything here goes through lua.h/lauxlib.h, so it cannot drift out
 * of step with the library again.  What that costs, said plainly:
 *   -l (the bytecode listing) needs the internal Proto layout and the
 *      opcode table, and is refused rather than approximated;
 *   several input files cannot be COMBINED into one chunk, which also
 *      needs internals -- with more than one file, -p checks them all
 *      and anything else is refused.
 * Compile (`luac file.lua`, `-o`), strip (`-s`), parse-only (`-p`) and
 * `-v` behave as upstream's do, and `-` reads standard input.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lua.h"
#include "lauxlib.h"

#define PROGNAME	"luac"
#define OUTPUT		"luac.out"

static const char *progname = PROGNAME;
static const char *output = OUTPUT;
static int dumping = 1;
static int stripping = 0;

static void
fatal(const char *message)
{
	fprintf(stderr, "%s: %s\n", progname, message);
	exit(EXIT_FAILURE);
}

static void
usage(const char *message)
{
	if (*message == '-')
		fprintf(stderr, "%s: unrecognized option '%s'\n", progname, message);
	else
		fprintf(stderr, "%s: %s\n", progname, message);
	fprintf(stderr,
	  "usage: %s [options] [filenames]\n"
	  "Available options are:\n"
	  "  -o name  output to file 'name' (default is \"%s\")\n"
	  "  -p       parse only\n"
	  "  -s       strip debug information\n"
	  "  -v       show version information\n"
	  "  --       stop handling options\n"
	  "  -        stop handling options and process stdin\n"
	  "(-l and combining several files are not supported by this luac)\n",
	  progname, OUTPUT);
	exit(EXIT_FAILURE);
}

static int
doargs(int argc, char *argv[])
{
	int i, version = 0;

	if (argv[0] != NULL && *argv[0] != 0)
		progname = argv[0];
	for (i = 1; i < argc; i++) {
		if (*argv[i] != '-')
			break;
		else if (strcmp(argv[i], "--") == 0) {
			++i;
			break;
		} else if (strcmp(argv[i], "-") == 0)
			break;
		else if (strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "-l-") == 0)
			usage("the listing option -l needs Lua's internals and is not supported");
		else if (strcmp(argv[i], "-o") == 0) {
			output = argv[++i];
			if (output == NULL || *output == 0
			    || (*output == '-' && output[1] != 0))
				usage("'-o' needs argument");
			if (strcmp(argv[i], "-") == 0)
				output = NULL;
		} else if (strcmp(argv[i], "-p") == 0)
			dumping = 0;
		else if (strcmp(argv[i], "-s") == 0)
			stripping = 1;
		else if (strcmp(argv[i], "-v") == 0)
			++version;
		else
			usage(argv[i]);
	}
	if (i == argc && version) {
		printf("%s\n", LUA_COPYRIGHT);
		exit(EXIT_SUCCESS);
	}
	if (version)
		printf("%s\n", LUA_COPYRIGHT);
	return i;
}

static int
writer(lua_State *L, const void *p, size_t size, void *u)
{
	(void)L;
	return (fwrite(p, size, 1, (FILE *)u) != 1) && (size != 0);
}

struct job {
	int argc;
	char **argv;
};

static int
pmain(lua_State *L)
{
	struct job *j = (struct job *)lua_touserdata(L, 1);
	int i;

	if (!lua_checkstack(L, j->argc))
		fatal("too many input files");
	for (i = 0; i < j->argc; i++) {
		const char *name = strcmp(j->argv[i], "-") == 0 ? NULL : j->argv[i];
		if (luaL_loadfile(L, name) != LUA_OK)
			fatal(lua_tostring(L, -1));
	}
	if (dumping) {
		FILE *f = (output == NULL) ? stdout : fopen(output, "wb");
		if (f == NULL) {
			perror(output);
			exit(EXIT_FAILURE);
		}
		lua_dump(L, writer, f, stripping);
		if (ferror(f) || fclose(f) != 0) {
			perror(output == NULL ? "(stdout)" : output);
			exit(EXIT_FAILURE);
		}
	}
	return 0;
}

int
main(int argc, char *argv[])
{
	lua_State *L;
	struct job j;
	int i = doargs(argc, argv);

	argc -= i;
	argv += i;
	if (argc <= 0)
		usage("no input files given");
	if (argc > 1 && dumping)
		usage("combining several files needs Lua's internals; "
		      "compile them one at a time");
	L = luaL_newstate();
	if (L == NULL)
		fatal("cannot create state: not enough memory");
	j.argc = argc;
	j.argv = argv;
	lua_pushcfunction(L, pmain);
	lua_pushlightuserdata(L, &j);
	if (lua_pcall(L, 1, 0, 0) != LUA_OK)
		fatal(lua_tostring(L, -1));
	lua_close(L);
	return EXIT_SUCCESS;
}
