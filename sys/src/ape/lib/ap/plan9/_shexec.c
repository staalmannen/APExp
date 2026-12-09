/*
 * _shexec -- exec `sh -c cmd', for popen() and system().
 *
 * Returns only if no shell could be executed.
 *
 * WHY IT EXISTS. popen() exec'd "/bin/ape/sh" and system()
 * "/$cputype/bin/ape/sh" -- stock APE's pdksh. APExp has no pdksh: bash
 * is its sh, installed as $objtype/bin/ape/sh, and apexp-sh binds that
 * directory over /bin, so APExp's shell is /bin/sh. Under apexp-sh the
 * old paths name the HOST's /$cputype/bin/ape, where 9front has no sh,
 * so the execl failed, the child did _exit(1), and EVERY popen() read
 * nothing and closed with status 256 (exit 1) -- `curl --version'
 * included. Found through qjs: std.urlGet is popen("curl ..."), so qpm
 * reported `HTTP undefined' for a registry that curl reached fine from
 * the prompt. The stub that answers nothing family again: an empty pipe
 * reads exactly like a command with no output.
 *
 * /bin/sh first, because that is what the namespace a program runs in
 * calls sh -- apexp-sh's bash, or psh's pdksh, which binds the same
 * way. The old two stay as fallbacks for a plain rc namespace on a
 * system that still has pdksh.
 */
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

void
_shexec(const char *cmd)
{
	char buf[64], *cpu;

	execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
	execl("/bin/ape/sh", "sh", "-c", cmd, (char *)NULL);
	cpu = getenv("cputype");
	if(cpu != NULL){
		snprintf(buf, sizeof buf, "/%s/bin/ape/sh", cpu);
		execl(buf, "sh", "-c", cmd, (char *)NULL);
	}
}

/* Version marker: makes popen-test fail to LINK against a libap
 * predating this fix, whose whole symptom is printing nothing. */
int _shexecmark;
