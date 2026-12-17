// `qpm run`: package.json scripts, the way npm runs them.
//
// Engine-independent.  Everything here is planning -- which commands, in
// which order, with what environment -- and the host only has to run one
// shell command line (host.runShell).  That split is what lets the
// planning be tested on any engine without starting a shell.
//
// What npm does and qpm copies:
//   - `run X' runs preX, X, postX, in that order, stopping at the first
//     non-zero exit status, which becomes qpm's own;
//   - each line goes to `sh -c', in the package root, with every
//     node_modules/.bin from the root upwards prepended to PATH;
//   - arguments after `--' are appended to X (not to preX or postX),
//     each quoted for sh;
//   - `start' with no script runs `node server.js' if server.js exists;
//   - npm_lifecycle_event, npm_lifecycle_script, npm_package_name,
//     npm_package_version, npm_package_json, npm_command and INIT_CWD are
//     set, since build scripts read them.
// What it does not: npm_package_* for every manifest field, npm_config_*,
// and the lifecycle scripts of INSTALLED packages (install never runs
// those -- see installer.js).

/** Quote one argument for sh: bare if it is plainly safe, else '...'. */
export function shellQuote(arg) {
  const s = String(arg);
  if (s !== "" && /^[A-Za-z0-9_\/.,:=@%+-]+$/.test(s)) return s;
  return "'" + s.replace(/'/g, "'\\''") + "'";
}

/** The directory part of a "/"-separated path ("/" stays "/"). */
function parentDir(p) {
  const i = p.replace(/\/+$/, "").lastIndexOf("/");
  if (i < 0) return null;
  return i === 0 ? "/" : p.slice(0, i);
}

/**
 * Every node_modules/.bin from dir up to the root, nearest first --
 * npm's own order, so a project's tool wins over an enclosing one's.
 * @param {string} dir absolute
 */
export function binDirs(dir) {
  const out = [];
  let cur = dir.replace(/\/+$/, "") || "/";
  for (;;) {
    const base = cur.endsWith("/node_modules") ? null : cur;
    if (base !== null) out.push((base === "/" ? "" : base) + "/node_modules/.bin");
    const up = parentDir(cur);
    if (up === null || up === cur) break;
    cur = up;
  }
  return out;
}

/**
 * Find the package root: the nearest directory, from start upwards, that
 * holds a package.json.  npm calls it the prefix.
 * @param {import('./host.js').Host} host
 * @param {string} start absolute
 * @returns {Promise<string|null>}
 */
export async function findPackageRoot(host, start) {
  let cur = start.replace(/\/+$/, "") || "/";
  for (;;) {
    if (await host.exists(host.pathJoin(cur, "package.json"))) return cur;
    const up = parentDir(cur);
    if (up === null || up === cur) return null;
    cur = up;
  }
}

/**
 * Plan `run <name>`: the commands, in order, each with its environment.
 *
 * @param {object} manifest parsed package.json
 * @param {string} name script name
 * @param {string[]} extra arguments after `--'
 * @param {object} ctx
 * @param {string} ctx.rootDir absolute package root
 * @param {string} ctx.initCwd where the user typed the command
 * @param {boolean} [ctx.hasServerJs] for `start''s default
 * @param {string[]} [ctx.extraPath] directories after the .bin ones (the node shim)
 * @returns {{steps: {event: string, script: string, command: string, env: Record<string,string>}[],
 *            pathPrepend: string[]} | {missing: true}}
 */
export function planRun(manifest, name, extra, ctx) {
  const scripts = (manifest && manifest.scripts) || {};
  let main = typeof scripts[name] === "string" ? scripts[name] : null;
  if (main === null && name === "start" && ctx.hasServerJs) main = "node server.js";
  if (main === null) return { missing: true };

  const events = [];
  if (typeof scripts["pre" + name] === "string") events.push(["pre" + name, scripts["pre" + name]]);
  events.push([name, main]);
  if (typeof scripts["post" + name] === "string") events.push(["post" + name, scripts["post" + name]]);

  const tail = (extra || []).map(shellQuote).join(" ");
  const steps = events.map(([event, script]) => {
    const command = event === name && tail ? script + " " + tail : script;
    return {
      event,
      script,
      command,
      env: {
        npm_lifecycle_event: event,
        npm_lifecycle_script: script,
        npm_package_name: manifest.name !== undefined ? String(manifest.name) : "",
        npm_package_version: manifest.version !== undefined ? String(manifest.version) : "",
        npm_package_json: (ctx.rootDir === "/" ? "" : ctx.rootDir) + "/package.json",
        npm_command: name === "test" || name === "start" ? name : "run-script",
        npm_config_user_agent: "qpm/0.0",
        INIT_CWD: ctx.initCwd
      }
    };
  });
  return {
    steps,
    pathPrepend: binDirs(ctx.rootDir).concat(ctx.extraPath || [])
  };
}

/** `run' with no name: the scripts, npm's listing shape. */
export function listScripts(manifest) {
  const scripts = (manifest && manifest.scripts) || {};
  const names = Object.keys(scripts).filter((k) => typeof scripts[k] === "string");
  if (names.length === 0) return [];
  const lifecycle = ["test", "start", "stop", "restart"];
  const out = [];
  const life = names.filter((n) => lifecycle.includes(n));
  const rest = names.filter((n) => !lifecycle.includes(n));
  if (life.length) {
    out.push("Lifecycle scripts included in " + (manifest.name || "this package") + ":");
    for (const n of life) out.push("  " + n, "    " + scripts[n]);
  }
  if (rest.length) {
    out.push((life.length ? "\n" : "") + "available via `npm run-script`:");
    for (const n of rest) out.push("  " + n, "    " + scripts[n]);
  }
  return out;
}
