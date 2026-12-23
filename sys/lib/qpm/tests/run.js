import { compareVersions, satisfies, maxSatisfying } from "../src/semver.js";
import { normalizeManifest, validatePackageName, collectDependencies } from "../src/manifest.js";
import { packageMetadataURL, selectVersion, getDistInfo } from "../src/registry.js";
import { resolveDependencies, flattenResolved } from "../src/resolver.js";
import { parseLockfile, preferredVersionsFromLockfile, buildLockfile, stringifyLockfile } from "../src/lockfile.js";
import { assertHost, makeFetchPackument } from "../src/host.js";
import { COMPARE, SATISFIES, MAX_SATISFYING } from "./semver-fixtures.js";

let assertions = 0;
let failures = [];

console.log("qpm core tests");
console.log("---------------");

function equal(actual, expected, label) {
  assertions++;
  if (actual !== expected) {
    failures.push(label + ": expected " + String(expected) + ", got " + String(actual));
  }
}
function truth(value, label) {
  assertions++;
  if (!value) failures.push(label + ": expected true");
}
function falsy(value, label) {
  assertions++;
  if (value) failures.push(label + ": expected false");
}

try {
  // ========== semver fixtures ==========
  for (const [a, b, exp] of COMPARE) {
    equal(compareVersions(a, b), exp, "compare " + a + " vs " + b);
  }
  for (const [ver, range, exp] of SATISFIES) {
    const got = satisfies(ver, range);
    if (exp) truth(got, "satisfies(" + ver + ", " + range + ")");
    else falsy(got, "!satisfies(" + ver + ", " + range + ")");
  }
  for (const [versions, range, exp] of MAX_SATISFYING) {
    equal(maxSatisfying(versions, range), exp, "maxSatisfying " + range);
  }

  // ========== manifest ==========
  const manifest = normalizeManifest({
    name: "demo",
    dependencies: { zod: "^3.0.0" },
    devDependencies: { testlib: "~1.2.0" }
  });
  equal(manifest.dependencies.zod.range, "^3.0.0", "manifest dependency");
  equal(manifest.dependencies.testlib.section, "devDependencies", "manifest section");
  truth(validatePackageName("@scope/pkg"), "scoped package name");
  truth(!validatePackageName("../escape"), "reject path traversal name");
  truth(!validatePackageName(""), "reject empty name");
  truth(validatePackageName("left-pad"), "simple name");

  const collected = collectDependencies(manifest, { includeDev: true });
  equal(collected.length, 2, "collectDependencies count");
  equal(collected[0].name, "testlib", "collectDependencies sorted");

  // ========== registry ==========
  equal(packageMetadataURL("@scope/pkg"), "https://registry.npmjs.org/@scope%2fpkg", "scoped metadata URL");
  equal(packageMetadataURL("left-pad"), "https://registry.npmjs.org/left-pad", "unscoped metadata URL");

  const packument = {
    versions: {
      "1.0.0": { dist: { tarball: "https://example.com/a-1.0.0.tgz", integrity: "sha512-aaa" } },
      "1.4.0": { dist: { tarball: "https://example.com/a-1.4.0.tgz", integrity: "sha512-bbb" } },
      "2.0.0": { dist: { tarball: "https://example.com/a-2.0.0.tgz", integrity: "sha512-ccc" } }
    },
    "dist-tags": { latest: "2.0.0" }
  };
  equal(selectVersion(packument, "^1.0.0"), "1.4.0", "registry version selection");
  equal(selectVersion(packument, "latest"), "2.0.0", "latest dist-tag");
  const dist = getDistInfo(packument.versions["1.4.0"]);
  equal(dist.integrity, "sha512-bbb", "dist integrity");

  // ========== resolver (in-memory registry) ==========
  const registry = {
    "left-pad": {
      name: "left-pad",
      "dist-tags": { latest: "1.3.0" },
      versions: {
        "1.2.0": {
          name: "left-pad",
          version: "1.2.0",
          dist: { tarball: "https://registry.npmjs.org/left-pad/-/left-pad-1.2.0.tgz", integrity: "sha512-lp1" }
        },
        "1.3.0": {
          name: "left-pad",
          version: "1.3.0",
          dist: { tarball: "https://registry.npmjs.org/left-pad/-/left-pad-1.3.0.tgz", integrity: "sha512-lp2" }
        }
      }
    },
    "is-array": {
      name: "is-array",
      "dist-tags": { latest: "1.0.1" },
      versions: {
        "1.0.0": {
          name: "is-array",
          version: "1.0.0",
          dependencies: { "left-pad": "^1.2.0" },
          dist: { tarball: "https://registry.npmjs.org/is-array/-/is-array-1.0.0.tgz", integrity: "sha512-ia1" }
        },
        "1.0.1": {
          name: "is-array",
          version: "1.0.1",
          dependencies: { "left-pad": "^1.2.0" },
          dist: { tarball: "https://registry.npmjs.org/is-array/-/is-array-1.0.1.tgz", integrity: "sha512-ia2" }
        }
      }
    }
  };

  async function fakeFetch(name) {
    if (!registry[name]) throw new Error("Package not in test registry: " + name);
    return registry[name];
  }

  const resolved = await resolveDependencies(
    {
      name: "demo-app",
      version: "1.0.0",
      dependencies: { "is-array": "^1.0.0" }
    },
    { fetchPackument: fakeFetch }
  );

  truth(resolved.packages.length >= 2, "resolver found packages");
  const flat = flattenResolved(resolved);
  equal(flat.get("is-array"), "1.0.1", "resolver selected latest is-array");
  equal(flat.get("left-pad"), "1.3.0", "resolver selected transitive left-pad");

  const preferred = new Map([["is-array", "1.0.0"], ["left-pad", "1.2.0"]]);
  const resolvedPref = await resolveDependencies(
    {
      name: "demo-app",
      version: "1.0.0",
      dependencies: { "is-array": "^1.0.0" }
    },
    { fetchPackument: fakeFetch, preferred }
  );
  const flatPref = flattenResolved(resolvedPref);
  equal(flatPref.get("is-array"), "1.0.0", "preferred version honored");
  equal(flatPref.get("left-pad"), "1.2.0", "preferred transitive version honored");

  // ========== lockfile ==========
  const lock = buildLockfile(
    { name: "demo-app", version: "1.0.0", dependencies: { "is-array": "^1.0.0" } },
    resolved
  );
  equal(lock.lockfileVersion, 3, "lockfile version 3");
  truth(lock.packages["node_modules/is-array"], "lockfile has is-array entry");
  equal(lock.packages["node_modules/is-array"].version, "1.0.1", "lockfile version matches");

  const parsed = parseLockfile(stringifyLockfile(lock));
  equal(parsed.name, "demo-app", "round-trip lockfile name");

  const prefs = preferredVersionsFromLockfile(lock);
  equal(prefs.get("is-array"), "1.0.1", "preferredVersionsFromLockfile");

  const v1 = {
    lockfileVersion: 1,
    dependencies: {
      "is-array": {
        version: "1.0.0",
        dependencies: {
          "left-pad": { version: "1.2.0" }
        }
      }
    }
  };
  const prefsV1 = preferredVersionsFromLockfile(v1);
  equal(prefsV1.get("is-array"), "1.0.0", "v1 lockfile is-array");
  equal(prefsV1.get("left-pad"), "1.2.0", "v1 lockfile left-pad");

  // ========== host interface (mock) ==========
  const mockHost = {
    async httpGet() { return { status: 200, url: "", headers: {}, body: "{}" }; },
    async readText() { return ""; },
    async writeText() {},
    async readBytes() { return new Uint8Array(); },
    async writeBytes() {},
    async mkdirp() {},
    async exists() { return false; },
    async removeTree() {},
    async rename() {},
    pathJoin(...p) { return p.join("/"); },
    cwd() { return "/tmp"; }
  };
  truth(assertHost(mockHost) === mockHost, "assertHost accepts complete host");
  let threw = false;
  try { assertHost({ httpGet() {} }); } catch { threw = true; }
  truth(threw, "assertHost rejects incomplete host");

  const calls = [];
  const recordingHost = {
    ...mockHost,
    async httpGet(url) {
      calls.push(url);
      return {
        status: 200,
        url,
        headers: { "content-type": "application/json" },
        body: JSON.stringify(registry["left-pad"])
      };
    }
  };
  // A response with no status must be an error, not a success with an
  // empty body (which reached JSON.parse as "Unexpected end of JSON input").
  for (const st of [undefined, 0, 199, 300, 404, "200"]) {
    const noStatusHost = { ...mockHost, async httpGet(url) { return { status: st, url, headers: {}, body: "" }; } };
    let msg = "";
    try { await makeFetchPackument(noStatusHost)("left-pad"); } catch (e) { msg = String(e.message); }
    truth(msg.indexOf("HTTP " + String(st)) === 0, "fetch rejects status " + JSON.stringify(st === undefined ? "undefined" : st));
  }
  const fp = makeFetchPackument(recordingHost);
  const doc = await fp("left-pad");
  equal(doc.name, "left-pad", "makeFetchPackument returns packument");
  truth(calls[0].includes("registry.npmjs.org/left-pad"), "makeFetchPackument hits registry URL");

  // ========== integrity + path safety ==========
  const { parseIntegrity, toHex, fromHex, toBase64, fromBase64 } = await import("../src/integrity.js");
  const { safeTarPath, parseTar } = await import("../src/tar-core.js");

  equal(toHex(fromHex("aabbccdd")), "aabbccdd", "hex roundtrip");
  equal(toHex(fromBase64(toBase64(new Uint8Array([0, 1, 2, 3])))), "00010203", "base64 roundtrip");

  const sri = parseIntegrity("sha512-abc+/DEF==");
  truth(sri && sri.algo === "sha512", "parse SRI algo");
  const legacy = parseIntegrity("0123456789abcdef0123456789abcdef01234567");
  truth(legacy && legacy.algo === "sha1" && legacy.digest.length === 20, "parse legacy shasum");
  truth(!parseIntegrity(""), "reject empty integrity");

  equal(safeTarPath("package/index.js"), "package/index.js", "safe tar path");
  equal(safeTarPath("../etc/passwd"), null, "reject tar traversal");
  equal(safeTarPath("/etc/passwd"), null, "reject absolute tar path");
  equal(safeTarPath("foo/../../etc"), null, "reject nested traversal");

  // ========== UTF-8 (QuickJS has no TextEncoder/TextDecoder) ==========
  const { encodeUtf8Pure, decodeUtf8Pure, encodeUtf8, decodeUtf8 } = await import("../src/utf8.js");
  const sample = "a\u00e9\u20ac\ud83d\ude00z"; // 1, 2, 3 and 4 byte forms
  equal(toHex(encodeUtf8Pure(sample)), "61c3a9e282acf09f9880" + "7a", "utf8 encode all widths");
  equal(decodeUtf8Pure(encodeUtf8Pure(sample)), sample, "utf8 roundtrip");
  equal(decodeUtf8(encodeUtf8(sample)), sample, "utf8 roundtrip (engine default)");
  equal(decodeUtf8Pure(new Uint8Array([0x61, 0xc3])), "a\ufffd", "utf8 truncated sequence -> U+FFFD");
  equal(decodeUtf8Pure(new Uint8Array([0xc0, 0x80])), "\ufffd\ufffd", "utf8 overlong rejected");
  equal(decodeUtf8Pure(new Uint8Array([0xed, 0xa0, 0x80])), "\ufffd\ufffd\ufffd", "utf8 encoded surrogate rejected");

  // ========== tar parsing (pure; gunzip is the host's job) ==========
  function tarHeader(name, size, type, prefix) {
    const h = new Uint8Array(512);
    const put = (str, at) => { const b = encodeUtf8Pure(str); h.set(b, at); };
    put(name, 0);
    put("0000644", 100);
    put(size.toString(8).padStart(11, "0"), 124);
    h[156] = type.charCodeAt(0);
    put("ustar", 257);
    h[263] = 0x30; h[264] = 0x30; // version "00"
    if (prefix) put(prefix, 345);
    for (let i = 148; i < 156; i++) h[i] = 0x20;
    let sum = 0;
    for (let i = 0; i < 512; i++) sum += h[i];
    put(sum.toString(8).padStart(6, "0"), 148);
    h[154] = 0;
    return h;
  }
  function tarArchive(members) {
    const blocks = [];
    for (const m of members) {
      const data = m.data ? encodeUtf8Pure(m.data) : new Uint8Array(0);
      blocks.push(tarHeader(m.name, data.length, m.type || "0", m.prefix));
      const padded = new Uint8Array(Math.ceil(data.length / 512) * 512);
      padded.set(data);
      blocks.push(padded);
    }
    blocks.push(new Uint8Array(1024));
    let n = 0;
    for (const b of blocks) n += b.length;
    const out = new Uint8Array(n);
    let at = 0;
    for (const b of blocks) { out.set(b, at); at += b.length; }
    return out;
  }
  const bigText = "x".repeat(600); // crosses a 512-byte block boundary
  const archive = tarArchive([
    { name: "package/", type: "5" },
    { name: "package/package.json", data: "{\"name\":\"t\"}" },
    { name: "package/lib/big.txt", data: bigText },
    { name: "package/../evil.js", data: "nope" },
    { name: "package/link", type: "2" },
    { name: "deep.js", prefix: "package/a/b", data: "deep" },
    { name: "package/caf\u00e9.txt", data: "\u20ac" }
  ]);
  const ents = parseTar(archive);
  const byPath = new Map(ents.map((e) => [e.path, e]));
  equal(ents.length, 4, "tar: unsafe, symlink and package/ dir dropped");
  equal(decodeUtf8Pure(byPath.get("package.json").data), "{\"name\":\"t\"}", "tar: file content");
  equal(byPath.get("lib/big.txt").data.length, 600, "tar: multi-block file length");
  equal(decodeUtf8Pure(byPath.get("a/b/deep.js").data), "deep", "tar: ustar prefix joined and stripped");
  truth(byPath.has("caf\u00e9.txt"), "tar: UTF-8 file name");
  falsy(byPath.has("evil.js") || byPath.has("../evil.js"), "tar: traversal entry dropped");
  const unstripped = parseTar(archive, { stripPackagePrefix: false });
  truth(unstripped.some((e) => e.path === "package/package.json"), "tar: prefix kept when asked");
  let truncated = false;
  // blocks: dir hdr 0, package.json hdr 512 + data 1024, big.txt hdr 1536,
  // big.txt data from 2048 -- cut inside that data
  try { parseTar(archive.subarray(0, 2048 + 100)); } catch (_) { truncated = true; }
  truth(truncated, "tar: truncated entry throws");

  // ========== hashes (pure JS; QuickJS has no crypto module) ==========
  const { hashBytes } = await import("../src/sha.js");
  const abc = encodeUtf8Pure("abc");
  const two = encodeUtf8Pure("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
  equal(toHex(hashBytes("sha1", abc)), "a9993e364706816aba3e25717850c26c9cd0d89d", "sha1 abc");
  equal(toHex(hashBytes("sha1", new Uint8Array(0))), "da39a3ee5e6b4b0d3255bfef95601890afd80709", "sha1 empty");
  equal(toHex(hashBytes("sha256", abc)), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256 abc");
  equal(toHex(hashBytes("sha256", two)), "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "sha256 two blocks");
  equal(toHex(hashBytes("sha384", abc)), "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7", "sha384 abc");
  equal(toHex(hashBytes("sha512", abc)), "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f", "sha512 abc");
  equal(toHex(hashBytes("sha512", new Uint8Array(0))), "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e", "sha512 empty");
  // 112 bytes: the padding needs a second 128-byte block exactly here
  equal(toHex(hashBytes("sha512", new Uint8Array(112).fill(0x61))).slice(0, 16), "c01d080efd492776", "sha512 112 bytes");
  let badAlgo = false;
  try { hashBytes("md5", abc); } catch (_) { badAlgo = true; }
  truth(badAlgo, "unsupported hash algorithm throws");

  // ========== gunzip (pure JS; QuickJS has no zlib) ==========
  const { gunzip } = await import("../src/inflate.js");
  const { GZIP_CASES } = await import("./gzip-fixtures.js");
  for (const [label, b64, len, sum] of GZIP_CASES) {
    let got = null;
    try { got = gunzip(fromBase64(b64)); } catch (e) { failures.push("gunzip " + label + ": " + e.message); assertions++; continue; }
    equal(got.length, len, "gunzip " + label + " length");
    equal(toHex(hashBytes("sha256", got)), sum, "gunzip " + label + " content");
  }
  const goodGz = fromBase64(GZIP_CASES[0][1]);
  const flipped = goodGz.slice(); flipped[flipped.length - 6] ^= 1;   // inside the CRC
  let crcCaught = false;
  try { gunzip(flipped); } catch (_) { crcCaught = true; }
  truth(crcCaught, "gunzip: CRC mismatch throws");
  let cutCaught = false;
  try { gunzip(goodGz.subarray(0, goodGz.length - 20)); } catch (_) { cutCaught = true; }
  truth(cutCaught, "gunzip: truncated stream throws");
  let notGz = false;
  try { gunzip(abc); } catch (_) { notGz = true; }
  truth(notGz, "gunzip: non-gzip input throws");

  // integrity end to end, with a hash-only host
  const { verifyIntegrity } = await import("../src/integrity.js");
  const hashHost = { hash: async (a, d) => hashBytes(a, d) };
  const sri512 = "sha512-" + toBase64(hashBytes("sha512", goodGz));
  truth(await verifyIntegrity(hashHost, goodGz, sri512), "verifyIntegrity sha512 accepts");
  falsy(await verifyIntegrity(hashHost, flipped, sri512), "verifyIntegrity sha512 rejects changed bytes");
  truth(await verifyIntegrity(hashHost, goodGz, toHex(hashBytes("sha1", goodGz))), "verifyIntegrity legacy shasum");

  // ========== placement (nested on version conflict) ==========
  const { planPlacement, nameToSegments, joinRel } = await import("../src/placement.js");
  equal(joinRel(...nameToSegments("left-pad")), "node_modules/left-pad", "nameToSegments unscoped");
  equal(joinRel(...nameToSegments("@scope/pkg")), "node_modules/@scope/pkg", "nameToSegments scoped");

  // Synthetic resolve result: root -> A@1, B@1; A needs shared@1; B needs shared@2
  const placementResult = {
    rootId: "app@1.0.0",
    packages: [
      { id: "parent-a@1.0.0", name: "parent-a", version: "1.0.0", range: "1.0.0", section: "dependencies", tarball: null, integrity: null, shasum: null, dependencies: { shared: "1.0.0" } },
      { id: "parent-b@1.0.0", name: "parent-b", version: "1.0.0", range: "1.0.0", section: "dependencies", tarball: null, integrity: null, shasum: null, dependencies: { shared: "2.0.0" } },
      { id: "shared@1.0.0", name: "shared", version: "1.0.0", range: "1.0.0", section: "dependencies", tarball: null, integrity: null, shasum: null, dependencies: {} },
      { id: "shared@2.0.0", name: "shared", version: "2.0.0", range: "2.0.0", section: "dependencies", tarball: null, integrity: null, shasum: null, dependencies: {} }
    ],
    byId: new Map(),
    edges: new Map([
      ["app@1.0.0", ["parent-a@1.0.0", "parent-b@1.0.0"]],
      ["parent-a@1.0.0", ["shared@1.0.0"]],
      ["parent-b@1.0.0", ["shared@2.0.0"]]
    ])
  };
  const places = planPlacement(placementResult);
  const paths = places.map((p) => p.relPath).sort();
  truth(paths.includes("node_modules/parent-a"), "place parent-a at root");
  truth(paths.includes("node_modules/parent-b"), "place parent-b at root");
  truth(paths.includes("node_modules/shared"), "hoist one shared version");
  const nestedShared = places.filter((p) => p.name === "shared" && p.nested);
  truth(nestedShared.length >= 1, "nest conflicting shared version");
  truth(nestedShared.some((p) => p.relPath.includes("node_modules/shared")), "nested path contains node_modules/shared");

  // ========== lockfile fixtures ==========
  // Read through whichever file API the engine has: QuickJS's "std"
  // module, else Node's fs. No URL class on QuickJS, so the fixture
  // directory is worked out from import.meta.url by string handling.
  async function readTextFile(file) {
    try {
      const std = await import("std");
      const text = std.loadFile(file);
      if (typeof text === "string") return text;
    } catch (_) {}
    try {
      const fs = await import("node:fs");
      return fs.readFileSync(file, "utf8");
    } catch (_) {}
    return null;
  }
  function fixtureDir() {
    let u = String(import.meta.url || "");
    if (u.startsWith("file://")) u = decodeURIComponent(u.slice(7));
    const slash = u.lastIndexOf("/");
    return (slash >= 0 ? u.slice(0, slash + 1) : "") + "fixtures/";
  }
  async function loadFixture(name) {
    for (const c of ["tests/fixtures/" + name, fixtureDir() + name]) {
      const text = await readTextFile(c);
      if (text !== null) return parseLockfile(text);
    }
    throw new Error("fixture not found: " + name);
  }

  const fixV1 = await loadFixture("lockfile-v1.json");
  equal(fixV1.lockfileVersion, 1, "fixture v1 version");
  const prefV1 = preferredVersionsFromLockfile(fixV1);
  equal(prefV1.get("is-array"), "1.0.1", "fixture v1 is-array");
  equal(prefV1.get("left-pad"), "1.2.0", "fixture v1 nested left-pad");
  equal(prefV1.get("ms"), "2.1.3", "fixture v1 ms");

  const fixV2 = await loadFixture("lockfile-v2.json");
  equal(fixV2.lockfileVersion, 2, "fixture v2 version");
  const prefV2 = preferredVersionsFromLockfile(fixV2);
  equal(prefV2.get("left-pad"), "1.3.0", "fixture v2 left-pad from packages");
  equal(prefV2.get("ms"), "2.1.3", "fixture v2 ms");

  const fixV3 = await loadFixture("lockfile-v3-nested.json");
  equal(fixV3.lockfileVersion, 3, "fixture v3 version");
  const prefV3 = preferredVersionsFromLockfile(fixV3);
  truth(prefV3.has("shared"), "fixture v3 has shared");
  truth(prefV3.has("parent-a"), "fixture v3 has parent-a");
  truth(fixV3.packages["node_modules/parent-b/node_modules/shared"].version === "2.0.0", "fixture v3 nested shared@2");

  // ========== install <pkg>: spec parsing and package.json edits ==========
  const { parsePackageSpec, chooseVersion, addToManifest } = await import("../src/add.js");
  const ps = (x) => { const r = parsePackageSpec(x); return r.name + " " + r.range; };
  equal(ps("lodash"), "lodash latest", "spec: bare name means latest");
  equal(ps("lodash@4"), "lodash 4", "spec: name@range");
  equal(ps("@scope/pkg"), "@scope/pkg latest", "spec: scoped, no range");
  equal(ps("@scope/pkg@^1.2.0"), "@scope/pkg ^1.2.0", "spec: scoped with range");
  let badSpec = false;
  try { parsePackageSpec("../evil"); } catch (_) { badSpec = true; }
  truth(badSpec, "spec: invalid name rejected");
  const pk = { "dist-tags": { latest: "2.0.0", next: "3.0.0-rc.1" },
    versions: { "1.0.0": {}, "1.5.0": {}, "2.0.0": {}, "3.0.0-rc.1": {} } };
  const cv = (r) => { const x = chooseVersion(pk, r); return x.version + " " + x.saved; };
  equal(cv("latest"), "2.0.0 ^2.0.0", "choose: latest records ^version");
  equal(cv("next"), "3.0.0-rc.1 ^3.0.0-rc.1", "choose: any dist-tag");
  equal(cv("1.0.0"), "1.0.0 ^1.0.0", "choose: exact version records ^version");
  equal(cv("^1.0.0"), "1.5.0 ^1.0.0", "choose: a range is recorded as typed");
  const m2 = addToManifest({ name: "x", dependencies: { zed: "1", alpha: "2" }, devDependencies: { mid: "3" } },
    [{ name: "mid", saved: "^4.0.0" }, { name: "beta", saved: "^1.0.0" }], "dependencies");
  equal(Object.keys(m2.dependencies).join(","), "alpha,beta,mid,zed", "add: dependencies sorted");
  equal(m2.dependencies.mid, "^4.0.0", "add: moved from devDependencies");
  equal(Object.keys(m2.devDependencies).length, 0, "add: removed from the other section");
  equal(m2.name, "x", "add: other fields kept");
  const { parseArgs: pa2 } = await import("../src/args.js");
  truth(pa2(["install", "-D", "x"]).flags.saveDev, "args: -D");
  let globalRefused = false;
  try { pa2(["install", "-g", "x"]); } catch (_) { globalRefused = true; }
  truth(globalRefused, "args: -g refused");

  // ========== Node layer: the pure parts (node/) ==========
  const npath = await import("../node/lib/path.js");
  equal(npath.join("/a/b", "../c", "./d"), "/a/c/d", "node path.join");
  equal(npath.dirname("a//b/"), "a/", "node path.dirname keeps repeated slashes, as Node does");
  equal(npath.relative("/a/b/c", "/a/d"), "../../d", "node path.relative");
  equal(npath.extname(".bashrc"), "", "node path.extname dotfile");
  equal(npath.basename("/x/y.txt", ".txt"), "y", "node path.basename ext");
  equal(npath.normalize("a/b/../../.."), "..", "node path.normalize above root");

  const { resolveModule, resolveExports, splitSpecifier } = await import("../node/resolve.js");
  const tree = {
    "/p/app.js": "", "/p/lib/x.js": "", "/p/lib/y/index.json": "{}",
    "/p/node_modules/m/package.json": '{"main":"main.js"}', "/p/node_modules/m/main.js": "",
    "/p/node_modules/e/package.json": '{"exports":{".":{"require":"./c.js","import":"./m.mjs"},"./s/*":"./s-*.js"}}',
    "/p/node_modules/e/c.js": "", "/p/node_modules/e/s-k.js": "",
    "/node_modules/top/index.js": ""
  };
  const dirs = new Set();
  for (const f of Object.keys(tree)) { let d = f; while ((d = d.slice(0, d.lastIndexOf("/"))) !== "") dirs.add(d); }
  const memfs = { isFile: (x) => x in tree, isDir: (x) => dirs.has(x), readText: (x) => (x in tree ? tree[x] : null) };
  equal(resolveModule(memfs, "./lib/x", "/p"), "/p/lib/x.js", "resolve relative + .js");
  equal(resolveModule(memfs, "./lib/y", "/p"), "/p/lib/y/index.json", "resolve directory index.json");
  equal(resolveModule(memfs, "m", "/p/lib"), "/p/node_modules/m/main.js", "resolve walks up to node_modules, uses main");
  equal(resolveModule(memfs, "e", "/p"), "/p/node_modules/e/c.js", "resolve exports: require condition");
  equal(resolveModule(memfs, "e/s/k", "/p"), "/p/node_modules/e/s-k.js", "resolve exports: pattern");
  equal(resolveModule(memfs, "top", "/p/lib"), "/node_modules/top/index.js", "resolve reaches /node_modules");
  let nf = "";
  try { resolveModule(memfs, "e/c.js", "/p"); } catch (err) { nf = err.code; }
  equal(nf, "ERR_PACKAGE_PATH_NOT_EXPORTED", "resolve exports blocks unlisted subpath");
  nf = "";
  try { resolveModule(memfs, "nope", "/p"); } catch (err) { nf = err.code; }
  equal(nf, "MODULE_NOT_FOUND", "resolve missing package");
  equal(resolveExports("./only.js", "."), "./only.js", "exports string means '.'");
  equal(resolveExports({ require: "./r.js", default: "./d.js" }, "."), "./r.js", "exports condition object means '.'");
  equal(splitSpecifier("@s/p/a/b").name + " " + splitSpecifier("@s/p/a/b").subpath, "@s/p ./a/b", "split scoped specifier");

  const nutil = await import("../node/lib/util.js");
  equal(nutil.format("%s:%d:%i:%j %%", "s", "4.5", "7.9", { a: 1 }), "s:4.5:7:{\"a\":1} %", "node util.format");
  equal(nutil.format("a", 1, { b: 2 }), "a 1 { b: 2 }", "node util.format extra args");
  equal(nutil.inspect({ a: [1, "x"], b: null }), "{ a: [ 1, 'x' ], b: null }", "node util.inspect");
  truth(nutil.isDeepStrictEqual({ a: [1, { b: 2 }] }, { a: [1, { b: 2 }] }), "node util.isDeepStrictEqual equal");
  falsy(nutil.isDeepStrictEqual({ a: 1 }, { a: "1" }), "node util.isDeepStrictEqual strict");

  const { Buffer: NB } = await import("../node/lib/buffer.js");
  equal(NB.from("h\u00e9llo").toString("base64"), "aMOpbGxv", "node Buffer base64");
  equal(NB.from("aMOpbGxv", "base64").toString(), "h\u00e9llo", "node Buffer from base64");
  equal(NB.from("ff00", "hex").toString("hex"), "ff00", "node Buffer hex");
  equal(NB.from("abc").toString("base64url"), "YWJj", "node Buffer base64url");
  equal(NB.concat([NB.from("ab"), NB.from("cd")]).toString(), "abcd", "node Buffer.concat");
  equal(NB.from("hello").subarray(1, 3).toString(), "el", "node Buffer subarray stays a Buffer");
  truth(NB.isBuffer(NB.from("x").slice(0)), "node Buffer slice is a Buffer");
  equal(NB.byteLength("\u20ac"), 3, "node Buffer.byteLength utf8");

  const NEE = (await import("../node/lib/events.js")).default;
  const em = new NEE();
  let seen = [];
  em.on("x", (v) => seen.push("on" + v));
  em.once("x", (v) => seen.push("once" + v));
  em.emit("x", 1); em.emit("x", 2);
  equal(seen.join(","), "on1,once1,on2", "node EventEmitter on/once");
  let unhandled = false;
  try { em.emit("error", new Error("e")); } catch (_) { unhandled = true; }
  truth(unhandled, "node EventEmitter unhandled error throws");

  const nassert = (await import("../node/lib/assert.js")).default;
  let ae = null;
  try { nassert.deepStrictEqual({ a: 1 }, { a: 2 }); } catch (err) { ae = err; }
  truth(ae && ae.code === "ERR_ASSERTION", "node assert.deepStrictEqual fails with ERR_ASSERTION");
  let thrOk = true;
  try { nassert.throws(() => { throw new TypeError("t"); }, TypeError); } catch (_) { thrOk = false; }
  truth(thrOk, "node assert.throws with a class");

  const { StringDecoder } = await import("../node/lib/string_decoder.js");
  const sd = new StringDecoder("utf8");
  const euro = NB.from("\u20ac");
  equal(sd.write(euro.subarray(0, 2)) + "|" + sd.write(euro.subarray(2)), "|\u20ac", "node StringDecoder holds a split character");

  // ========== CLI arg parsing ==========
  const { parseArgs } = await import("../src/args.js");
  const cliInstall = parseArgs(["install", "--dev", "--dir", "/tmp/proj"]);
  equal(cliInstall.command, "install", "cli command");
  truth(cliInstall.flags.dev, "cli --dev");
  equal(cliInstall.flags.dir, "/tmp/proj", "cli --dir");
  const cliInfo = parseArgs(["info", "left-pad", "^1.2.0"]);
  equal(cliInfo.command, "info", "cli info");
  equal(cliInfo.args[0], "left-pad", "cli info pkg");
  equal(cliInfo.args[1], "^1.2.0", "cli info range");

  // ========== qpm run: planning (run-script.js) ==========
  const { shellQuote, planRun, binDirs, listScripts } = await import("../src/run-script.js");
  equal(shellQuote("plain-1.0"), "plain-1.0", "shellQuote leaves a safe word bare");
  equal(shellQuote("a b"), "'a b'", "shellQuote quotes a space");
  equal(shellQuote("it's"), "'it'\\''s'", "shellQuote closes, escapes and reopens a quote");
  equal(shellQuote(""), "''", "shellQuote keeps an empty argument");
  equal(shellQuote("$HOME"), "'$HOME'", "shellQuote stops expansion");
  equal(binDirs("/a/b").join(" "), "/a/b/node_modules/.bin /a/node_modules/.bin /node_modules/.bin",
    "binDirs walks up, nearest first");
  equal(binDirs("/a/node_modules/x").join(" "),
    "/a/node_modules/x/node_modules/.bin /a/node_modules/.bin /node_modules/.bin",
    "binDirs never makes node_modules/node_modules/.bin");
  const runManifest = {
    name: "demo", version: "1.0.0",
    scripts: { prebuild: "echo pre", build: "make", postbuild: "echo post", test: "t" }
  };
  const runCtx = { rootDir: "/p", initCwd: "/p/sub", extraPath: ["/qpm/shim"] };
  const rp = planRun(runManifest, "build", ["a b"], runCtx);
  equal(rp.steps.map((x) => x.event).join(","), "prebuild,build,postbuild", "run order is pre, main, post");
  equal(rp.steps[1].command, "make 'a b'", "run appends quoted args to the main script");
  equal(rp.steps[0].command, "echo pre", "run does not append args to pre");
  equal(rp.steps[2].command, "echo post", "run does not append args to post");
  equal(rp.steps[1].env.npm_lifecycle_event, "build", "run sets npm_lifecycle_event");
  equal(rp.steps[0].env.npm_lifecycle_event, "prebuild", "pre step's own event name");
  equal(rp.steps[1].env.npm_lifecycle_script, "make", "npm_lifecycle_script is the script, not the args");
  equal(rp.steps[1].env.npm_package_name + "@" + rp.steps[1].env.npm_package_version, "demo@1.0.0",
    "run sets npm_package_name and _version");
  equal(rp.steps[1].env.npm_package_json, "/p/package.json", "run sets npm_package_json");
  equal(rp.steps[1].env.INIT_CWD, "/p/sub", "run sets INIT_CWD to where it was typed");
  equal(rp.steps[1].env.npm_command, "run-script", "npm_command for run");
  equal(planRun(runManifest, "test", [], runCtx).steps[0].env.npm_command, "test", "npm_command for test");
  equal(rp.pathPrepend.join(" "), "/p/node_modules/.bin /node_modules/.bin /qpm/shim",
    "PATH gets every .bin, then the node shim");
  truth(planRun(runManifest, "nope", [], runCtx).missing, "a missing script is reported missing");
  truth(planRun(runManifest, "start", [], runCtx).missing, "start with no script and no server.js is missing");
  equal(planRun(runManifest, "start", [], Object.assign({ hasServerJs: true }, runCtx)).steps[0].command,
    "node server.js", "start defaults to node server.js when it exists");
  equal(planRun(runManifest, "test", [], runCtx).steps.length, 1, "no pre/post means one step");
  equal(listScripts(runManifest).join("|"),
    "Lifecycle scripts included in demo:|  test|    t|\navailable via `npm run-script`:|  prebuild|    echo pre|  build|    make|  postbuild|    echo post",
    "listScripts groups lifecycle scripts first");
  equal(listScripts({}).length, 0, "no scripts lists nothing");
  const cliRun = parseArgs(["run", "build", "x", "--if-present", "-s", "--", "--watch", "-v"]);
  equal(cliRun.command + " " + cliRun.args.join(","), "run build,x", "cli run name and positional args");
  equal(cliRun.flags.rest.join(","), "--watch,-v", "cli -- passes options through untouched");
  truth(cliRun.flags.ifPresent && cliRun.flags.silent, "cli --if-present and -s");

  // ========== qpm run: through runCli with a recording host ==========
  const { runCli } = await import("../src/cli.js");
  function runHost(files, statuses) {
    const calls = [];
    return {
      calls,
      host: {
        httpGet: async () => { throw new Error("no network in tests"); },
        readText: async (p) => { if (!(p in files)) throw new Error("ENOENT " + p); return files[p]; },
        writeText: async () => {}, readBytes: async () => new Uint8Array(0), writeBytes: async () => {},
        mkdirp: async () => {}, exists: async (p) => p in files, removeTree: async () => {},
        rename: async () => {}, pathJoin: (...a) => a.join("/").replace(/\/+/g, "/"),
        cwd: () => "/proj/src",
        nodeShimDir: "/qpm/shim",
        runShell: async (cmd, o) => { calls.push([cmd, o.cwd, o.env.npm_lifecycle_event]); return statuses.shift() || 0; }
      }
    };
  }
  const runFiles = { "/proj/package.json": JSON.stringify(runManifest) };
  const quiet = () => {};
  let rh = runHost(runFiles, [0, 0, 0]);
  equal(await runCli({ argv: ["run", "build", "--", "-x"], host: rh.host, log: quiet, err: quiet }), 0, "runCli run exits 0");
  equal(rh.calls.map((c) => c[0]).join(";"), "echo pre;make -x;echo post", "runCli runs pre, main + args, post");
  equal(rh.calls[0][1], "/proj", "runCli finds the package root above the cwd");
  rh = runHost(runFiles, [0, 3, 0]);
  equal(await runCli({ argv: ["run", "build"], host: rh.host, log: quiet, err: quiet }), 3, "runCli returns the failing status");
  equal(rh.calls.length, 2, "runCli stops at the first failure: post does not run");
  rh = runHost(runFiles, []);
  equal(await runCli({ argv: ["run", "nope"], host: rh.host, log: quiet, err: quiet }), 1, "a missing script is status 1");
  equal(await runCli({ argv: ["run", "nope", "--if-present"], host: rh.host, log: quiet, err: quiet }), 0,
    "--if-present makes a missing script status 0");
  equal(await runCli({ argv: ["test"], host: rh.host, log: quiet, err: quiet }), 0, "qpm test is run test");
  equal(rh.calls.map((c) => c[2]).join(","), "test", "qpm test ran the test script");
  rh = runHost({}, []);
  equal(await runCli({ argv: ["run", "x"], host: rh.host, log: quiet, err: quiet }), 1, "run with no package.json fails");

  // ========== node_modules/.bin (bin-links.js) ==========
  const { declaredBins, planBins, interpreterFor, wrapperText } = await import("../src/bin-links.js");
  equal(JSON.stringify(declaredBins({ name: "@s/tool", bin: "./cli.js" })), '[["tool","cli.js"]]',
    "a string bin is named after the package, scope dropped");
  equal(JSON.stringify(declaredBins({ name: "x", bin: { a: "bin/a.js", b: "./b" } })), '[["a","bin/a.js"],["b","b"]]',
    "an object bin maps names to files");
  equal(declaredBins({ name: "x", bin: { "../evil": "a.js", ok: "../../etc/passwd", abs: "/bin/sh", "a/b": "c" } }).length, 0,
    "bin names that climb or targets that escape are dropped");
  equal(declaredBins({ name: "x" }).length, 0, "no bin field, no bins");
  const binPlan = planBins([
    { dir: "direct", manifest: { name: "direct", bin: { tool: "d.js" } } },
    { dir: "transitive", manifest: { name: "transitive", bin: { tool: "t.js", other: "o.js" } } }
  ], new Set(["direct"]));
  equal(binPlan.get("tool"), "direct/d.js", "a direct dependency wins a bin name");
  equal(binPlan.get("other"), "transitive/o.js", "a transitive dependency's other bins still link");
  equal(interpreterFor("#!/usr/bin/env node"), "node", "env node is node");
  equal(interpreterFor("#!/usr/local/bin/node --harmony"), "node", "an absolute node is node");
  equal(interpreterFor("'use strict'"), "node", "no #! means node");
  equal(interpreterFor("#!/bin/sh"), "sh", "#!/bin/sh is sh");
  equal(interpreterFor("#!/usr/bin/env bash"), "sh", "env bash runs under sh here");
  equal(interpreterFor("#!/usr/bin/env python3"), "python3", "other interpreters by name");
  equal(wrapperText("t", "p/bin/t.js", "node").split("\n")[2], 'exec node "${0%/*}/../p/bin/t.js" "$@"',
    "the wrapper execs the interpreter on a path relative to .bin");
  equal(wrapperText("t", 'p/a"$b.js', "node").split("\n")[2], 'exec node "${0%/*}/../p/a\\"\\$b.js" "$@"',
    "the wrapper escapes \" and $ inside its double quotes");

} catch (error) {
  console.log("FAIL after " + assertions + " assertions");
  if (failures.length) {
    for (const f of failures) console.log("  - " + f);
  }
  throw error;
}

if (failures.length) {
  console.log("FAIL: " + failures.length + " of " + assertions + " assertions failed");
  for (const f of failures) console.log("  - " + f);
  throw new Error(failures.length + " assertion(s) failed");
}

console.log("All tests passed (" + assertions + " assertions).");
