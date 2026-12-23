// node_modules/.bin: one small sh script per `bin' a package declares.
//
// npm makes these SYMLINKS to the package's own file and relies on its
// `#!/usr/bin/env node'.  Neither half exists on Plan 9 -- no symlinks,
// no /usr/bin/env -- so qpm writes a two-line sh script that names the
// interpreter itself:
//
//	#!/bin/sh
//	exec node "${0%/*}/../semver/bin/semver.js" "$@"
//
// `${0%/*}' is the .bin directory, so the tree can be moved.  The same
// file works on Unix, where it costs one exec over a symlink.  Only
// packages placed at the TOP of node_modules are linked, which is what
// npm links into the project's .bin; a name two packages both claim goes
// to the one the project depends on directly.

/** A bin NAME is a file name: no separators, nothing that climbs. */
function safeName(n) {
  return typeof n === "string" && n !== "" && n !== "." && n !== ".." &&
    !/[\/\\\0]/.test(n);
}

/** A bin TARGET stays inside its package: relative, no "..". */
function safeTarget(t) {
  if (typeof t !== "string" || t === "") return null;
  const parts = t.replace(/\\/g, "/").split("/").filter((p) => p !== "" && p !== ".");
  if (t.startsWith("/") || parts.length === 0 || parts.includes("..")) return null;
  return parts.join("/");
}

/**
 * The bins one manifest declares, as [name, target] pairs.
 * @param {object} manifest
 */
export function declaredBins(manifest) {
  const bin = manifest && manifest.bin;
  const out = [];
  if (typeof bin === "string") {
    const name = String(manifest.name || "").replace(/^@[^/]*\//, "");
    const target = safeTarget(bin);
    if (safeName(name) && target) out.push([name, target]);
  } else if (bin && typeof bin === "object") {
    for (const k of Object.keys(bin)) {
      const target = safeTarget(bin[k]);
      if (safeName(k) && target) out.push([k, target]);
    }
  }
  return out;
}

/**
 * Plan the project's .bin.  `packages' is the top-level installed set:
 * {dir, manifest} with dir relative to node_modules ("semver",
 * "@scope/x").  Returns name -> "dir/target", direct dependencies last
 * so that they win.
 * @param {{dir: string, manifest: object}[]} packages
 * @param {Set<string>} direct
 */
export function planBins(packages, direct) {
  const ordered = packages.filter((p) => !direct.has(p.dir))
    .concat(packages.filter((p) => direct.has(p.dir)));
  /** @type {Map<string, string>} */
  const bins = new Map();
  for (const p of ordered) {
    for (const [name, target] of declaredBins(p.manifest)) {
      bins.set(name, p.dir + "/" + target);
    }
  }
  return bins;
}

/**
 * The interpreter a bin wants, from its first line.  No #! (or one that
 * names node) means node, which is what npm's own wrappers assume.
 * @param {string} firstLine
 */
export function interpreterFor(firstLine) {
  const m = /^#!\s*(\S+)(?:\s+(\S+))?/.exec(firstLine || "");
  if (!m) return "node";
  const base = m[1].replace(/^.*\//, "");
  const prog = base === "env" && m[2] ? m[2].replace(/^.*\//, "") : base;
  if (/^node(js)?$/.test(prog)) return "node";
  if (/^(sh|bash|dash|ksh)$/.test(prog)) return "sh";
  return prog;
}

/** The text of one .bin wrapper. */
export function wrapperText(name, relTarget, interp) {
  return "#!/bin/sh\n" +
    "# qpm: " + name + " -> " + relTarget + "\n" +
    "exec " + interp + " \"${0%/*}/../" + relTarget.replace(/["\\$`]/g, "\\$&") + "\" \"$@\"\n";
}

/**
 * Write node_modules/.bin for an installed tree.
 * @param {import('./host.js').Host} host
 * @param {string} rootDir
 * @param {{relPath: string}[]} placement
 * @param {object} manifest the project's own package.json
 * @param {(m: string) => void} log
 * @returns {Promise<string[]>} the names linked
 */
export async function linkBins(host, rootDir, placement, manifest, log) {
  const packages = [];
  for (const place of placement) {
    const m = /^node_modules\/((?:@[^/]+\/)?[^/]+)$/.exec(place.relPath);
    if (!m) continue;
    const pj = host.pathJoin(rootDir, "node_modules", ...m[1].split("/"), "package.json");
    if (!(await host.exists(pj))) continue;
    try {
      packages.push({ dir: m[1], manifest: JSON.parse(await host.readText(pj)) });
    } catch {
      /* a package.json that does not parse declares no bins */
    }
  }
  const direct = new Set();
  for (const sec of ["dependencies", "devDependencies", "optionalDependencies"]) {
    for (const k of Object.keys((manifest && manifest[sec]) || {})) direct.add(k);
  }
  const bins = planBins(packages, direct);
  const binDir = host.pathJoin(rootDir, "node_modules", ".bin");
  if (await host.exists(binDir)) await host.removeTree(binDir);
  if (bins.size === 0) return [];
  await host.mkdirp(binDir);
  const names = [...bins.keys()].sort();
  let warned = false;
  for (const name of names) {
    const rel = bins.get(name);
    const file = host.pathJoin(rootDir, "node_modules", ...rel.split("/"));
    let first = "";
    if (await host.exists(file)) {
      first = (await host.readText(file)).split("\n", 1)[0];
    } else {
      log("warn    bin " + name + ": " + rel + " is missing");
    }
    const path = host.pathJoin(binDir, name);
    await host.writeText(path, wrapperText(name, rel, interpreterFor(first)));
    if (typeof host.makeExecutable === "function") {
      await host.makeExecutable(path);
    } else if (!warned) {
      warned = true;
      log("warn    this host cannot set the execute bit; .bin wrappers are not executable");
    }
  }
  log("linked  " + names.length + " bin(s) into node_modules/.bin");
  return names;
}
