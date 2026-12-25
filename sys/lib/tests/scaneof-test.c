/*
 * scaneof-test.c -- what scanf answers at the end of the input.
 *
 * f2c reads its own temporary file with fscanf(f, "%d", &token) == EOF, and
 * ended every translation with "Unknown token type in intermediate file".
 * C99 7.19.6.2p16: EOF if an input failure comes before any conversion.
 *
 * gcc and pcc: 0 failures.
 */
#include <stdio.h>
#include <string.h>

static int fails;

static void
check(char *what, int got, int want)
{
	if(got == want)
		printf("PASS %s\n", what);
	else{
		printf("FAIL %s: %d, not %d\n", what, got, want);
		fails++;
	}
}

int
main(void)
{
	FILE *f;
	int n, c;
	long l;
	char s[20];

	setvbuf(stdout, NULL, _IONBF, 0);
	f = tmpfile();
	if(f == NULL){
		perror("tmpfile");
		return 1;
	}
	fputs("6: 4 0\n", f);
	rewind(f);
	check("a number", fscanf(f, "%d", &n), 1);
	check("the colon", getc(f), ':');
	check("two more", fscanf(f, "%d %ld", &c, &l), 2);
	check("the newline", getc(f), '\n');
	check("at the end", fscanf(f, "%d", &n), EOF);
	check("feof", feof(f) != 0, 1);
	check("again", fscanf(f, "%d", &n), EOF);
	rewind(f);
	fputs("7: 1\n", f);
	fflush(f);
	rewind(f);
	fscanf(f, "%d", &n);
	getc(f);
	check("a last number", fscanf(f, "%d", &c), 1);
	fclose(f);

	f = tmpfile();
	fputs("12\n", f);
	rewind(f);
	fscanf(f, "%d", &n);
	check("white space, then the end", fscanf(f, "%d", &n), EOF);
	fclose(f);

	check("an empty string, %d", sscanf("", "%d", &n), EOF);
	check("an empty string, %s", sscanf("", "%s", s), EOF);
	check("an empty string, %c", sscanf("", "%c", s), EOF);
	check("an empty string, %[", sscanf("", "%[a]", s), EOF);
	check("blanks only, %s", sscanf("  \n", "%s", s), EOF);
	check("a letter for a number", sscanf("x", "%d", &n), 0);
	check("one, then the end", sscanf("5", "%d%d", &n, &c), 1);
	check("%n at the end", (n = 9, sscanf("ab", "%*s%n", &n), n), 2);
	check("%n is not counted", sscanf("ab 7", "%s%n%d", s, &n, &c), 2);
	check("... and is right", n, 2);
	check("%c takes a blank", sscanf(" x", "%c", s), 1);
	check("... that one", s[0], ' ');
	check("%[ does not skip", sscanf(" x", "%[x]", s), 0);
	check("suppressed, then the end", sscanf("5", "%*d%d", &n), EOF);
	{
		long long v = -1;
		size_t z = -1;
		signed char h[2] = { -1, 9 };

		check("%lln %zn %hhn", sscanf("abc", "%s%lln%zn%hhn", s, &v, &z, h), 1);
		check("... store 3", v == 3 && z == 3 && h[0] == 3 && h[1] == 9, 1);
	}
	{
		int k = 0;

		f = tmpfile();
		fputs("1 2 3\n4\n", f);
		rewind(f);
		while(fscanf(f, "%d", &n) != EOF && k < 100)
			k++;
		fclose(f);
		check("while(fscanf() != EOF)", k, 4);
	}
	printf("scaneof-test: %d failure(s)\n", fails);
	return fails;
}
