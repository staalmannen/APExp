// node:path, POSIX flavour only (Plan 9 paths are POSIX-shaped).
// Pure: no engine API, so it runs and is tested anywhere.  cwd() for
// resolve() is supplied by the runtime through setCwdProvider.

let cwdProvider = () => "/";
export function setCwdProvider(fn) { cwdProvider = fn; }

export const sep = "/";
export const delimiter = ":";

function normalizeString(path, allowAboveRoot) {
  const out = [];
  for (const part of path.split("/")) {
    if (part === "" || part === ".") continue;
    if (part === "..") {
      if (out.length && out[out.length - 1] !== "..") out.pop();
      else if (allowAboveRoot) out.push("..");
    } else {
      out.push(part);
    }
  }
  return out.join("/");
}

export function isAbsolute(p) { return String(p).startsWith("/"); }

export function normalize(p) {
  p = String(p);
  if (p === "") return ".";
  const abs = p.startsWith("/");
  const trailing = p.endsWith("/");
  let s = normalizeString(p, !abs);
  if (s === "" && !abs) s = ".";
  if (s !== "" && trailing) s += "/";
  return abs ? "/" + s : s;
}

export function join(...parts) {
  const joined = parts.map(String).filter((x) => x !== "").join("/");
  return joined === "" ? "." : normalize(joined);
}

export function resolve(...parts) {
  let resolved = "";
  let abs = false;
  for (let i = parts.length - 1; i >= -1 && !abs; i--) {
    const p = i >= 0 ? String(parts[i]) : cwdProvider();
    if (p === "") continue;
    resolved = p + "/" + resolved;
    abs = p.startsWith("/");
  }
  const s = normalizeString(resolved, !abs);
  return abs ? "/" + s : (s || ".");
}

/** resolve() against an explicit base, with no cwd involved. */
export function resolvePath(base, p) {
  return p.startsWith("/") ? normalize(p).replace(/(.)\/$/, "$1") : resolve(base, p);
}

export function relative(from, to) {
  from = resolve(from); to = resolve(to);
  if (from === to) return "";
  const f = from === "/" ? [] : from.slice(1).split("/");
  const t = to === "/" ? [] : to.slice(1).split("/");
  let i = 0;
  while (i < f.length && i < t.length && f[i] === t[i]) i++;
  return f.slice(i).map(() => "..").concat(t.slice(i)).join("/");
}

export function dirname(p) {
  // Node's own scan: the slash before the last component, with any
  // repeated slashes in front of it KEPT ("a//b" -> "a/", "///a" -> "//").
  p = String(p);
  if (p === "") return ".";
  const hasRoot = p[0] === "/";
  let end = -1, matchedSlash = true;
  for (let i = p.length - 1; i >= 1; i--) {
    if (p[i] === "/") {
      if (!matchedSlash) { end = i; break; }
    } else {
      matchedSlash = false;
    }
  }
  if (end === -1) return hasRoot ? "/" : ".";
  if (hasRoot && end === 1) return "//";
  return p.slice(0, end);
}

export function basename(p, ext) {
  p = String(p);
  let end = p.length;
  while (end > 1 && p[end - 1] === "/") end--;
  if (end === 1 && p[0] === "/") return "";
  const start = p.lastIndexOf("/", end - 1) + 1;
  let b = p.slice(start, end);
  if (ext !== undefined && b.endsWith(ext) && b !== ext) b = b.slice(0, b.length - ext.length);
  return b;
}

export function extname(p) {
  const b = basename(p);
  const i = b.lastIndexOf(".");
  if (i <= 0 || b === "..") return "";
  return b.slice(i);
}

export function parse(p) {
  p = String(p);
  const root = p.startsWith("/") ? "/" : "";
  let end = p.length;
  while (end > 1 && p[end - 1] === "/") end--;
  const trimmed = p.slice(0, end);
  const idx = trimmed.lastIndexOf("/");
  const dir = idx > 0 ? trimmed.slice(0, idx) : (idx === 0 ? "/" : "");
  const base = basename(p);
  const ext = extname(p);
  return { root, dir, base, ext, name: ext ? base.slice(0, base.length - ext.length) : base };
}

export function format(o) {
  const dir = o.dir || o.root || "";
  const base = o.base || ((o.name || "") + (o.ext || ""));
  if (!dir) return base;
  return dir === o.root ? dir + base : dir + "/" + base;
}

export function toNamespacedPath(p) { return p; }

const path = { sep, delimiter, isAbsolute, normalize, join, resolve, relative,
  dirname, basename, extname, parse, format, toNamespacedPath };
path.posix = path;
export default path;
