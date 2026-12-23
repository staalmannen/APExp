// Node's CommonJS module resolution, as pure functions over a tiny
// filesystem interface, so that it can be tested under any engine with
// an in-memory tree.
//
//   fsapi = { isFile(path) -> bool, isDir(path) -> bool,
//             readText(path) -> string | null }
//
// Covers what packages on npm actually rely on: relative and absolute
// paths, the extension and index search, package.json "main", the
// node_modules walk, and "exports" (a string, the "." entry, condition
// objects, subpaths, and "./x/*" patterns), with the conditions
// "require", "node" and "default".  Not covered: "imports" (#name),
// self-reference by package name, and NODE_PATH.

import { dirname, join, resolvePath } from "./lib/path.js";

export const EXTENSIONS = [".js", ".json", ".cjs"];
const CONDITIONS = ["require", "node", "default"];

function readJSON(fsapi, path) {
  const text = fsapi.readText(path);
  if (text === null || text === undefined) return null;
  try { return JSON.parse(text); } catch (_) { return null; }
}

function loadAsFile(fsapi, x) {
  if (fsapi.isFile(x)) return x;
  for (const ext of EXTENSIONS) {
    if (fsapi.isFile(x + ext)) return x + ext;
  }
  return null;
}

function loadIndex(fsapi, x) {
  for (const ext of EXTENSIONS) {
    const p = join(x, "index" + ext);
    if (fsapi.isFile(p)) return p;
  }
  return null;
}

function loadAsDirectory(fsapi, x) {
  const pkg = readJSON(fsapi, join(x, "package.json"));
  if (pkg && typeof pkg.main === "string" && pkg.main !== "") {
    const m = join(x, pkg.main);
    const hit = loadAsFile(fsapi, m) || loadIndex(fsapi, m);
    if (hit) return hit;
  }
  return loadIndex(fsapi, x);
}

/** Pick a target from an "exports" value by condition; null if none. */
function pickCondition(value) {
  if (typeof value === "string") return value;
  if (Array.isArray(value)) {
    for (const v of value) {
      const t = pickCondition(v);
      if (t !== null) return t;
    }
    return null;
  }
  if (value && typeof value === "object") {
    for (const key of Object.keys(value)) {
      if (CONDITIONS.indexOf(key) >= 0) {
        const t = pickCondition(value[key]);
        if (t !== null) return t;
      }
    }
  }
  return null;
}

/**
 * Resolve a subpath ("." or "./x") through a package's "exports".
 * Returns the target relative path, or null when exports does not
 * provide it (Node then throws ERR_PACKAGE_PATH_NOT_EXPORTED).
 */
export function resolveExports(exportsField, subpath) {
  let map = exportsField;
  // A string, an array, or an object of conditions all mean ".".
  const isSubpathMap = map && typeof map === "object" && !Array.isArray(map) &&
    Object.keys(map).some((k) => k.startsWith("."));
  if (!isSubpathMap) map = { ".": map };
  if (Object.prototype.hasOwnProperty.call(map, subpath)) {
    return pickCondition(map[subpath]);
  }
  // Patterns: the longest key whose "*" matches.
  let best = null, bestStar = "";
  for (const key of Object.keys(map)) {
    const star = key.indexOf("*");
    if (star < 0) continue;
    const pre = key.slice(0, star), post = key.slice(star + 1);
    if (subpath.startsWith(pre) && subpath.endsWith(post) && subpath.length >= key.length - 1) {
      if (best === null || pre.length > best.length) {
        best = key;
        bestStar = subpath.slice(pre.length, subpath.length - post.length);
      }
    }
  }
  if (best !== null) {
    const t = pickCondition(map[best]);
    return t === null ? null : t.split("*").join(bestStar);
  }
  return null;
}

/** Split "pkg/sub" or "@scope/pkg/sub" into name and "./sub" (or "."). */
export function splitSpecifier(spec) {
  const parts = spec.split("/");
  const n = spec.startsWith("@") ? 2 : 1;
  const name = parts.slice(0, n).join("/");
  const rest = parts.slice(n).join("/");
  return { name, subpath: rest === "" ? "." : "./" + rest };
}

function loadNodeModules(fsapi, spec, fromDir) {
  const { name, subpath } = splitSpecifier(spec);
  let dir = fromDir;
  for (;;) {
    if (!dir.endsWith("/node_modules")) {
      const pkgDir = join(dir, "node_modules", name);
      if (fsapi.isDir(pkgDir)) {
        const pkg = readJSON(fsapi, join(pkgDir, "package.json"));
        if (pkg && pkg.exports !== undefined && pkg.exports !== null) {
          const target = resolveExports(pkg.exports, subpath);
          if (target === null) {
            const e = new Error("Package subpath '" + subpath + "' is not defined by \"exports\" in " +
              join(pkgDir, "package.json"));
            e.code = "ERR_PACKAGE_PATH_NOT_EXPORTED";
            throw e;
          }
          const p = join(pkgDir, target);
          if (fsapi.isFile(p)) return p;
        } else {
          const p = subpath === "." ? pkgDir : join(pkgDir, subpath);
          const hit = loadAsFile(fsapi, p) || loadAsDirectory(fsapi, p);
          if (hit) return hit;
        }
      }
    }
    if (dir === "/" || dir === "." || dir === "") return null;
    const up = dirname(dir);
    if (up === dir) return null;
    dir = up;
  }
}

/**
 * Resolve a require() specifier from the directory of the requiring
 * file.  Returns an absolute path; throws MODULE_NOT_FOUND otherwise.
 * Built-in names are the caller's to check first.
 */
export function resolveModule(fsapi, spec, fromDir) {
  let hit = null;
  if (spec.startsWith("./") || spec.startsWith("../") || spec.startsWith("/") ||
      spec === "." || spec === "..") {
    const x = resolvePath(fromDir, spec);
    hit = loadAsFile(fsapi, x) || loadAsDirectory(fsapi, x);
  } else {
    hit = loadNodeModules(fsapi, spec, fromDir);
  }
  if (!hit) {
    const e = new Error("Cannot find module '" + spec + "' from '" + fromDir + "'");
    e.code = "MODULE_NOT_FOUND";
    throw e;
  }
  return hit;
}
