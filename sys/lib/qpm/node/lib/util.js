// node:util -- the parts packages reach for: format, inspect, inherits,
// promisify, deprecate, isDeepStrictEqual and a few types checks.
// Pure JS; inspect is a readable approximation, not Node's exact output.

function inspectValue(v, depth, seen, opts) {
  if (v === null) return "null";
  if (v === undefined) return "undefined";
  const t = typeof v;
  if (t === "string") return depth === 0 && opts.top ? v : "'" + v.replace(/\\/g, "\\\\").replace(/'/g, "\\'").replace(/\n/g, "\\n") + "'";
  if (t === "number") return Object.is(v, -0) ? "-0" : String(v);
  if (t === "bigint") return String(v) + "n";
  if (t === "boolean") return String(v);
  if (t === "symbol") return v.toString();
  if (t === "function") {
    const name = v.name ? ": " + v.name : " (anonymous)";
    return (/^class\s/.test(Function.prototype.toString.call(v)) ? "[class" : "[Function") + name + "]";
  }
  if (seen.indexOf(v) >= 0) return "[Circular *1]";
  if (v instanceof Error) return v.stack || (v.name + ": " + v.message);
  if (v instanceof Date) return isNaN(v) ? "Invalid Date" : v.toISOString();
  if (v instanceof RegExp) return String(v);
  if (typeof v.then === "function" && v instanceof Promise) return "Promise { <pending> }";
  if (depth > opts.depth) return Array.isArray(v) ? "[Array]" : "[Object]";
  seen.push(v);
  let out;
  if (Array.isArray(v) || ArrayBuffer.isView(v)) {
    const items = [];
    const n = Math.min(v.length, 100);
    for (let i = 0; i < n; i++) items.push(inspectValue(v[i], depth + 1, seen, opts));
    if (v.length > 100) items.push("... " + (v.length - 100) + " more items");
    const prefix = Array.isArray(v) ? "" : (v.constructor && v.constructor.name ? v.constructor.name + "(" + v.length + ") " : "");
    out = items.length === 0 ? prefix + "[]" : prefix + "[ " + items.join(", ") + " ]";
  } else if (v instanceof Map) {
    const items = [];
    for (const [k, x] of v) items.push(inspectValue(k, depth + 1, seen, opts) + " => " + inspectValue(x, depth + 1, seen, opts));
    out = "Map(" + v.size + ") {" + (items.length ? " " + items.join(", ") + " " : "") + "}";
  } else if (v instanceof Set) {
    const items = [];
    for (const x of v) items.push(inspectValue(x, depth + 1, seen, opts));
    out = "Set(" + v.size + ") {" + (items.length ? " " + items.join(", ") + " " : "") + "}";
  } else {
    const keys = Object.keys(v);
    const items = keys.map((k) => {
      const key = /^[A-Za-z_$][A-Za-z0-9_$]*$/.test(k) ? k : "'" + k + "'";
      return key + ": " + inspectValue(v[k], depth + 1, seen, opts);
    });
    const ctor = v.constructor && v.constructor !== Object && v.constructor.name ? v.constructor.name + " " : "";
    const proto = Object.getPrototypeOf(v) === null ? "[Object: null prototype] " : ctor;
    out = items.length === 0 ? proto + "{}" : proto + "{ " + items.join(", ") + " }";
  }
  seen.pop();
  if (out.length > 72 && out.indexOf("\n") < 0) {
    // Long single lines are broken one entry per line, as Node does.
    const pad = "  ".repeat(depth + 1);
    out = out.replace(/^([^\[{]*[\[{]) /, "$1\n" + pad).replace(/ ([\]}])$/, "\n" + "  ".repeat(depth) + "$1");
    out = splitTop(out, pad);
  }
  return out;
}

// Break a "{\n  a, b }" body at top-level commas.
function splitTop(s, pad) {
  let level = 0, quote = null, out = "";
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    if (quote) { out += c; if (c === "\\") { out += s[++i]; } else if (c === quote) quote = null; continue; }
    if (c === "'") { quote = c; out += c; continue; }
    if (c === "[" || c === "{" || c === "(") level++;
    if (c === "]" || c === "}" || c === ")") level--;
    if (c === "," && level === 1 && s[i + 1] === " ") { out += ",\n" + pad; i++; continue; }
    out += c;
  }
  return out;
}

export function inspect(v, opts) {
  const o = Object.assign({ depth: 2 }, typeof opts === "object" && opts ? opts : {});
  if (o.depth === null) o.depth = Infinity;
  return inspectValue(v, 0, [], o);
}
inspect.custom = Symbol.for("nodejs.util.inspect.custom");

export function format(f, ...args) {
  if (typeof f !== "string") {
    return [f, ...args].map((x) => typeof x === "string" ? x : inspect(x)).join(" ");
  }
  let i = 0;
  let out = f.replace(/%[sdifjoOc%]/g, (m) => {
    if (m === "%%") return "%";
    if (i >= args.length) return m;
    const a = args[i++];
    switch (m) {
      case "%s": return typeof a === "string" ? a : (typeof a === "object" && a !== null ? inspect(a, { depth: 1 }) : String(a));
      case "%d": return typeof a === "object" && a !== null ? "NaN" : String(Number(a));
      case "%i": return String(parseInt(a, 10));
      case "%f": return String(parseFloat(a));
      case "%j": try { return JSON.stringify(a); } catch (_) { return "[Circular]"; }
      case "%o": case "%O": return inspect(a);
      case "%c": return "";
    }
    return m;
  });
  for (; i < args.length; i++) {
    const a = args[i];
    out += " " + (typeof a === "string" ? a : inspect(a));
  }
  return out;
}

export function inherits(ctor, superCtor) {
  Object.defineProperty(ctor, "super_", { value: superCtor, writable: true, configurable: true });
  Object.setPrototypeOf(ctor.prototype, superCtor.prototype);
}

export function promisify(fn) {
  if (typeof fn !== "function") throw new TypeError("promisify: not a function");
  if (fn[promisify.custom]) return fn[promisify.custom];
  return function (...args) {
    return new Promise((resolve, reject) => {
      fn.call(this, ...args, (err, ...vals) => {
        if (err) reject(err);
        else resolve(vals.length > 1 ? vals : vals[0]);
      });
    });
  };
}
promisify.custom = Symbol.for("nodejs.util.promisify.custom");

export function callbackify(fn) {
  return function (...args) {
    const cb = args.pop();
    fn.apply(this, args).then((v) => cb(null, v), (e) => cb(e));
  };
}

const warned = new Set();
export function deprecate(fn, msg) {
  return function (...args) {
    if (!warned.has(msg)) {
      warned.add(msg);
      if (typeof globalThis.process === "object" && globalThis.process.emitWarning) {
        globalThis.process.emitWarning(msg, "DeprecationWarning");
      }
    }
    return fn.apply(this, args);
  };
}

export function isDeepStrictEqual(a, b) { return deepEqual(a, b, true, []); }

export function deepEqual(a, b, strict, seen) {
  if (strict ? Object.is(a, b) : (a == b || (a !== a && b !== b))) return true;
  if (typeof a !== "object" || typeof b !== "object" || a === null || b === null) return false;
  if (strict && Object.getPrototypeOf(a) !== Object.getPrototypeOf(b)) return false;
  if (a instanceof Date && b instanceof Date) return a.getTime() === b.getTime();
  if (a instanceof RegExp && b instanceof RegExp) return String(a) === String(b);
  for (const [x, y] of seen) if (x === a && y === b) return true;
  seen.push([a, b]);
  if (Array.isArray(a) !== Array.isArray(b)) return false;
  if (a instanceof Map && b instanceof Map) {
    if (a.size !== b.size) return false;
    for (const [k, v] of a) if (!b.has(k) || !deepEqual(v, b.get(k), strict, seen)) return false;
    return true;
  }
  if (a instanceof Set && b instanceof Set) {
    if (a.size !== b.size) return false;
    for (const v of a) if (!b.has(v)) return false;
    return true;
  }
  const ka = Object.keys(a), kb = Object.keys(b);
  if (ka.length !== kb.length) return false;
  for (const k of ka) {
    if (!Object.prototype.hasOwnProperty.call(b, k)) return false;
    if (!deepEqual(a[k], b[k], strict, seen)) return false;
  }
  return true;
}

export const types = {
  isDate: (v) => v instanceof Date,
  isRegExp: (v) => v instanceof RegExp,
  isPromise: (v) => v instanceof Promise,
  isMap: (v) => v instanceof Map,
  isSet: (v) => v instanceof Set,
  isTypedArray: (v) => ArrayBuffer.isView(v) && !(v instanceof DataView),
  isUint8Array: (v) => v instanceof Uint8Array,
  isNativeError: (v) => v instanceof Error,
  isAsyncFunction: (v) => typeof v === "function" && v.constructor && v.constructor.name === "AsyncFunction",
  isGeneratorFunction: (v) => typeof v === "function" && v.constructor && /GeneratorFunction$/.test(v.constructor.name)
};

export const isArray = Array.isArray;
export function isString(v) { return typeof v === "string"; }
export function isFunction(v) { return typeof v === "function"; }
export function isObject(v) { return v !== null && typeof v === "object"; }
export function isError(v) { return v instanceof Error; }
export function isRegExp(v) { return v instanceof RegExp; }
export function isDate(v) { return v instanceof Date; }
export function isPrimitive(v) { return v === null || (typeof v !== "object" && typeof v !== "function"); }

export default { format, inspect, inherits, promisify, callbackify, deprecate,
  isDeepStrictEqual, types, isArray, isString, isFunction, isObject, isError,
  isRegExp, isDate, isPrimitive };
