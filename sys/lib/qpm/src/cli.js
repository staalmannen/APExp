// qpm command dispatch. Engine-independent: the entry point chooses the
// host adapter (bin/qpm.mjs passes the Node one, bin/qpm-qjs.js the
// QuickJS one), so nothing here imports Node or QuickJS modules.

import { createRegistryClient } from "./registry-client.js";
import { installProject } from "./installer.js";
import { resolveDependencies, flattenResolved } from "./resolver.js";
import { makeFetchPackument } from "./host.js";
import { parseLockfile, preferredVersionsFromLockfile } from "./lockfile.js";
import { planPlacement } from "./placement.js";
import { parseArgs } from "./args.js";
import { parsePackageSpec, chooseVersion, addToManifest } from "./add.js";
import { planRun, listScripts, findPackageRoot } from "./run-script.js";

const VERSION = "0.0.1";

function usage() {
  return [
    "qpm " + VERSION + " — portable npm-compatible package manager",
    "",
    "Usage:",
    "  qpm install              Install dependencies from package.json",
    "  qpm install <pkg>[@range]...  Add packages to package.json and install",
    "  qpm info <pkg> [range]   Show package metadata from the registry",
    "  qpm resolve              Resolve dependency graph (no install)",
    "  qpm run <script> [-- args]  Run a package.json script (pre/post too)",
    "  qpm run                  List the package.json scripts",
    "  qpm test | qpm start     Shorthand for run test / run start",
    "  qpm help                 Show this help",
    "",
    "Options:",
    "  --dir <path>             Project directory (default: cwd)",
    "  --registry <url>         Registry base URL",
    "  --dev                    Include devDependencies on install/resolve",
    "  -D, --save-dev           With install <pkg>: record in devDependencies",
    "  --if-present             With run: a missing script is not an error",
    "  -s, --silent             With run: do not echo the commands",
    "  --json                   Machine-readable output where applicable"
  ].join("\n");
}

export { parseArgs };

/**
 * @param {object} options
 * @param {string[]} options.argv
 * @param {(msg: string) => void} [options.log]
 * @param {(msg: string) => void} [options.err]
 * @param {import('./host.js').Host} options.host
 * @returns {Promise<number>} exit code
 */
export async function runCli(options) {
  const log = options.log || console.log;
  // QuickJS's console has log and nothing else, so console.error is not
  // assumed; entry points pass their own err where they can.
  const err = options.err ||
    (typeof console.error === "function" ? console.error : console.log);
  const host = options.host;
  if (!host) throw new Error("runCli: options.host is required");
  let parsed;
  try {
    parsed = parseArgs(options.argv || []);
  } catch (e) {
    err(e.message);
    err(usage());
    return 2;
  }

  const { command, args, flags } = parsed;
  if (flags.help || command === "help" || command === "--help") {
    log(usage());
    return 0;
  }

  const rootDir = flags.dir || host.cwd();

  try {
    if (command === "info" || command === "view") {
      return await cmdInfo(host, args, flags, log, err);
    }
    if (command === "install" || command === "i") {
      return await cmdInstall(host, rootDir, flags, log, err, args);
    }
    if (command === "run" || command === "run-script" || command === "rum" || command === "urn") {
      return await cmdRun(host, flags, log, err, args);
    }
    if (command === "test" || command === "t" || command === "tst" || command === "start") {
      return await cmdRun(host, flags, log, err, [command === "start" ? "start" : "test"].concat(args));
    }
    if (command === "resolve") {
      return await cmdResolve(host, rootDir, flags, log, err);
    }
    err("Unknown command: " + command);
    err(usage());
    return 2;
  } catch (e) {
    // V8's stack starts with "Error: message"; QuickJS's is frames only.
    const head = String(e);
    const stack = e && e.stack ? String(e.stack) : "";
    err(stack.startsWith(head) ? stack : stack ? head + "\n" + stack : head);
    return 1;
  }
}

async function cmdInfo(host, args, flags, log, err) {
  const name = args[0];
  const range = args[1] || "latest";
  if (!name) {
    err("usage: qpm info <package> [range]");
    return 2;
  }
  const client = createRegistryClient(host, { registry: flags.registry || undefined });
  const { version, metadata } = await client.getVersion(name, range);
  const dist = metadata.dist || {};
  if (flags.json) {
    log(JSON.stringify({ name, version, description: metadata.description || null, dist }, null, 2));
    return 0;
  }
  log(name + "@" + version);
  if (metadata.description) log(metadata.description);
  log("tarball:   " + (dist.tarball || "(none)"));
  log("integrity: " + (dist.integrity || dist.shasum || "(none)"));
  const deps = metadata.dependencies;
  if (deps && Object.keys(deps).length) {
    log("dependencies:");
    for (const k of Object.keys(deps).sort()) {
      log("  " + k + ": " + deps[k]);
    }
  }
  return 0;
}

async function cmdInstall(host, rootDir, flags, log, err, args) {
  if (args && args.length) {
    // npm install <pkg>...: record each in package.json, then install.
    const manifestPath = host.pathJoin(rootDir, "package.json");
    let manifest = {};
    if (await host.exists(manifestPath)) {
      manifest = JSON.parse(await host.readText(manifestPath));
    } else {
      await host.mkdirp(rootDir);
      log("creating package.json");
    }
    const fetchPackument = makeFetchPackument(host, flags.registry || undefined);
    const adds = [];
    for (const spec of args) {
      const { name, range } = parsePackageSpec(spec);
      const { version, saved } = chooseVersion(await fetchPackument(name), range);
      adds.push({ name, saved });
      log("add " + name + "@" + version + " (\"" + saved + "\")");
    }
    const section = flags.saveDev ? "devDependencies" : "dependencies";
    manifest = addToManifest(manifest, adds, section);
    await host.writeText(manifestPath, JSON.stringify(manifest, null, 2) + "\n");
  }
  const result = await installProject(host, {
    rootDir,
    registry: flags.registry || undefined,
    // -D records a devDependency, which is pointless unless it is installed
    includeDev: flags.dev || flags.saveDev,
    log: (m) => log(m)
  });
  if (flags.json) {
    log(JSON.stringify({
      installed: result.installed,
      skipped: result.skipped,
      count: result.installed.length
    }, null, 2));
  } else {
    log("done: " + result.installed.length + " installed" +
      (result.skipped.length ? ", " + result.skipped.length + " skipped" : ""));
  }
  return 0;
}

async function cmdResolve(host, rootDir, flags, log) {
  const manifestPath = host.pathJoin(rootDir, "package.json");
  const lockPath = host.pathJoin(rootDir, "package-lock.json");
  const manifest = JSON.parse(await host.readText(manifestPath));
  let preferred = new Map();
  if (await host.exists(lockPath)) {
    try {
      preferred = preferredVersionsFromLockfile(parseLockfile(await host.readText(lockPath)));
    } catch {
      /* ignore bad lock */
    }
  }
  const fetchPackument = makeFetchPackument(host, flags.registry || undefined);
  const resolved = await resolveDependencies(manifest, {
    fetchPackument,
    preferred,
    includeDev: flags.dev
  });
  const placement = planPlacement(resolved);
  if (flags.json) {
    log(JSON.stringify({
      packages: resolved.packages.map((p) => ({ id: p.id, range: p.range })),
      placement: placement.map((p) => ({
        id: p.id,
        path: p.relPath,
        nested: p.nested
      }))
    }, null, 2));
  } else {
    log("resolved " + resolved.packages.length + " package(s):");
    for (const p of resolved.packages) {
      log("  " + p.id + " (requested " + p.range + ")");
    }
    log("placement (" + placement.length + " install path(s)):");
    for (const p of placement) {
      log("  " + p.relPath + " <- " + p.id + (p.nested ? " [nested]" : ""));
    }
  }
  return 0;
}

async function cmdRun(host, flags, log, err, args) {
  if (typeof host.runShell !== "function") {
    err("qpm run: this host cannot run a shell command");
    return 1;
  }
  const initCwd = host.cwd();
  const start = flags.dir || initCwd;
  const rootDir = flags.dir ? flags.dir : await findPackageRoot(host, start);
  if (!rootDir) {
    err("qpm run: no package.json in " + start + " or any directory above it");
    return 1;
  }
  const manifest = JSON.parse(await host.readText(host.pathJoin(rootDir, "package.json")));
  const name = args[0];
  if (!name) {
    for (const line of listScripts(manifest)) log(line);
    return 0;
  }
  const plan = planRun(manifest, name, args.slice(1).concat(flags.rest || []), {
    rootDir,
    initCwd,
    hasServerJs: await host.exists(host.pathJoin(rootDir, "server.js")),
    extraPath: host.nodeShimDir ? [host.nodeShimDir] : []
  });
  if (plan.missing) {
    if (flags.ifPresent) return 0;
    err("Missing script: \"" + name + "\"");
    err("To see a list of scripts, run: qpm run");
    return 1;
  }
  const id = (manifest.name || "") + (manifest.version ? "@" + manifest.version : "");
  for (const step of plan.steps) {
    if (!flags.silent) {
      log("");
      log("> " + (id ? id + " " : "") + step.event);
      log("> " + step.command);
      log("");
    }
    const code = await host.runShell(step.command, {
      cwd: rootDir,
      env: step.env,
      pathPrepend: plan.pathPrepend
    });
    if (code !== 0) {
      if (!flags.silent) {
        err("qpm run: " + step.event + " exited with status " + code + ": " + step.command);
      }
      return code > 0 && code < 256 ? code : 1;
    }
  }
  return 0;
}
