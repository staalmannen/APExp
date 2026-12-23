# qpm

A small, portable package manager for the npm registry, designed to run on
JavaScript engines other than Node.js.

The initial target is QuickJS (including QuickTS builds) on Plan 9. qpm is
**not** intended to require Node.js, V8, C++, or a Unix-like operating system.

## Goals

- Consume packages published to the existing npm registry.
- Keep package resolution and metadata handling independent of the JavaScript
  engine and operating system.
- Make host-specific operations explicit adapters: HTTP, files, directories,
  archive extraction, and command execution.
- Prefer a small, auditable implementation over reproducing the entire npm CLI.
- Eventually support both a conventional `node_modules` layout and a native
  module-cache layout.

## Status

Early prototype. The runtime-independent core now includes:

- npm-compatible semver subset with a growing conformance fixture suite (`semver.js`)
- `package.json` normalization and dependency collection (`manifest.js`)
- registry URL construction and packument version selection (`registry.js`)
- dependency graph resolver that accepts a host-provided `fetchPackument` callback (`resolver.js`)
- `package-lock.json` (v1/v2/v3) read helpers and v3 lockfile generation (`lockfile.js`)
- host capability interface (`host.js`) and a Node.js development adapter (`host-node.js`)
- registry client built on the host interface (`registry-client.js`)

Download, integrity verification, and `node_modules` installation work through
the host adapter (`installer.js`), including **nested placement** when ranges
require multiple versions of the same package (`placement.js`).

A thin Node CLI is available:

```bash
node bin/qpm.mjs install
node bin/qpm.mjs info left-pad '^1.2.0'
node bin/qpm.mjs resolve
```

On QuickJS (including QuickTS on Plan 9 APE) the same commands run through
`bin/qpm-qjs.js`, with a host adapter built only on QuickJS's `std` and `os`
modules (`src/host-qjs.js`):

```sh
qjs --std -m bin/qpm-qjs.js info left-pad '^1.2.0'
qjs --std -m bin/qpm-qjs.js resolve --dir /path/to/project
qjs --std -m bin/qpm-qjs.js install --dir /path/to/project
```

`install <pkg>[@range]...` adds packages the way `npm install <pkg>` does:
each is resolved against the registry and recorded in `package.json`
(created if missing) as `^version` for a dist-tag or exact version, or as
the range you typed; `-D`/`--save-dev` records it under `devDependencies`
and installs those too. `-g` is refused.

On Plan 9, `bin/qpm` is an rc wrapper for the same command, which finds
the qpm tree from its own path (or from `$QPMROOT`):

```sh
bin/qpm install --dir /path/to/project
```

`scripts/qpm-ladder` (also rc) checks a machine in thirteen rungs, from "qjs
prints" through curl, `std.popen`, the test suite, `info`, a one-package
and a nested install, a repeat install, the wrapper, the Node layer, and
`qpm run` with a linked `node_modules/.bin`. Every rung runs
and prints PASS or FAIL; the first FAIL is the one to read:

```sh
rc scripts/qpm-ladder
```

HTTP there is `std.urlGet`, which runs the `curl` command, so `curl` must be
on `PATH` and able to reach `https://registry.npmjs.org`. QuickJS has no
crypto module and no zlib, so `install` uses pure-JS replacements:
`src/sha.js` (SHA-1/256/384/512, no BigInt) and `src/inflate.js` (DEFLATE
and gzip, with the CRC-32 and length trailer checked). An install under
qjs produces the same `node_modules` tree and the same `package-lock.json`
as one under Node.

## Running package.json scripts: `qpm run`

```sh
qpm run                   # list the scripts
qpm run build -- --watch  # prebuild, build --watch, postbuild
qpm test                  # also: qpm start
```

As npm does: `pre<name>`, `<name>` and `post<name>` run in order through
`sh -c` in the package root (the nearest directory with a `package.json`),
the first non-zero status stops the run and becomes qpm's own, and
arguments (positional, or after `--`) go to the main script only, quoted
for sh. Every `node_modules/.bin` from the root upwards is put on `PATH`,
and `npm_lifecycle_event`, `npm_lifecycle_script`, `npm_package_name`,
`npm_package_version`, `npm_package_json`, `npm_command` and `INIT_CWD`
are set. `start` with no script runs `node server.js` if it exists.
`--if-present` makes a missing script succeed; `-s` stops the echo.

Under QuickJS a script line saying `node x.js` runs the Node layer below:
`shim/node` is on `PATH` after the `.bin` directories, and only there, so
nothing outside a script is told that Node is installed.

`install` writes `node_modules/.bin` for the `bin` entries of the packages
at the top of `node_modules`, a direct dependency winning a name two
packages claim. They are two-line sh scripts rather than npm's symlinks --
Plan 9 has neither symlinks nor `/usr/bin/env` -- that name the
interpreter from the target's `#!` line (`node` when there is none):

```sh
#!/bin/sh
exec node "${0%/*}/../semver/bin/semver.js" "$@"
```

Lifecycle scripts of INSTALLED packages (`preinstall`, `install`,
`postinstall`) are never run.

## Running what you install: the Node layer

`node/` is a small Node.js layer for QuickJS, so that CommonJS packages
installed by qpm can be `require()`d and run:

```sh
qjs --std -m bin/node-qjs.js app.js args...
qjs --std -m bin/node-qjs.js -e 'console.log(require("lodash").chunk([1,2,3], 2))'
```

It provides `require` (Node's resolution: `main`, `node_modules`, and
`exports` with conditions, subpaths and patterns), `process`, `Buffer`,
`console`, timers, and the built-ins `path`, `fs` (sync, plus callback and
promise forms of the same calls), `util`, `events`, `assert`, `os`, `tty`,
`child_process` (the `*Sync` forms), `crypto` (hashes and random bytes),
`zlib` (decompression only), `string_decoder`, `url` (file URLs), `timers`
and `module`. Asking for anything else -- `stream`, `http`, `net`,
`readline`, `worker_threads` and so on -- throws a clear "not available"
error rather than half-working.

Measured against real Node with the same script: lodash, semver, yargs,
commander, js-yaml, moment, dayjs, chalk, debug, uuid, ms, minimist,
underscore, ini and others give identical output; fast-glob stops at
`stream`. `tests/node-fixture` is the offline check: its `expected.txt`
was printed by real Node, and the layer must print the same.

Not a Node replacement: no ES-module packages through `require`, no
network, no streams, and `process.platform` is `plan9` on Plan 9.

I/O stays behind the host adapter so the same core can run on Node (dev) or on
QuickJS with a small POSIX/C layer (libcurl, zlib, etc.). See [DESIGN.md](DESIGN.md).

### Development smoke tests (Node)

```bash
node --input-type=module -e 'import("./tests/run.js")'
node bin/qpm.mjs info left-pad '^1.2.0'
node bin/qpm.mjs install --dir /path/to/project
node scripts/install-demo.mjs
```

## Quick start

The core is written as ECMAScript modules and has no Node.js imports:

```js
import { selectVersion } from "./src/registry.js";

const packument = {
  versions: {
    "1.2.0": {},
    "1.3.0": {},
    "2.0.0": {}
  },
  "dist-tags": { latest: "2.0.0" }
};

const version = selectVersion(packument, "^1.2.0");
console.log(version); // "1.3.0"
```

The core accepts metadata as ordinary JavaScript objects. A future host adapter
will retrieve that metadata from `https://registry.npmjs.org/`.

## Runtime requirements

The core uses standard ECMAScript features (ES modules, `const`/`let`,
`Map`, and JSON). It deliberately avoids:

- `require()` and Node.js built-in modules
- `process`, `Buffer`, and Node-specific globals
- shell commands and POSIX assumptions
- a dependency on a particular HTTP or filesystem API

A host integration supplies those capabilities. This makes the core suitable
for QuickJS and other compact JavaScript engines, subject to their ES module
support.

## Development

Run the test file with a compatible JavaScript shell that supports ES modules.
The test suite is intentionally dependency-free:

```sh
qjs --std -m tests/run.js
```

A successful run prints a summary similar to:

```text
qpm core tests
---------------
All tests passed (261 assertions).
```

The same file runs unchanged under Node
(`node --input-type=module -e 'import("./tests/run.js")'`). Nothing it
imports may use Node built-ins or `TextEncoder`/`TextDecoder`/`URL`, which
QuickJS does not have: tar parsing is in `src/tar-core.js`, hashing in
`src/sha.js` and gunzip in `src/inflate.js` (checked against fixtures
made by Node's zlib, `tests/gzip-fixtures.js`), UTF-8 in `src/utf8.js`, and argument parsing in
`src/args.js` so that testing it does not load the Node host.

If an assertion fails, the runner prints a failure count and re-throws the
error so the JavaScript shell reports the failure (and exits unsuccessfully).

The exact invocation may vary with how QuickJS is built and how module loading
is configured.

## License

MIT -- see [LICENSE](LICENSE).
