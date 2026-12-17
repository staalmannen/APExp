/*
 * sizeofneg-test.c -- NEGATING `sizeof' must give a negative offset.
 *
 * WHERE THIS CAME FROM.  ocaml's `boot/ocamlrun boot/ocamlc' died with
 *
 *	ocamlrun 2423: suicide: sys: trap: fault read addr=0x100b77bc8
 *
 * and the address is the whole diagnosis.  `caml/mlvalues.h:174' is
 *
 *	#define Tag_val(val) (((unsigned char *) (val)) [-sizeof(value)])
 *
 * which C defines in terms of `size_t': 64 bits, so `-sizeof(value)' is
 * 0xFFFFFFFFFFFFFFF8 and the index wraps to val-8, reading the tag byte
 * out of the object's header.  Every 64-bit platform ocaml runs on does
 * that, and upstream relies on it.
 *
 * kencc gives `sizeof' a 32-BIT type (`cc/com.c:894' hands it TULONG,
 * and this tree's `long' is 4 bytes), so the negation happens in 32 bits
 * and the index is 0xFFFFFFF8 -- which is then ZERO-extended to a 64-bit
 * pointer offset.  `val + 4294967288' instead of `val - 8'.
 *
 *	0xb77bd0 + 0xfffffff8 == 0x100b77bc8
 *
 * to the digit, with the fault address's LOW 32 BITS being exactly the
 * byte that was meant to be read.  *That low-bits-are-right shape is the
 * signature of this bug* and is what to look for in the next one.
 *
 * WHY A TEST AND NOT JUST A FIX.  Three things:
 *
 *  - It is the THIRD symptom of one root (`sizeof' is 32 bits here) and
 *    the first that produces a wrong ADDRESS rather than a wrong size.
 *    php's `zend_object_properties_size' was `sizeof(zval) * (count-1)'
 *    with count 0, asking the allocator for 4GB; this one reads 4GB past
 *    a live object.  The family needs an instrument, not three notes.
 *  - It is SILENT.  No diagnostic from the compiler, and the fault lands
 *    far from the macro, in whatever ran next.
 *  - **`hostkencc` CANNOT see it.**  The host-built `6c` has a 64-bit
 *    `long`, so `sizeof' is 64 bits there and both spellings are right --
 *    the "UNSOUND for anything keyed on `long` being 32 bits" limit,
 *    biting exactly as its own warning says.  So this has to run on the
 *    VM, and it is correct on gcc, where every section passes.
 *
 * EXPECTED: 0 failures on gcc.  On APExp today, sections 1 and 2 FAIL
 * and that is the point -- they are the compiler deviation, recorded in
 * 0.6's inventory and not fixed in kencc, because making `sizeof' 64-bit
 * hands a variadic `%d' eight bytes.  Section 3 is the WORKAROUND and
 * must pass on both: it is the spelling every caller has to use here.
 *
 *	gcc  -o sizeofneg-test sizeofneg-test.c && ./sizeofneg-test
 *	pcc  -o sizeofneg-test sizeofneg-test.c && ./sizeofneg-test
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void
ck(const char *name, long got, long want)
{
	if (got == want) {
		printf("PASS %s (%ld)\n", name, got);
	} else {
		printf("FAIL %s: got %ld, want %ld\n", name, got, want);
		failures++;
	}
}

typedef unsigned long long value;

/*
 * The offset an index of `-sizeof(T)' actually produces, measured as a
 * pointer difference rather than asserted.  `buf' is real storage so
 * nothing here is out of bounds for the forms that are correct; the
 * broken form is only ever used to compute an ADDRESS, never read.
 */
static unsigned char buf[64];

int
main(void)
{
	unsigned char *p;
	long d;

	setvbuf(stdout, 0, _IOLBF, 0);
	printf("sizeofneg-test: starting\n");
	printf("  sizeof(value) = %d, sizeof(void *) = %d, sizeof(long) = %d\n",
		(int)sizeof(value), (int)sizeof(void *), (int)sizeof(long));

	p = buf + 32;			/* room either side */

	/*
	 * 1. The bare upstream spelling.  C requires val-8.
	 */
	d = (long)(&p[-sizeof(value)] - p);
	ck("1 &p[-sizeof(value)] - p", d, -(long)sizeof(value));

	/*
	 * 2. The same thing one level down: negate into a variable first.
	 * This separates "the index expression is 32-bit" from "the array
	 * subscript conversion is wrong", which are different bugs that
	 * would both fail section 1.
	 */
	{
		unsigned long neg;

		neg = -sizeof(value);
		d = (long)(&p[neg] - p);
		ck("2 negated into unsigned long, then indexed", d,
			-(long)sizeof(value));
	}

	/*
	 * 3. The WORKAROUND, which must pass everywhere.  Casting to a
	 * signed 64-bit type before negating makes the arithmetic 64-bit
	 * whatever type `sizeof' has.
	 */
	d = (long)(&p[- (long long) sizeof(value)] - p);
	ck("3 &p[-(long long)sizeof(value)] - p", d, -(long)sizeof(value));

	/*
	 * 4. It must still be an L-VALUE, which is why the fix cannot just
	 * be a helper function: ocaml ASSIGNS through Tag_val.
	 */
	p[- (long long) sizeof(value)] = 0xA5;
	ck("4 assignable through the cast form",
		(long)p[- (long long) sizeof(value)], 0xA5);
	ck("4b and it is the byte 8 before p", (long)*(p - sizeof(value)),
		0xA5);

	/*
	 * 5. The non-negated companion is FINE and is here as a control:
	 * if this failed too, the fault would be `sizeof' in indexing
	 * generally rather than the NEGATION, a different claim.
	 */
	d = (long)(&p[sizeof(value) - 1] - p);
	ck("5 control: &p[sizeof(value)-1] - p", d, (long)sizeof(value) - 1);

	/*
	 * 6. The arithmetic the fault address showed, stated as a rule:
	 * a negated sizeof must not be representable as a 32-bit quantity
	 * that then zero-extends.  Written as a pure integer check so a
	 * reader can see the 4294967288 without a pointer involved.
	 */
	{
		unsigned long long wide;

		wide = (unsigned long long)(-sizeof(value));
		if (wide == 0xFFFFFFF8ULL) {
			printf("FAIL 6 -sizeof(value) is 0xFFFFFFF8:"
				" 32-bit negation, zero-extends to +4294967288\n");
			failures++;
		} else if (wide == 0xFFFFFFFFFFFFFFF8ULL) {
			printf("PASS 6 -sizeof(value) is 0xFFFFFFFFFFFFFFF8\n");
		} else {
			printf("FAIL 6 -sizeof(value) is 0x%llx, neither form\n",
				wide);
			failures++;
		}
	}

	printf("sizeofneg-test: %d failures\n", failures);
	return failures;
}
