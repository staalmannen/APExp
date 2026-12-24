/*
 * re2c-test.re: a scanner made by re2c, compiled by pcc, checks itself.
 *
 *	re2c -o re2c-test.c re2c-test.re && pcc -o re2c-test re2c-test.c && ./re2c-test
 *	(also with -b, -s or -bi)
 *
 * re2c is C++ built with eccp and had been asked for its version only.
 * Exits with the number of failures.
 */
#include <stdio.h>
#include <string.h>

enum { END, NUM, HEX, FLT, ID, IF, WHILE, STR, OP, DATE, BAD };

typedef struct { const char *cur, *tok, *mar, *y, *m; } In;

static int
lex(In *in)
{
	const char *YYCURSOR = in->cur, *YYMARKER = in->mar;
	const char *y, *m;
	/*!stags:re2c format = 'const char *@@;\n'; */
loop:
	in->tok = YYCURSOR;
	/*!re2c
	re2c:define:YYCTYPE = "unsigned char";
	re2c:yyfill:enable = 0;
	re2c:flags:tags = 1;

	d = [0-9];
	id = [a-zA-Z_][a-zA-Z_0-9]*;

	"\x00"			{ in->cur = YYCURSOR; return END; }
	[ \t\n]+		{ goto loop; }
	"/" "*" ([^*] | ("*" [^/]))* "*" "/"	{ goto loop; }
	'if'			{ in->cur = YYCURSOR; return IF; }
	"while"			{ in->cur = YYCURSOR; return WHILE; }
	id			{ in->cur = YYCURSOR; return ID; }
	d+			{ in->cur = YYCURSOR; return NUM; }
	'0x' [0-9a-fA-F]+	{ in->cur = YYCURSOR; return HEX; }
	d+ "." d* ('e' [+-]? d+)?	{ in->cur = YYCURSOR; return FLT; }
	d{4} @y "-" d{2} @m "-" d{2}	{ in->cur = YYCURSOR; in->y = y; in->m = m; return DATE; }
	["] ([^"\\\x00] | "\\" [^\x00])* ["]	{ in->cur = YYCURSOR; return STR; }
	"<<=" | "<<" | "<=" | [-+*/<=();]	{ in->cur = YYCURSOR; return OP; }
	*			{ in->cur = YYCURSOR; return BAD; }
	*/
}

static struct { int t; const char *s; } want[] = {
	{IF, "if"}, {IF, "IF"}, {ID, "iffy"}, {WHILE, "while"}, {ID, "While"},
	{NUM, "42"}, {HEX, "0x1F"}, {NUM, "0"}, {ID, "xyz"}, {FLT, "1.5e-3"},
	{FLT, "7."}, {ID, "e"}, {DATE, "2026-12-24"}, {NUM, "2026"}, {OP, "-"},
	{NUM, "1"}, {STR, "\"a\\\"b\""}, {OP, "<<="}, {OP, "<<"}, {OP, "<"},
	{ID, "a"}, {BAD, "\xc3"}, {BAD, "\xa9"}, {OP, ";"}, {END, ""},
};

int
main(void)
{
	In in;
	int i, t, fails = 0;
	size_t n;

	memset(&in, 0, sizeof in);
	in.cur = "if IF iffy while While 42 0x1F 0xyz 1.5e-3 7.e /* a * b */"
		" 2026-12-24 2026-1 \"a\\\"b\" <<=<< < a\xc3\xa9;";
	for(i = 0; i < sizeof want/sizeof want[0]; i++){
		t = lex(&in);
		n = t == END ? 0 : in.cur - in.tok;
		if(t != want[i].t || n != strlen(want[i].s) || memcmp(in.tok, want[i].s, n) != 0){
			printf("FAIL  %d: got %d `%.*s', want %d `%s'\n", i, t, (int)n, in.tok, want[i].t, want[i].s);
			fails++;
		}
		if(t == DATE && (in.y - in.tok != 4 || in.m - in.tok != 7)){
			printf("FAIL  tags: %d %d, want 4 7\n", (int)(in.y - in.tok), (int)(in.m - in.tok));
			fails++;
		}
		if(t == END)
			break;
	}
	printf("%d of %d tokens, %d failure(s)\n", i+1, (int)(sizeof want/sizeof want[0]), fails);
	return fails;
}
