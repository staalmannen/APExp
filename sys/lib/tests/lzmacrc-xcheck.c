/*
 * lzmacrc-xcheck.c -- does liblzma's CRC32/CRC64 return the right answer?
 *
 * Driver for `lzmacrc-xcheck.sh', which compiles the REAL
 * `sys/src/external/xz/src/liblzma/check/crc{32,64}_{small,fast}.c'
 * with gcc and links them against this file.  Nothing is extracted and
 * nothing is transcribed -- the subject is the shipped source, built
 * with the flags read out of `sys/src/ape/lib/lzma/mkfile'.
 *
 * FROM: `unxz' on any correctly made .xz file answered `Compressed data
 * is corrupt' while this tree's own .xz files round-tripped perfectly
 * (`archive-roundtrip' sections 1-5 all PASS).  The sample file was
 * exonerated by hand: all four of its container CRC32s verify and its
 * index arithmetic lands on its size to the byte.  Then
 * `archive-roundtrip' section 5c compressed a FIXED 78-byte input and
 * printed the bytes, and APExp's stream header carried
 *
 *     fd 37 7a 58 5a 00 | 00 04 | 00 00 ff ff
 *                                 ^^^^^^^^^^^
 *
 * where every CRC64-check xz file in the world carries `e6 d6 b4 46'.
 * That field is a CONSTANT -- CRC32 of the two stream-flag bytes -- so
 * it is checkable without the compressor being involved at all, which
 * is why it is section 1 here.
 *
 * ---- WHY THERE IS AN ORACLE AND IT IS NOT A SECOND liblzma ----------
 *
 * CRC32 and CRC64 are pure functions of their input with PUBLISHED
 * check values, so this needs no reference implementation: `"123456789"'
 * is the standard check vector for both (0xCBF43926 and
 * 0x995DC9BBDF1939FA), and the xz stream-header constant is a third
 * datum nobody here chose.  Python's `zlib.crc32' agrees with the first
 * and third independently; the harness does not depend on it.
 *
 * ---- WHAT A FAILURE LOOKS LIKE -------------------------------------
 *
 * The bug was an ALL-ZERO lookup table, and that has a signature rather
 * than looking like noise: liblzma's loop is
 *
 *     crc = ~0; for each byte: crc = table[(crc^b)&0xFF] ^ (crc>>8);
 *     return ~crc;
 *
 * so with a zero table the answer depends only on the LENGTH --
 * 0xFFFF0000 for 2 bytes, 0xFFFFFFFF for 4 or more.  Section 3 asserts
 * that shape is NOT what comes back, so a future regression is reported
 * as itself rather than as "some wrong number".
 *
 * Print PASS/FAIL per case; exit with the number of failures.
 */

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

extern uint32_t lzma_crc32(const uint8_t *buf, size_t size, uint32_t crc);
extern uint64_t lzma_crc64(const uint8_t *buf, size_t size, uint64_t crc);

static int failures = 0;

static void
check(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if(!ok)
		failures++;
}

int
main(void)
{
	/* The standard check vector for both algorithms. */
	static const uint8_t vec[9] = {
		'1','2','3','4','5','6','7','8','9'
	};
	/* An .xz stream header's two flag bytes: reserved 0, check = CRC64. */
	static const uint8_t sflags[2] = { 0x00, 0x04 };

	uint32_t c32, hdr;
	uint64_t c64;

	printf("lzmacrc-xcheck: starting\n");

	/* ---- 1. the field the VM got wrong ------------------------------ */
	hdr = lzma_crc32(sflags, sizeof sflags, 0);
	check(hdr == 0x46B4D6E6u,
	      "1a CRC32 of an .xz stream header's flag bytes is 0x46B4D6E6");
	if(hdr != 0x46B4D6E6u)
		printf("      (got 0x%08lx; the bytes an xz file would carry are"
		       " %02lx %02lx %02lx %02lx)\n",
		       (unsigned long)hdr,
		       (unsigned long)(hdr & 0xFF), (unsigned long)((hdr >> 8) & 0xFF),
		       (unsigned long)((hdr >> 16) & 0xFF), (unsigned long)((hdr >> 24) & 0xFF));

	/* ---- 2. the published check vectors ----------------------------- */
	c32 = lzma_crc32(vec, sizeof vec, 0);
	check(c32 == 0xCBF43926u, "2a CRC32(\"123456789\") is 0xCBF43926");
	if(c32 != 0xCBF43926u)
		printf("      (got 0x%08lx)\n", (unsigned long)c32);

	c64 = lzma_crc64(vec, sizeof vec, 0);
	check(c64 == (uint64_t)0x995DC9BBDF1939FAull,
	      "2b CRC64(\"123456789\") is 0x995DC9BBDF1939FA");
	if(c64 != (uint64_t)0x995DC9BBDF1939FAull)
		printf("      (got 0x%016llx)\n", (unsigned long long)c64);

	/*
	 * ---- 3. the zero-table SIGNATURE, by name ----------------------
	 *
	 * Section 2 already fails if the table is zero, so this adds no
	 * coverage -- what it adds is ATTRIBUTION.  A zero table makes the
	 * answer a function of the length alone, and naming that shape is
	 * the difference between a future run saying "CRC32 is wrong" and
	 * saying "the table was never initialised".
	 */
	check(lzma_crc32(sflags, 2, 0) != 0xFFFF0000u,
	      "3a a 2-byte CRC32 is not the all-zero-table answer 0xFFFF0000");
	check(lzma_crc32(vec, 9, 0) != 0xFFFFFFFFu,
	      "3b a 9-byte CRC32 is not the all-zero-table answer 0xFFFFFFFF");
	check(lzma_crc64(vec, 9, 0) != (uint64_t)0xFFFFFFFFFFFFFFFFull,
	      "3c a 9-byte CRC64 is not the all-zero-table answer");

	/*
	 * ---- 4. the running form -----------------------------------------
	 *
	 * liblzma's callers feed a stream in pieces and pass the running
	 * value back in; `block_encoder.c' and `index.c' both do.  A table
	 * that is right and a seed that is dropped give the same first
	 * answer and different second ones, so this is not implied by
	 * anything above.
	 */
	c32 = lzma_crc32(vec, 4, 0);
	c32 = lzma_crc32(vec + 4, 5, c32);
	check(c32 == 0xCBF43926u, "4a CRC32 computed in two pieces agrees");
	if(c32 != 0xCBF43926u)
		printf("      (got 0x%08lx)\n", (unsigned long)c32);

	c64 = lzma_crc64(vec, 4, 0);
	c64 = lzma_crc64(vec + 4, 5, c64);
	check(c64 == (uint64_t)0x995DC9BBDF1939FAull,
	      "4b CRC64 computed in two pieces agrees");

	/*
	 * ---- 5. a buffer long enough to reach slice-by-eight -------------
	 *
	 * `crc32_fast.c' has two paths: a byte loop for a short buffer and
	 * a slice-by-eight loop entered only when `size > 8', which reads
	 * four of the eight tables and realigns the pointer first.  The
	 * check vector is 9 bytes, so it enters that loop with nothing to
	 * realign -- these cases cross the alignment fix and the tail.
	 * Expected values are liblzma's own, cross-checked with zlib.
	 */
	{
		static const uint8_t z32[32] = { 0 };
		static const uint8_t ones[64] = {
			1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
			1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
			1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
			1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
		};

		check(lzma_crc32(z32, 32, 0) == 0x190A55ADu,
		      "5a CRC32 of 32 zero bytes is 0x190A55AD");
		check(lzma_crc32(ones, 64, 0) == 0x0BCD6AAFu,
		      "5b CRC32 of 64 0x01 bytes is 0x0BCD6AAF");
		/* Unaligned start, so the realignment loop runs. */
		check(lzma_crc32(ones + 1, 63, 0) == 0x19DFFEE8u,
		      "5c CRC32 of 63 0x01 bytes is 0x19DFFEE8");
	}

	printf("lzmacrc-xcheck: %d failures\n", failures);
	return failures;
}
