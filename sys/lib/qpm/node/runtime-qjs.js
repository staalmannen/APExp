// The Node layer's engine half, on QuickJS's std and os modules:
// require(), process, console, timers, and the built-ins that touch the
// machine (fs, os, tty, child_process, crypto).  The pure built-ins are
// in lib/; module resolution is in resolve.js.
//
// Everything here is synchronous underneath -- std/os have no async file
// I/O -- so the callback and promise forms of fs just defer the sync
// call.  The one source of real asynchrony is timers, which is what lets
// the runtime know when a program has finished (see finishWhenIdle).

import * as std from "std";
import * as os from "os";
import pathMod, * as path from "./lib/path.js";
import utilMod, * as util from "./lib/util.js";
import EventEmitter from "./lib/events.js";
import bufferMod, { Buffer } from "./lib/buffer.js";
import assertMod from "./lib/assert.js";
import stringDecoderMod from "./lib/string_decoder.js";
import { resolveModule } from "./resolve.js";
import { hashBytes } from "../src/sha.js";
import { gunzip, inflateRaw } from "../src/inflate.js";

// ---------------------------------------------------------------- errors

const ERRNO_NAMES = {};
for (const k of Object.keys(std.Error || {})) ERRNO_NAMES[std.Error[k]] = k;
const BY_MESSAGE = {
  "not a directory": "ENOTDIR", "is a directory": "EISDIR",
  "directory not empty": "ENOTEMPTY", "file exists": "EEXIST",
  "no such file or directory": "ENOENT", "permission denied": "EACCES"
};

function sysError(syscall, p, errno) {
  const msg = std.strerror(errno);
  const code = ERRNO_NAMES[errno] || BY_MESSAGE[String(msg).toLowerCase()] || "EIO";
  const e = new Error(code + ": " + msg + ", " + syscall + (p !== undefined ? " '" + p + "'" : ""));
  e.errno = -errno; e.code = code; e.syscall = syscall;
  if (p !== undefined) e.path = p;
  return e;
}

// ---------------------------------------------------------------- platform

function isPlan9() {
  const [, err] = os.stat("/dev/sysname");
  return err === 0 && std.getenv("cputype") !== undefined;
}
const PLAN9 = isPlan9();
const PLATFORM = PLAN9 ? "plan9" : os.platform;
const ARCHES = { amd64: "x64", 386: "ia32", arm64: "arm64", arm: "arm", mips: "mips", power: "ppc", power64: "ppc64" };
const ARCH = ARCHES[std.getenv("cputype") || std.getenv("objtype") || ""] || "x64";

// ---------------------------------------------------------------- fs

function readAll(p) {
  const errObj = {};
  const f = std.open(p, "rb", errObj);
  if (!f) {
    // fopen on a directory can succeed on some systems; report EISDIR
    // either way, as Node does.
    throw sysError("open", p, errObj.errno || std.Error.ENOENT);
  }
  const chunks = [];
  let total = 0;
  for (;;) {
    const buf = new ArrayBuffer(65536);
    const n = f.read(buf, 0, 65536);
    if (n <= 0) break;
    chunks.push(new Uint8Array(buf, 0, n));
    total += n;
  }
  const bad = f.error();
  f.close();
  if (bad) {
    const st = statOrNull(p, true);
    if (st && (st.mode & os.S_IFMT) === os.S_IFDIR) {
      const e = new Error("EISDIR: illegal operation on a directory, read");
      e.code = "EISDIR"; e.syscall = "read"; throw e;
    }
    throw sysError("read", p, std.Error.EIO);
  }
  const out = Buffer.alloc(total);
  let at = 0;
  for (const c of chunks) { out.set(c, at); at += c.length; }
  return out;
}

function encodingOf(opts) {
  if (typeof opts === "string") return opts;
  if (opts && typeof opts === "object") return opts.encoding || null;
  return null;
}

function toBytes(data, enc) {
  if (typeof data === "string") return Buffer.from(data, enc || "utf8");
  if (ArrayBuffer.isView(data)) return new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
  return Buffer.from(String(data));
}

function writeAll(p, data, opts, append) {
  const enc = encodingOf(opts);
  const flag = (opts && typeof opts === "object" && opts.flag) || (append ? "a" : "w");
  const bytes = toBytes(data, enc);
  const errObj = {};
  const f = std.open(p, flag.replace(/b/g, "") + "b", errObj);
  if (!f) throw sysError("open", p, errObj.errno || std.Error.EIO);
  const n = bytes.length ? f.write(bytes.buffer, bytes.byteOffset, bytes.length) : 0;
  f.close();
  if (n !== bytes.length) throw sysError("write", p, std.Error.EIO);
}

function statOrNull(p, follow) {
  const [st, err] = follow ? os.stat(p) : os.lstat(p);
  return err === 0 ? st : null;
}

class Stats {
  constructor(st) {
    Object.assign(this, {
      dev: st.dev, ino: st.ino, mode: st.mode, nlink: st.nlink, uid: st.uid, gid: st.gid,
      rdev: st.rdev, size: st.size, blksize: 4096, blocks: st.blocks,
      atimeMs: st.atime, mtimeMs: st.mtime, ctimeMs: st.ctime, birthtimeMs: st.ctime,
      atime: new Date(st.atime), mtime: new Date(st.mtime), ctime: new Date(st.ctime), birthtime: new Date(st.ctime)
    });
  }
  isFile() { return (this.mode & os.S_IFMT) === os.S_IFREG; }
  isDirectory() { return (this.mode & os.S_IFMT) === os.S_IFDIR; }
  isSymbolicLink() { return (this.mode & os.S_IFMT) === os.S_IFLNK; }
  isFIFO() { return (this.mode & os.S_IFMT) === os.S_IFIFO; }
  isCharacterDevice() { return (this.mode & os.S_IFMT) === os.S_IFCHR; }
  isBlockDevice() { return (this.mode & os.S_IFMT) === os.S_IFBLK; }
  isSocket() { return (this.mode & os.S_IFMT) === os.S_IFSOCK; }
}

class Dirent {
  constructor(name, dir, st) { this.name = name; this.parentPath = this.path = dir; this._st = st; }
  isFile() { return this._st ? this._st.isFile() : false; }
  isDirectory() { return this._st ? this._st.isDirectory() : false; }
  isSymbolicLink() { return this._st ? this._st.isSymbolicLink() : false; }
  isFIFO() { return false; } isSocket() { return false; }
  isCharacterDevice() { return false; } isBlockDevice() { return false; }
}

function statSync(p, opts, follow) {
  const [st, err] = follow === false ? os.lstat(p) : os.stat(p);
  if (err !== 0) {
    if (opts && opts.throwIfNoEntry === false && err === std.Error.ENOENT) return undefined;
    throw sysError(follow === false ? "lstat" : "stat", p, err);
  }
  return new Stats(st);
}

function readdirSync(p, opts) {
  const [names, err] = os.readdir(p);
  if (err !== 0) throw sysError("scandir", p, err);
  const list = names.filter((n) => n !== "." && n !== "..").sort();
  if (opts && opts.withFileTypes) {
    return list.map((n) => {
      const st = statOrNull(p + "/" + n, false);
      return new Dirent(n, p, st ? new Stats(st) : null);
    });
  }
  return list;
}

function mkdirSync(p, opts) {
  const recursive = opts && typeof opts === "object" && opts.recursive;
  const mode = (opts && typeof opts === "object" ? opts.mode : opts) || 0o777;
  if (!recursive) {
    const err = os.mkdir(p, mode);
    if (err < 0) throw sysError("mkdir", p, -err);
    return undefined;
  }
  const abs = path.resolve(p);
  let first;
  let cur = "";
  for (const part of abs.split("/").slice(1)) {
    cur += "/" + part;
    const st = statOrNull(cur, true);
    if (st) {
      if ((st.mode & os.S_IFMT) !== os.S_IFDIR) throw sysError("mkdir", p, std.Error.EEXIST);
      continue;
    }
    const err = os.mkdir(cur, mode);
    if (err < 0 && !statOrNull(cur, true)) throw sysError("mkdir", p, -err);
    if (first === undefined) first = cur;
  }
  return first;
}

function rmSync(p, opts) {
  const o = opts || {};
  const st = statOrNull(p, false);
  if (!st) {
    if (o.force) return;
    throw sysError("rm", p, std.Error.ENOENT);
  }
  if ((st.mode & os.S_IFMT) === os.S_IFDIR) {
    if (!o.recursive) {
      const e = new Error("Path is a directory: rm returned EISDIR (is a directory) " + p);
      e.code = "ERR_FS_EISDIR"; throw e;
    }
    for (const n of readdirSync(p)) rmSync(p + "/" + n, o);
  }
  const err = os.remove(p);
  if (err < 0) throw sysError("rm", p, -err);
}

function rmdirSync(p, opts) {
  if (opts && opts.recursive) return rmSync(p, { recursive: true, force: true });
  const st = statOrNull(p, false);
  if (!st) throw sysError("rmdir", p, std.Error.ENOENT);
  if ((st.mode & os.S_IFMT) !== os.S_IFDIR) {
    const e = sysError("rmdir", p, std.Error.EINVAL); e.code = "ENOTDIR"; throw e;
  }
  const err = os.remove(p);
  if (err < 0) throw sysError("rmdir", p, -err);
}

function unlinkSync(p) {
  const st = statOrNull(p, false);
  if (st && (st.mode & os.S_IFMT) === os.S_IFDIR) {
    const e = sysError("unlink", p, std.Error.EPERM); e.code = "EISDIR"; throw e;
  }
  const err = os.remove(p);
  if (err < 0) throw sysError("unlink", p, -err);
}

const fsSync = {
  readFileSync(p, opts) {
    const b = readAll(String(p));
    const enc = encodingOf(opts);
    return enc ? b.toString(enc) : b;
  },
  writeFileSync(p, data, opts) { writeAll(String(p), data, opts, false); },
  appendFileSync(p, data, opts) { writeAll(String(p), data, opts, true); },
  existsSync(p) { return typeof p === "string" && p !== "" && statOrNull(p, true) !== null; },
  statSync(p, opts) { return statSync(String(p), opts, true); },
  lstatSync(p, opts) { return statSync(String(p), opts, false); },
  readdirSync(p, opts) { return readdirSync(String(p), opts); },
  mkdirSync(p, opts) { return mkdirSync(String(p), opts); },
  rmSync(p, opts) { rmSync(String(p), opts); },
  rmdirSync(p, opts) { rmdirSync(String(p), opts); },
  unlinkSync(p) { unlinkSync(String(p)); },
  renameSync(a, b) { const err = os.rename(String(a), String(b)); if (err < 0) throw sysError("rename", String(a), -err); },
  realpathSync(p) {
    const [r, err] = os.realpath(String(p));
    if (err !== 0) throw sysError("realpath", String(p), err);
    return r;
  },
  readlinkSync(p) {
    const [r, err] = os.readlink(String(p));
    if (err !== 0) throw sysError("readlink", String(p), err);
    return r;
  },
  symlinkSync(target, p) { const err = os.symlink(String(target), String(p)); if (err < 0) throw sysError("symlink", String(p), -err); },
  copyFileSync(a, b) { writeAll(String(b), readAll(String(a)), null, false); },
  accessSync(p) { statSync(String(p), null, true); },
  utimesSync(p, at, mt) {
    const ms = (t) => t instanceof Date ? t.getTime() : Number(t) * 1000;
    const err = os.utimes(String(p), ms(at), ms(mt));
    if (err < 0) throw sysError("utime", String(p), -err);
  },
  mkdtempSync(prefix) {
    for (let i = 0; i < 100; i++) {
      const p = prefix + Math.random().toString(36).slice(2, 8);
      if (os.mkdir(p, 0o700) === 0) return p;
    }
    throw sysError("mkdtemp", prefix, std.Error.EEXIST);
  },
  openSync(p, flags, mode) {
    const F = { r: os.O_RDONLY, "r+": os.O_RDWR, w: os.O_WRONLY | os.O_CREAT | os.O_TRUNC,
      "w+": os.O_RDWR | os.O_CREAT | os.O_TRUNC, a: os.O_WRONLY | os.O_CREAT | os.O_APPEND,
      "a+": os.O_RDWR | os.O_CREAT | os.O_APPEND };
    const f = typeof flags === "number" ? flags : F[flags || "r"];
    const fd = os.open(String(p), f, mode === undefined ? 0o666 : mode);
    if (fd < 0) throw sysError("open", String(p), -fd);
    return fd;
  },
  closeSync(fd) { os.close(fd); },
  readSync(fd, buf, off, len, pos) {
    if (typeof off === "object" && off !== null) ({ offset: off, length: len, position: pos } = off);
    off = off || 0; len = len === undefined ? buf.length - off : len;
    if (pos !== null && pos !== undefined) os.seek(fd, pos, std.SEEK_SET);
    const n = os.read(fd, buf.buffer, buf.byteOffset + off, len);
    if (n < 0) throw sysError("read", undefined, -n);
    return n;
  },
  writeSync(fd, data, off, len, pos) {
    let bytes;
    if (typeof data === "string") bytes = Buffer.from(data, typeof len === "string" ? len : "utf8");
    else { off = off || 0; len = len === undefined ? data.length - off : len; bytes = data.subarray(off, off + len); }
    const n = os.write(fd, bytes.buffer, bytes.byteOffset, bytes.length);
    if (n < 0) throw sysError("write", undefined, -n);
    return n;
  }
};

const fsMod = Object.assign({}, fsSync);
fsMod.constants = { F_OK: 0, R_OK: 4, W_OK: 2, X_OK: 1, O_RDONLY: os.O_RDONLY, O_WRONLY: os.O_WRONLY,
  O_RDWR: os.O_RDWR, O_CREAT: os.O_CREAT, O_EXCL: os.O_EXCL, O_TRUNC: os.O_TRUNC, O_APPEND: os.O_APPEND,
  S_IFMT: os.S_IFMT, S_IFREG: os.S_IFREG, S_IFDIR: os.S_IFDIR, S_IFLNK: os.S_IFLNK, COPYFILE_EXCL: 1 };
Object.assign(fsMod, fsMod.constants);
fsMod.Stats = Stats;
fsMod.Dirent = Dirent;
fsMod.promises = {};
for (const name of Object.keys(fsSync)) {
  if (!name.endsWith("Sync")) continue;
  const base = name.slice(0, -4);
  const fn = fsSync[name];
  fsMod.promises[base] = async (...args) => fn(...args);
  fsMod[base] = function (...args) {
    const cb = typeof args[args.length - 1] === "function" ? args.pop() : null;
    if (base === "exists") {         // the one callback with no error argument
      const r = fn(...args);
      if (cb) queueMicrotask(() => cb(r));
      return;
    }
    let result, error = null;
    try { result = fn(...args); } catch (e) { error = e; }
    if (cb) queueMicrotask(() => error ? cb(error) : cb(null, result));
    else if (error) throw error;
  };
}
delete fsMod.promises.exists;
fsMod.promises.constants = fsMod.constants;
fsMod.realpathSync.native = fsMod.realpathSync;
fsMod.realpath.native = fsMod.realpath;

// ---------------------------------------------------------------- timers

// Every timer goes through these wrappers, so the runtime always knows
// how many are pending; with none left and the microtask queue drained,
// nothing else can ever run and the program is finished.
let activeTimers = 0;
let onIdle = null;

class Timeout {
  constructor(fn, ms, args, repeat) {
    this._fn = fn; this._ms = Math.max(0, Number(ms) || 0); this._args = args;
    this._repeat = repeat; this._live = true; this._ref = true;
    activeTimers++;
    this._arm();
  }
  _arm() {
    this._h = os.setTimeout(() => {
      if (!this._live) return;
      try {
        this._fn(...this._args);
      } finally {
        if (this._live && this._repeat) this._arm();
        else this._stop();
      }
    }, this._ms);
  }
  _stop() {
    if (!this._live) return;
    this._live = false;
    activeTimers--;
    if (activeTimers === 0 && onIdle) os.setTimeout(onIdle, 0);
  }
  ref() { this._ref = true; return this; }
  unref() { this._ref = false; return this; }
  hasRef() { return this._ref; }
  refresh() { return this; }
  [Symbol.toPrimitive]() { return 0; }
}
function setTimeout_(fn, ms, ...args) { return new Timeout(fn, ms, args, false); }
function setInterval_(fn, ms, ...args) { return new Timeout(fn, ms, args, true); }
function setImmediate_(fn, ...args) { return new Timeout(fn, 0, args, false); }
function clearTimer(t) {
  if (t instanceof Timeout) { os.clearTimeout(t._h); t._stop(); }
}
const timersMod = { setTimeout: setTimeout_, setInterval: setInterval_, setImmediate: setImmediate_,
  clearTimeout: clearTimer, clearInterval: clearTimer, clearImmediate: clearTimer };
timersMod.promises = {
  setTimeout: (ms, v) => new Promise((r) => setTimeout_(r, ms, v)),
  setImmediate: (v) => new Promise((r) => setImmediate_(r, v))
};

if (typeof globalThis.queueMicrotask !== "function") {
  globalThis.queueMicrotask = (fn) => { Promise.resolve().then(fn); };
}

// ---------------------------------------------------------------- process

function makeStream(fd, file) {
  const s = new EventEmitter();
  s.fd = fd;
  s.isTTY = os.isatty(fd);
  if (s.isTTY && os.ttyGetWinSize) {
    const ws = os.ttyGetWinSize(fd);
    if (ws) { s.columns = ws[0]; s.rows = ws[1]; }
  }
  s.write = function (chunk, enc, cb) {
    if (typeof enc === "function") { cb = enc; enc = undefined; }
    if (typeof chunk === "string") file.puts(chunk);
    else { const b = toBytes(chunk); file.write(b.buffer, b.byteOffset, b.length); }
    file.flush();
    if (cb) queueMicrotask(cb);
    return true;
  };
  s.end = function (chunk, enc, cb) { if (chunk !== undefined && typeof chunk !== "function") s.write(chunk, enc); if (typeof chunk === "function") chunk(); else if (cb) cb(); };
  s.getColorDepth = () => (s.isTTY ? 8 : 1);
  s.hasColors = () => s.isTTY;
  s.writable = true;
  return s;
}

const envObj = {};
for (const [k, v] of Object.entries(std.getenviron())) envObj[k] = String(v);
if (envObj.HOME === undefined && envObj.home !== undefined) envObj.HOME = envObj.home;
const env = new Proxy(envObj, {
  set(t, k, v) { t[k] = String(v); std.setenv(String(k), String(v)); return true; },
  deleteProperty(t, k) { delete t[k]; std.unsetenv(String(k)); return true; }
});

const startTime = os.now ? os.now() : Date.now();
const process_ = new EventEmitter();
Object.assign(process_, {
  title: "node", argv: ["node"], argv0: "node", execArgv: [], execPath: "qjs",
  env, platform: PLATFORM, arch: ARCH, pid: os.getpid ? os.getpid() : 0, ppid: 0,
  version: "v20.0.0",
  versions: { node: "20.0.0", qjs: "quickts", qpm: "0.0" },
  release: { name: "node", qpm: "QuickJS Node layer" },
  features: {}, config: { variables: {} }, exitCode: undefined,
  stdout: makeStream(1, std.out), stderr: makeStream(2, std.err),
  stdin: Object.assign(new EventEmitter(), { fd: 0, isTTY: os.isatty(0), setRawMode() { return this; } }),
  cwd() { const [d, err] = os.getcwd(); if (err !== 0) throw sysError("uv_cwd", undefined, err); return d; },
  chdir(d) { const err = os.chdir(String(d)); if (err < 0) throw sysError("chdir", String(d), -err); },
  umask() { return 0o022; },
  uptime() { return ((os.now ? os.now() : Date.now()) - startTime) / 1000; },
  hrtime(prev) {
    const ms = os.now ? os.now() : Date.now();
    let s = Math.floor(ms / 1000), ns = Math.floor((ms % 1000) * 1e6);
    if (prev) { s -= prev[0]; ns -= prev[1]; if (ns < 0) { s--; ns += 1e9; } }
    return [s, ns];
  },
  memoryUsage() { return { rss: 0, heapTotal: 0, heapUsed: 0, external: 0, arrayBuffers: 0 }; },
  cpuUsage() { return { user: 0, system: 0 }; },
  nextTick(fn, ...args) { queueMicrotask(() => fn(...args)); },
  emitWarning(w, type) {
    const msg = typeof w === "string" ? w : (w && w.message);
    std.err.puts("(node:" + process_.pid + ") " + (type || (w && w.name) || "Warning") + ": " + msg + "\n");
  },
  kill(pid, sig) { if (os.kill) os.kill(pid, typeof sig === "number" ? sig : 15); return true; },
  exit(code) {
    if (code !== undefined) process_.exitCode = code;
    const c = Number(process_.exitCode) || 0;
    try { process_.emit("exit", c); } catch (_) {}
    std.out.flush(); std.err.flush();
    std.exit(c);
  },
  abort() { std.exit(134); },
  binding(name) { throw new Error("No such module: " + name); }
});
process_.hrtime.bigint = () => BigInt(Math.floor((os.now ? os.now() : Date.now()) * 1e6));
process_.memoryUsage.rss = () => 0;
process_.mainModule = undefined;
path.setCwdProvider(() => process_.cwd());

// ---------------------------------------------------------------- os

function readSmall(p) { try { return readAll(p).toString("utf8").trim(); } catch (_) { return null; } }
const osMod = {
  EOL: "\n", devNull: "/dev/null",
  platform: () => PLATFORM, arch: () => ARCH, machine: () => ARCH,
  type: () => (PLAN9 ? "Plan9" : PLATFORM === "darwin" ? "Darwin" : "Linux"),
  release: () => "", version: () => "",
  endianness: () => "LE",
  homedir: () => env.HOME || env.home || "/",
  tmpdir: () => env.TMPDIR || "/tmp",
  hostname: () => (PLAN9 ? readSmall("/dev/sysname") : readSmall("/etc/hostname")) || env.HOSTNAME || "localhost",
  userInfo: () => ({ username: env.user || env.USER || "", homedir: env.HOME || env.home || "/", shell: env.SHELL || null, uid: -1, gid: -1 }),
  cpus: () => {
    const n = PLAN9 ? ((readSmall("/dev/sysstat") || "").split("\n").length || 1) : 1;
    return Array.from({ length: n }, () => ({ model: "", speed: 0, times: { user: 0, nice: 0, sys: 0, idle: 0, irq: 0 } }));
  },
  availableParallelism: () => osMod.cpus().length,
  loadavg: () => [0, 0, 0],
  uptime: () => 0, totalmem: () => 0, freemem: () => 0,
  networkInterfaces: () => ({}),
  constants: { signals: { SIGHUP: 1, SIGINT: 2, SIGKILL: 9, SIGTERM: 15 }, errno: {} }
};

const ttyMod = {
  isatty: (fd) => os.isatty(fd),
  WriteStream: function WriteStream(fd) { return makeStream(fd, fd === 2 ? std.err : std.out); },
  ReadStream: function ReadStream() { throw new Error("tty.ReadStream is not available in the QuickJS Node layer"); }
};

// ---------------------------------------------------------------- child_process

function shellQuote(a) { return "'" + String(a).replace(/'/g, "'\\''") + "'"; }

function runCaptured(argv, opts) {
  // stdout and stderr each through a pipe, both read to EOF, then wait.
  const o = opts || {};
  const [outR, outW] = os.pipe();
  const [errR, errW] = os.pipe();
  const execOpts = { block: false, usePath: true, stdout: outW, stderr: errW };
  if (o.cwd) execOpts.cwd = String(o.cwd);
  if (o.env) execOpts.env = o.env;
  const pid = os.exec(argv, execOpts);
  os.close(outW); os.close(errW);
  const drain = (fd) => {
    const chunks = []; let total = 0;
    for (;;) {
      const buf = new ArrayBuffer(65536);
      const n = os.read(fd, buf, 0, 65536);
      if (n <= 0) break;
      chunks.push(new Uint8Array(buf, 0, n)); total += n;
    }
    os.close(fd);
    const out = Buffer.alloc(total); let at = 0;
    for (const c of chunks) { out.set(c, at); at += c.length; }
    return out;
  };
  // Reading one pipe to EOF before the other can deadlock if the child
  // fills the second; stderr is expected to be small.
  const stdout = drain(outR);
  const stderr = drain(errR);
  let status = null;
  if (pid >= 0) {
    const [, st] = os.waitpid(pid, 0);
    status = (st >> 8) & 255;
  }
  return { pid, stdout, stderr, status, signal: null };
}

const childMod = {
  spawnSync(cmd, args, opts) {
    if (!Array.isArray(args)) { opts = args; args = []; }
    const o = opts || {};
    const argv = o.shell ? ["/bin/sh", "-c", [cmd].concat(args).join(" ")] : [cmd].concat(args.map(String));
    const r = runCaptured(argv, o);
    if (o.encoding && o.encoding !== "buffer") { r.stdout = r.stdout.toString(o.encoding); r.stderr = r.stderr.toString(o.encoding); }
    r.output = [null, r.stdout, r.stderr];
    return r;
  },
  execFileSync(file, args, opts) {
    if (!Array.isArray(args)) { opts = args; args = []; }
    const r = childMod.spawnSync(file, args, opts);
    if (r.status !== 0) {
      const e = new Error("Command failed: " + [file].concat(args).join(" ") + "\n" + r.stderr.toString());
      e.status = r.status; e.stdout = r.stdout; e.stderr = r.stderr; throw e;
    }
    return r.stdout;
  },
  execSync(cmd, opts) {
    const r = childMod.spawnSync("/bin/sh", ["-c", String(cmd)], opts);
    if (r.status !== 0) {
      const e = new Error("Command failed: " + cmd + "\n" + r.stderr.toString());
      e.status = r.status; e.stdout = r.stdout; e.stderr = r.stderr; throw e;
    }
    return r.stdout;
  }
};
for (const name of ["spawn", "exec", "execFile", "fork"]) {
  childMod[name] = () => { throw notAvailable("child_process." + name + " (only the *Sync forms)"); };
}

// ---------------------------------------------------------------- crypto

function randomFill(u8) {
  const src = PLAN9 ? "/dev/random" : "/dev/urandom";
  const f = std.open(src, "rb");
  if (!f) throw new Error("crypto: cannot open " + src + " for random bytes");
  const n = f.read(u8.buffer, u8.byteOffset, u8.length);
  f.close();
  if (n !== u8.length) throw new Error("crypto: short read from " + src);
  return u8;
}

const cryptoMod = {
  createHash(algo) {
    const parts = [];
    const h = {
      update(data, enc) { parts.push(toBytes(data, enc)); return h; },
      digest(enc) {
        const all = Buffer.concat(parts.map((p) => Buffer.from(p)));
        const d = Buffer.from(hashBytes(algo, all));
        return enc ? d.toString(enc) : d;
      },
      copy() { const c = cryptoMod.createHash(algo); for (const p of parts) c.update(p); return c; }
    };
    hashBytes(algo, new Uint8Array(0));   // throws now for an unknown algorithm
    return h;
  },
  getHashes: () => ["sha1", "sha256", "sha384", "sha512"],
  randomBytes(n, cb) {
    const b = randomFill(Buffer.alloc(n));
    if (cb) { queueMicrotask(() => cb(null, b)); return; }
    return b;
  },
  randomFillSync(u8) { return randomFill(u8); },
  getRandomValues(u8) { return randomFill(new Uint8Array(u8.buffer, u8.byteOffset, u8.byteLength)), u8; },
  randomUUID() {
    const b = randomFill(new Uint8Array(16));
    b[6] = (b[6] & 0x0f) | 0x40; b[8] = (b[8] & 0x3f) | 0x80;
    const h = Buffer.from(b).toString("hex");
    return h.slice(0, 8) + "-" + h.slice(8, 12) + "-" + h.slice(12, 16) + "-" + h.slice(16, 20) + "-" + h.slice(20);
  },
  randomInt(min, max) {
    if (max === undefined) { max = min; min = 0; }
    const b = randomFill(new Uint8Array(6));
    let v = 0; for (const x of b) v = v * 256 + x;
    return min + (v % (max - min));
  },
  timingSafeEqual(a, b) {
    if (a.length !== b.length) throw new RangeError("Input buffers must have the same byte length");
    let d = 0; for (let i = 0; i < a.length; i++) d |= a[i] ^ b[i];
    return d === 0;
  }
};

// zlib: decompression only, from the installer's pure-JS inflate.
const zlibMod = {
  gunzipSync: (b) => Buffer.from(gunzip(toBytes(b))),
  inflateRawSync: (b) => Buffer.from(inflateRaw(toBytes(b), 0).data),
  inflateSync(b) {
    const u = toBytes(b);
    if (u.length < 2 || ((u[0] << 8) | u[1]) % 31 !== 0) throw new Error("incorrect header check");
    return Buffer.from(inflateRaw(u, 2).data);
  },
  unzipSync(b) { const u = toBytes(b); return u[0] === 0x1f && u[1] === 0x8b ? zlibMod.gunzipSync(u) : zlibMod.inflateSync(u); }
};
for (const name of ["gzipSync", "deflateSync", "deflateRawSync", "createGzip", "createGunzip", "createDeflate", "createInflate"]) {
  zlibMod[name] = () => { throw notAvailable("zlib." + name + " (only gunzipSync, inflateSync, inflateRawSync, unzipSync)"); };
}

// ---------------------------------------------------------------- url (file URLs only)

const urlMod = {
  fileURLToPath(u) {
    const s = typeof u === "string" ? u : u.href;
    if (!s.startsWith("file://")) throw new TypeError("The URL must be of scheme file");
    return decodeURIComponent(s.slice(7).replace(/^localhost/, ""));
  },
  pathToFileURL(p) {
    const href = "file://" + encodeURI(path.resolve(p)).replace(/\?/g, "%3F").replace(/#/g, "%23");
    return { href, pathname: href.slice(7), protocol: "file:", toString() { return href; } };
  }
};

// ---------------------------------------------------------------- console

function makeConsole() {
  const out = (m) => { std.out.puts(m + "\n"); std.out.flush(); };
  const err = (m) => { std.err.puts(m + "\n"); std.err.flush(); };
  const counts = {}, timers = {};
  let indent = "";
  const c = {
    log: (...a) => out(indent + util.format(...a)),
    info: (...a) => out(indent + util.format(...a)),
    debug: (...a) => out(indent + util.format(...a)),
    error: (...a) => err(indent + util.format(...a)),
    warn: (...a) => err(indent + util.format(...a)),
    trace: (...a) => err("Trace: " + util.format(...a) + "\n" + (new Error().stack || "")),
    dir: (v, o) => out(indent + util.inspect(v, o)),
    assert: (v, ...a) => { if (!v) err("Assertion failed" + (a.length ? ": " + util.format(...a) : "")); },
    count: (l = "default") => { counts[l] = (counts[l] || 0) + 1; out(indent + l + ": " + counts[l]); },
    countReset: (l = "default") => { counts[l] = 0; },
    time: (l = "default") => { timers[l] = Date.now(); },
    timeEnd: (l = "default") => { if (timers[l] !== undefined) { out(indent + l + ": " + (Date.now() - timers[l]) + "ms"); delete timers[l]; } },
    timeLog: (l = "default", ...a) => { if (timers[l] !== undefined) out(indent + l + ": " + (Date.now() - timers[l]) + "ms" + (a.length ? " " + util.format(...a) : "")); },
    group: (...a) => { if (a.length) out(indent + util.format(...a)); indent += "  "; },
    groupEnd: () => { indent = indent.slice(2); },
    table: (v) => out(indent + util.inspect(v))
  };
  c.groupCollapsed = c.group;
  return c;
}

// ---------------------------------------------------------------- require

const AVAILABLE = {
  path: pathMod, util: utilMod, events: EventEmitter, buffer: bufferMod,
  assert: assertMod, string_decoder: stringDecoderMod,
  fs: fsMod, "fs/promises": fsMod.promises, os: osMod, tty: ttyMod,
  child_process: childMod, crypto: cryptoMod, zlib: zlibMod, url: urlMod,
  timers: timersMod, "timers/promises": timersMod.promises, process: process_,
  "path/posix": pathMod, "assert/strict": assertMod.strict, "util/types": utilMod.types
};
const MISSING = ["http", "https", "http2", "net", "tls", "dgram", "dns", "stream", "stream/promises",
  "readline", "worker_threads", "cluster", "vm", "v8", "inspector", "perf_hooks", "async_hooks",
  "querystring", "punycode", "repl", "domain", "diagnostics_channel", "wasi", "trace_events", "sqlite", "test"];

export const builtinModules = Object.keys(AVAILABLE).concat(MISSING).concat(["module"]).sort();

function notAvailable(what) {
  const e = new Error(what + " is not available in the QuickJS Node layer");
  e.code = "ERR_QJS_NODE_UNAVAILABLE";
  return e;
}

const fsapi = {
  isFile: (p) => { const st = statOrNull(p, true); return st !== null && (st.mode & os.S_IFMT) === os.S_IFREG; },
  isDir: (p) => { const st = statOrNull(p, true); return st !== null && (st.mode & os.S_IFMT) === os.S_IFDIR; },
  readText: (p) => { try { return readAll(p).toString("utf8"); } catch (_) { return null; } }
};

export class Module {
  constructor(id, parent) {
    this.id = id; this.filename = id; this.path = path.dirname(id);
    this.exports = {}; this.loaded = false; this.children = []; this.parent = parent || null;
    this.paths = [];
    if (parent) parent.children.push(this);
  }
  require(spec) { return requireFrom(this, spec); }
}
Module._cache = Object.create(null);
Module.builtinModules = builtinModules;
Module.isBuiltin = (n) => builtinModules.indexOf(String(n).replace(/^node:/, "")) >= 0;
Module.createRequire = (filename) => {
  const f = String(filename).replace(/^file:\/\//, "");
  return makeRequire(new Module(f.endsWith("/") ? f + "[require]" : f, null));
};
Module.Module = Module;
AVAILABLE.module = Module;

function loadBuiltin(name) {
  const n = name.startsWith("node:") ? name.slice(5) : name;
  if (Object.prototype.hasOwnProperty.call(AVAILABLE, n)) return { found: true, value: AVAILABLE[n] };
  if (MISSING.indexOf(n) >= 0) throw notAvailable("Built-in module '" + n + "'");
  if (name.startsWith("node:")) {
    const e = new Error("No such built-in module: " + name); e.code = "ERR_UNKNOWN_BUILTIN_MODULE"; throw e;
  }
  return { found: false };
}

function compile(module, filename) {
  let src = readAll(filename).toString("utf8");
  if (filename.endsWith(".json")) {
    try { module.exports = JSON.parse(src); }
    catch (e) { e.message = filename + ": " + e.message; throw e; }
    return;
  }
  if (filename.endsWith(".mjs")) {
    const e = new Error("require() of ES Module " + filename + " is not supported by the QuickJS Node layer");
    e.code = "ERR_REQUIRE_ESM"; throw e;
  }
  if (src.charCodeAt(0) === 0xfeff) src = src.slice(1);
  if (src.startsWith("#!")) src = "//" + src.slice(2);
  // std.evalScript compiles in the global scope and returns the value of
  // the last expression: the wrapper function.  Its name carries the
  // file into stack traces, since evalScript takes no file name.
  const wrapper = std.evalScript("(function (exports, require, module, __filename, __dirname) {" + src + "\n})");
  const req = makeRequire(module);
  wrapper.call(module.exports, module.exports, req, module, filename, path.dirname(filename));
}

function requireFrom(parent, spec) {
  if (typeof spec !== "string" || spec === "") throw new TypeError("The \"id\" argument must be a non-empty string");
  const b = loadBuiltin(spec);
  if (b.found) return b.value;
  const filename = resolveModule(fsapi, spec, parent ? parent.path : process_.cwd());
  const cached = Module._cache[filename];
  if (cached) return cached.exports;
  const m = new Module(filename, parent);
  Module._cache[filename] = m;
  let ok = false;
  try {
    compile(m, filename);
    ok = true;
  } finally {
    if (!ok) delete Module._cache[filename];
  }
  m.loaded = true;
  return m.exports;
}

function makeRequire(module) {
  const req = (spec) => requireFrom(module, spec);
  req.resolve = (spec) => {
    if (loadBuiltin(spec).found) return spec;
    return resolveModule(fsapi, spec, module.path);
  };
  req.resolve.paths = () => [];
  req.cache = Module._cache;
  req.main = process_.mainModule;
  req.extensions = { ".js": null, ".json": null, ".cjs": null };
  return req;
}

// ---------------------------------------------------------------- globals and entry

class TextEncoder_ {
  get encoding() { return "utf-8"; }
  encode(s) { return new Uint8Array(Buffer.from(String(s === undefined ? "" : s), "utf8")); }
}
class TextDecoder_ {
  constructor(enc) { this.encoding = String(enc || "utf-8").toLowerCase(); }
  decode(u) { return u ? Buffer.from(u).toString(this.encoding === "utf-8" ? "utf8" : this.encoding) : ""; }
}

export function installGlobals() {
  const g = globalThis;
  g.global = g;
  g.process = process_;
  g.Buffer = Buffer;
  g.console = makeConsole();
  Object.assign(g, {
    setTimeout: setTimeout_, setInterval: setInterval_, setImmediate: setImmediate_,
    clearTimeout: clearTimer, clearInterval: clearTimer, clearImmediate: clearTimer
  });
  if (typeof g.TextEncoder !== "function") g.TextEncoder = TextEncoder_;
  if (typeof g.TextDecoder !== "function") g.TextDecoder = TextDecoder_;
  if (typeof g.structuredClone !== "function") g.structuredClone = (v) => JSON.parse(JSON.stringify(v));
}

/** Print an uncaught error as Node does and exit 1. */
export function die(e) {
  const text = e instanceof Error ? ((e.stack && e.stack.indexOf(e.message) >= 0) ? e.stack : e.name + ": " + e.message + "\n" + (e.stack || "")) : "Uncaught " + util.inspect(e);
  std.err.puts(text.replace(/\n+$/, "") + "\n");
  std.err.flush();
  process_.exitCode = 1;
  process_.exit(1);
}

/** Exit once nothing more can run: no timers left, microtasks drained. */
function finishWhenIdle() {
  onIdle = () => {
    if (activeTimers !== 0) return;
    process_.emit("beforeExit", Number(process_.exitCode) || 0);
    if (activeTimers === 0) process_.exit();
  };
  os.setTimeout(onIdle, 0);
}

/**
 * Run a CommonJS program the way `node file args...` does.
 * @param {string} file  the script, absolute or relative to cwd
 * @param {string[]} args
 */
export function runMain(file, args) {
  const abs = path.resolve(file);
  const filename = resolveModule(fsapi, abs, process_.cwd());
  process_.argv = ["node", filename].concat(args);
  const m = new Module(filename, null);
  m.id = ".";
  process_.mainModule = m;
  Module._cache[filename] = m;
  try {
    compile(m, filename);
    m.loaded = true;
  } catch (e) {
    die(e);
  }
  finishWhenIdle();
}

/** Run source text the way `node -e` does, with require from the cwd. */
export function runEval(code, args) {
  process_.argv = ["node"].concat(args);
  const m = new Module(path.join(process_.cwd(), "[eval]"), null);
  m.id = "[eval]";
  const g = globalThis;
  g.require = makeRequire(m);
  g.module = m; g.exports = m.exports; g.__filename = "[eval]"; g.__dirname = ".";
  try {
    std.evalScript(code);
  } catch (e) {
    die(e);
  }
  finishWhenIdle();
}

export { process_ as process, fsMod as fs, osMod as os, childMod as child_process, cryptoMod as crypto };
