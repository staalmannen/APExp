/*
 * A project for muon: its configure answers, a static library and a test.
 *
 *	cp -r muon /tmp/mu; cd /tmp/mu
 *	muon setup build; samu -C build; muon -C build test; ./build/hello
 *
 * prints "hello from muon 1.2 1010 4" on APExp (long is 4 bytes) and
 * "... 8" on Linux.
 */
#include <stdio.h>
#include "config.h"

const char *greet(void);

int
main(void)
{
	printf("%s %s %d%d%d%d %d\n", greet(), VERSION, HAVE_STDINT,
		HAVE_NOSUCH, HAVE_STRNLEN, HAVE_NOFUNC, SIZEOF_LONG);
	return !(HAVE_STDINT && !HAVE_NOSUCH && HAVE_STRNLEN && !HAVE_NOFUNC
		&& SIZEOF_LONG == sizeof(long));
}
