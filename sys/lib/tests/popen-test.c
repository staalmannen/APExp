/*
 * popen-test -- popen() and system() must actually RUN the command.
 *
 *	pcc -o popen-test popen-test.c && ./popen-test
 *	gcc -DHOSTCHECK -o popen-test popen-test.c && ./popen-test
 *
 * WHERE IT CAME FROM. libap's popen() exec'd "/bin/ape/sh" and system()
 * "/$cputype/bin/ape/sh" -- stock APE's pdksh, which APExp does not ship
 * (bash is its sh, bound over /bin by apexp-sh). Under apexp-sh both
 * paths name the host's directory, the exec failed, the child exited 1,
 * and EVERY popen() read an empty pipe. qjs's std.urlGet is
 * popen("curl ..."), so qpm said `HTTP undefined' for a registry curl
 * reached fine from the prompt; even popen("curl --version") read 0
 * bytes and pclose answered 256.
 *
 * Section 1 is the symptom. Sections 2-4 are why it is a test and not
 * a probe: an exit status must come back through pclose()/system(), so
 * a shell that runs and a shell that is never found give DIFFERENT
 * answers (3 and 5 against 127). Section 5 sends data the other way.
 *
 * Exit status is the number of failures.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#ifndef HOSTCHECK
/* Fails to LINK against a libap predating the fix, whose whole symptom
 * is printing nothing -- which a stale library would also do. */
extern int _shexecmark;
#endif

static int failures;

static void
check(int ok, char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		failures++;
}

static int
exitcode(int st)
{
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

int
main(void)
{
	FILE *f;
	char buf[128], path[64];
	int st;

	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("popen-test: starting\n");
#ifndef HOSTCHECK
	_shexecmark = 1;
#endif

	/* 1: the symptom -- output comes back */
	buf[0] = '\0';
	f = popen("echo popen-ok", "r");
	check(f != NULL, "1a popen(\"echo popen-ok\", \"r\")");
	if(f != NULL){
		if(fgets(buf, sizeof buf, f) == NULL)
			buf[0] = '\0';
		st = pclose(f);
		printf("    read \"%s\" pclose=%d\n", strtok(buf, "\n") ? buf : "", st);
		check(strcmp(buf, "popen-ok") == 0, "1b the command's output is read back");
		check(exitcode(st) == 0, "1c pclose reports exit 0");
	}

	/* 2: pclose carries the command's own status, not the exec's */
	f = popen("exit 3", "r");
	check(f != NULL, "2a popen(\"exit 3\")");
	if(f != NULL){
		st = pclose(f);
		printf("    pclose=%d exit=%d (127 = no shell was found)\n", st, exitcode(st));
		check(exitcode(st) == 3, "2b pclose reports exit 3");
	}

	/* 3: system() runs too */
	st = system("exit 5");
	printf("    system=%d exit=%d (127 = no shell was found)\n", st, exitcode(st));
	check(exitcode(st) == 5, "3a system(\"exit 5\") reports exit 5");

	/* 4: system(NULL) says a shell exists */
	check(system(NULL) != 0, "4a system(NULL) is nonzero");

	/* 5: write mode -- data goes INTO the command */
	snprintf(path, sizeof path, "/tmp/popen-test.%d", (int)getpid());
	snprintf(buf, sizeof buf, "cat > %s", path);
	f = popen(buf, "w");
	check(f != NULL, "5a popen(\"cat > file\", \"w\")");
	if(f != NULL){
		fputs("written-through\n", f);
		st = pclose(f);
		check(exitcode(st) == 0, "5b pclose reports exit 0");
		f = fopen(path, "r");
		buf[0] = '\0';
		if(f != NULL){
			if(fgets(buf, sizeof buf, f) == NULL)
				buf[0] = '\0';
			fclose(f);
		}
		check(strcmp(buf, "written-through\n") == 0, "5c the file holds what was written");
		remove(path);
	}

	printf("popen-test: %d failure(s)\n", failures);
	return failures;
}
