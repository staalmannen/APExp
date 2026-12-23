// `qpm install <pkg>...`: parse what was typed, pick the version, and
// record it in package.json the way npm does.  Pure -- the registry is
// reached through the fetchPackument the caller passes.

import { validatePackageName } from "./manifest.js";
import { selectVersion } from "./registry.js";

const EXACT = /^v?\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?(\+[0-9A-Za-z.-]+)?$/;

/**
 * "lodash", "lodash@4", "@scope/pkg@^1.2.0" -> { name, range }.
 * A missing range is "latest", as npm's is.
 */
export function parsePackageSpec(spec) {
  const s = String(spec).trim();
  const at = s.indexOf("@", s.startsWith("@") ? 1 : 0);
  const name = at < 0 ? s : s.slice(0, at);
  const range = at < 0 ? "latest" : (s.slice(at + 1) || "latest");
  if (!validatePackageName(name)) throw new Error("Invalid package name: " + JSON.stringify(name));
  return { name, range };
}

/**
 * The version a spec installs, and the range package.json records.
 * A dist-tag or an exact version is recorded as ^version (npm's
 * default); a range is recorded as typed.
 */
export function chooseVersion(packument, range) {
  const tags = packument["dist-tags"] || {};
  let version;
  if (Object.prototype.hasOwnProperty.call(tags, range) && packument.versions[tags[range]]) {
    version = tags[range];
  } else {
    version = selectVersion(packument, range);
  }
  const isTag = Object.prototype.hasOwnProperty.call(tags, range);
  const saved = isTag || EXACT.test(range) ? "^" + version : range;
  return { version, saved };
}

/**
 * Return a copy of the manifest with each { name, saved } in `section`,
 * removed from the other dependency section, and the section's keys
 * sorted (npm keeps them sorted).
 */
export function addToManifest(manifest, adds, section) {
  const out = Object.assign({}, manifest);
  const other = section === "devDependencies" ? "dependencies" : "devDependencies";
  const deps = Object.assign({}, out[section] || {});
  for (const a of adds) {
    deps[a.name] = a.saved;
    if (out[other] && Object.prototype.hasOwnProperty.call(out[other], a.name)) {
      out[other] = Object.assign({}, out[other]);
      delete out[other][a.name];
    }
  }
  const sorted = {};
  for (const k of Object.keys(deps).sort()) sorted[k] = deps[k];
  out[section] = sorted;
  return out;
}
