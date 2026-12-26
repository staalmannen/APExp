// JavaScript's Atomics on every width: qjs qjs-atomics.js
// <stdatomic.h> used to write four bytes for one here (atomic-test.c).
let bad = 0;
function ok(what, a, b) {
	if (String(a) === String(b)) print("PASS: " + what);
	else { print("FAIL: " + what + ": " + a + ", not " + b); bad++; }
}
for (const T of [Int8Array, Uint8Array, Int16Array, Uint16Array, Int32Array, Uint32Array]) {
	const n = T.name, a = new T(new SharedArrayBuffer(4 * T.BYTES_PER_ELEMENT));
	a.fill(7);
	ok(n + " exchange", Atomics.exchange(a, 1, 1), 7);
	ok(n + " neighbours", a.join(), "7,1,7,7");
	ok(n + " add", Atomics.add(a, 1, 4) + "," + a.join(), "1,7,5,7,7");
	ok(n + " sub", Atomics.sub(a, 1, 6) + "," + a[0] + "," + a[2], "5,7,7");
	Atomics.store(a, 1, 12);
	ok(n + " and, or, xor", [Atomics.and(a, 1, 6), Atomics.or(a, 1, 3), Atomics.xor(a, 1, 1), Atomics.load(a, 1)].join(), "12,4,7,6");
	ok(n + " compareExchange", [Atomics.compareExchange(a, 1, 5, 9), Atomics.compareExchange(a, 1, 6, 9), a.join()].join(), "6,6,7,9,7,7");
}
const b = new BigInt64Array(new SharedArrayBuffer(24));
ok("BigInt64Array", [Atomics.add(b, 1, 0x100000001n), Atomics.sub(b, 1, 2n), b.join()].join(), "0,4294967297,0,4294967295,0");
print("qjs-atomics: " + bad + " failures");
