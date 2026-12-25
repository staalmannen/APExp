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
 * EXPECTED: 0 failures on gcc.  On APExp today, sections 1, 2, 6 and 6b FAIL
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

/*
 * An address as a 64-bit integer.  `unsigned long long' is 64 bits on
 * both compilers, which `long' is not -- the whole point of this file.
 */
#define ap(x) ((unsigned long long)(size_t)(void *)(x))

int
main(void)
{
	unsigned char *p;

	setvbuf(stdout, 0, _IOLBF, 0);
	printf("sizeofneg-test: starting\n");
	printf("  sizeof(value) = %d, sizeof(void *) = %d, sizeof(long) = %d\n",
		(int)sizeof(value), (int)sizeof(void *), (int)sizeof(long));

	p = buf + 32;			/* room either side */

	/*
	 * 1. The bare upstream spelling.  C requires val-8.
	 *
	 * ***THE ADDRESSES ARE COMPARED AS INTEGERS AND NOT SUBTRACTED AS
	 * POINTERS, AND THE FIRST VERSION OF THIS TEST GOT THAT WRONG.***
	 * It read `(long)(&p[-sizeof(value)] - p)' -- and `long' is 32 BITS
	 * here, so a genuinely wrong address p + 4294967288 gives a 64-bit
	 * difference of 4294967288, which TRUNCATES to 0xFFFFFFF8 and reads
	 * back as -8.  Sections 1 and 2 printed the right answer for the
	 * wrong answer, *through the very width bug they exist to measure*,
	 * and the clean run was taken to the VM as evidence.  A pointer
	 * difference is the one thing that must not be used to measure this.
	 */
	ck("1 &p[-sizeof(value)] vs p-8",
		(long)(ap(&p[-sizeof(value)]) == ap(p) - sizeof(value)), 1);

	/*
	 * 2. The same thing one level down: negate into a variable first.
	 * This separates "the index expression is 32-bit" from "the array
	 * subscript conversion is wrong", which are different bugs that
	 * would both fail section 1.
	 */
	{
		unsigned long neg;

		neg = -sizeof(value);
		ck("2 negated into unsigned long, then indexed",
			(long)(ap(&p[neg]) == ap(p) - sizeof(value)), 1);
	}


	/*
	 * 3. The WORKAROUND, which must pass everywhere.  Casting to a
	 * signed 64-bit type before negating makes the arithmetic 64-bit
	 * whatever type `sizeof' has.
	 */
	ck("3 &p[-(long long)sizeof(value)] vs p-8",
		(long)(ap(&p[- (long long) sizeof(value)]) ==
			ap(p) - sizeof(value)), 1);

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
	ck("5 control: &p[sizeof(value)-1] vs p+7",
		(long)(ap(&p[sizeof(value) - 1]) == ap(p) + sizeof(value) - 1), 1);

	/*
	 * 6. The arithmetic the fault address showed, stated as a rule:
	 * a negated sizeof must not be representable as a 32-bit quantity
	 * that then zero-extends.  Written as a pure integer check so a
	 * reader can see the 4294967288 without a pointer involved.
	 */
	{
		unsigned long long wide;

		wide = (unsigned long long)(-sizeof(value));
		if (sizeof(void *) == 4) {
			printf("SKIP 6: a size_t of 32 bits is right here\n");
		} else if (wide == 0xFFFFFFF8ULL) {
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

	/*
	 * 6b. THE SECOND SPELLING, AND THE ONE THE FIRST SWEEP MISSED.
	 * `Tag_val' negates `sizeof' directly, and a grep for unary minus
	 * on `sizeof' found exactly one site in the whole tree -- so no
	 * sweep was built and this file was made the standing guard.  The
	 * NEXT ocaml crash was the same root through a spelling that grep
	 * cannot match: `interp.c:591', OFFSETCLOSURE,
	 *
	 *	accu = env + *pc++ * sizeof(value);
	 *
	 * where `opcode_t' is `int32_t' and the operand is NEGATIVE for a
	 * closure that points back at an earlier infix block.  `int32 *
	 * (32-bit unsigned)' is computed in 32 bits, so -1 * 8 is
	 * 0xFFFFFFF8, which then zero-extends into the 64-bit `value'.
	 * Same wrong number, no minus sign anywhere near `sizeof'.
	 *
	 * *The family is "a negative value meets `sizeof' in an
	 * expression", not "-sizeof"*, which is the lesson rather than the
	 * bug: a pattern narrow enough to give a clean sweep is narrow
	 * enough to miss the next member.
	 *
	 * The numbers are the VM's own: env was 0x65a3b0 and the fault was
	 * at 0x10065a3a8, whose low 32 bits are 0x65a3a8 == env-8.
	 */
	{
		int k = -1;			/* ocaml's opcode_t */
		value env = 0x65a3b0ULL;	/* the VM's own env */
		value got;

		got = env + k * sizeof(value);
		if (sizeof(void *) == 4) {
			printf("SKIP 6b: a size_t of 32 bits is right here\n");
		} else if (got == env - 8) {
			printf("PASS 6b (int)-1 * sizeof(value) offsets by -8"
				" (0x%llx)\n", got);
		} else if (got == env + 0xFFFFFFF8ULL) {
			printf("FAIL 6b (int)-1 * sizeof(value) is 0xFFFFFFF8:"
				" 32-bit product, zero-extends to +4294967288"
				" (0x%llx)\n", got);
			failures++;
		} else {
			printf("FAIL 6b (int)-1 * sizeof(value) gives 0x%llx,"
				" neither form\n", got);
			failures++;
		}
	}

	/*
	 * 6c. The WORKAROUND for 6b, and the half that decides whether the
	 * fix applied to ocaml is a fix at all -- section 3's job for the
	 * other spelling.  Casting `sizeof' to a SIGNED 64-bit type makes
	 * the multiply happen there, so -1 * 8 is -8 and stays -8.  Must
	 * PASS on both compilers; on gcc it is what the uncast form already
	 * computes by wraparound, so the cast changes nothing there.
	 */
	{
		int k = -1;
		value env = 0x65a3b0ULL;

		ck("6c k * (long long)sizeof(value) offsets by -8",
			(long)((env + k * (long long)sizeof(value)) == env - 8),
			1);
	}

	/*
	 * 7. READ through the bare form, which no arithmetic can disguise:
	 * a wrong address faults or returns the wrong byte.  Section 4 put
	 * 0xA5 at p-8 through the cast form, so this must see it.
	 *
	 * ***IT IS LAST BECAUSE IT CAN KILL THE PROCESS, AND THE FIRST
	 * VERSION PUT IT AT 2b AND LOST EVERYTHING AFTER IT.*** The VM run
	 * faulted here at `addr=0x100407910' -- confirming the mechanism,
	 * since 0x100407910 - 0xFFFFFFF8 is the byte it meant to read --
	 * and sections 3, 4, 5 and 6 never ran. **Section 3 is the one that
	 * measures whether the WORKAROUND works**, i.e. whether the fix
	 * applied to ocaml can be right at all, so losing it cost the whole
	 * run. *This file's own header carries that rule, and 2b's comment
	 * even stated the reason while sitting in the wrong place.*
	 */
	ck("7 read back through the bare subscript",
		(long)p[-sizeof(value)], 0xA5);

	printf("sizeofneg-test: %d failures\n", failures);
	return failures;
}
