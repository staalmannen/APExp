// node:assert -- the assertions tests and libraries call.  Pure JS.

import { inspect, deepEqual } from "./util.js";

export class AssertionError extends Error {
  constructor(options) {
    const o = options || {};
    super(o.message !== undefined ? String(o.message)
      : inspect(o.actual) + " " + (o.operator || "==") + " " + inspect(o.expected));
    this.name = "AssertionError";
    this.code = "ERR_ASSERTION";
    this.actual = o.actual;
    this.expected = o.expected;
    this.operator = o.operator;
    this.generatedMessage = o.message === undefined;
  }
}

function fail_(actual, expected, message, operator) {
  if (message instanceof Error) throw message;
  throw new AssertionError({ actual, expected, message, operator });
}

export function ok(value, message) {
  if (!value) fail_(value, true, message === undefined ? "The expression evaluated to a falsy value" : message, "==");
}
function assert(value, message) { ok(value, message); }

export function equal(a, b, m) { if (!(a == b || (a !== a && b !== b))) fail_(a, b, m, "=="); }
export function notEqual(a, b, m) { if (a == b || (a !== a && b !== b)) fail_(a, b, m, "!="); }
export function strictEqual(a, b, m) { if (!Object.is(a, b)) fail_(a, b, m, "strictEqual"); }
export function notStrictEqual(a, b, m) { if (Object.is(a, b)) fail_(a, b, m, "notStrictEqual"); }
export function deepStrictEqual(a, b, m) { if (!deepEqual(a, b, true, [])) fail_(a, b, m, "deepStrictEqual"); }
export function notDeepStrictEqual(a, b, m) { if (deepEqual(a, b, true, [])) fail_(a, b, m, "notDeepStrictEqual"); }
export function deepEqualLoose(a, b, m) { if (!deepEqual(a, b, false, [])) fail_(a, b, m, "deepEqual"); }
export function notDeepEqual(a, b, m) { if (deepEqual(a, b, false, [])) fail_(a, b, m, "notDeepEqual"); }
export function fail(message) { fail_(undefined, undefined, message === undefined ? "Failed" : message, "fail"); }
export function match(s, re, m) { if (!re.test(s)) fail_(s, re, m, "match"); }
export function doesNotMatch(s, re, m) { if (re.test(s)) fail_(s, re, m, "doesNotMatch"); }

function checkError(err, expected, message) {
  if (expected === undefined) return;
  if (typeof expected === "function") {
    if (expected.prototype !== undefined && err instanceof expected) return;
    if (Error.isPrototypeOf(expected)) fail_(err, expected, message, "throws");
    if (expected.call({}, err) === true) return;
    fail_(err, expected, message, "throws");
  }
  if (expected instanceof RegExp) { if (!expected.test(String(err))) fail_(err, expected, message, "throws"); return; }
  if (typeof expected === "object") {
    for (const k of Object.keys(expected)) {
      const want = expected[k], got = err[k];
      if (want instanceof RegExp ? !want.test(got) : !deepEqual(got, want, true, [])) fail_(err, expected, message, "throws");
    }
  }
}

export function throws(fn, expected, message) {
  if (typeof expected === "string") { message = expected; expected = undefined; }
  let threw = false, err;
  try { fn(); } catch (e) { threw = true; err = e; }
  if (!threw) fail_(undefined, expected, message === undefined ? "Missing expected exception." : message, "throws");
  checkError(err, expected, message);
}
export function doesNotThrow(fn, message) {
  try { fn(); } catch (e) { fail_(e, undefined, message === undefined ? "Got unwanted exception: " + (e && e.message) : message, "doesNotThrow"); }
}
export async function rejects(p, expected, message) {
  if (typeof p === "function") p = p();
  let threw = false, err;
  try { await p; } catch (e) { threw = true; err = e; }
  if (!threw) fail_(undefined, expected, message === undefined ? "Missing expected rejection." : message, "rejects");
  checkError(err, expected, message);
}
export function ifError(v) { if (v !== null && v !== undefined) throw v; }

Object.assign(assert, {
  ok, equal, notEqual, strictEqual, notStrictEqual, deepStrictEqual,
  notDeepStrictEqual, deepEqual: deepEqualLoose, notDeepEqual, fail, match,
  doesNotMatch, throws, doesNotThrow, rejects, ifError, AssertionError
});
assert.strict = Object.assign(function (v, m) { ok(v, m); }, assert, {
  equal: strictEqual, notEqual: notStrictEqual, deepEqual: deepStrictEqual, notDeepEqual: notDeepStrictEqual
});
export default assert;
