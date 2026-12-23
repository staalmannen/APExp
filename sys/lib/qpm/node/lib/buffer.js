// node:buffer -- a Buffer that is a Uint8Array subclass, with the
// encodings packages use: utf8, hex, base64, base64url, latin1/binary,
// ascii and utf16le.  Pure JS (QuickJS has no TextEncoder).
// Not covered: most read*/write* numeric accessors beyond the common
// unsigned ones, fill with an encoding, and the pool.

import { encodeUtf8Pure, decodeUtf8Pure } from "../../src/utf8.js";

const B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const B64REV = new Int16Array(128).fill(-1);
for (let i = 0; i < 64; i++) B64REV[B64.charCodeAt(i)] = i;
B64REV["-".charCodeAt(0)] = 62; B64REV["_".charCodeAt(0)] = 63;

function normEnc(enc) {
  const e = String(enc || "utf8").toLowerCase();
  switch (e) {
    case "utf8": case "utf-8": return "utf8";
    case "hex": return "hex";
    case "base64": return "base64";
    case "base64url": return "base64url";
    case "latin1": case "binary": return "latin1";
    case "ascii": return "ascii";
    case "ucs2": case "ucs-2": case "utf16le": case "utf-16le": return "utf16le";
  }
  throw new TypeError("Unknown encoding: " + enc);
}

function encode(str, enc) {
  switch (normEnc(enc)) {
    case "utf8": return encodeUtf8Pure(str);
    case "hex": {
      const n = str.length >> 1;
      const out = new Uint8Array(n);
      let i = 0;
      for (; i < n; i++) {
        const v = parseInt(str.substr(i * 2, 2), 16);
        if (Number.isNaN(v)) break;
        out[i] = v;
      }
      return out.subarray(0, i);
    }
    case "base64": case "base64url": {
      const out = new Uint8Array(Math.floor(str.length * 3 / 4) + 3);
      let n = 0, acc = 0, bits = 0;
      for (let i = 0; i < str.length; i++) {
        const c = str.charCodeAt(i);
        const v = c < 128 ? B64REV[c] : -1;
        if (v < 0) continue;            // skips padding, whitespace
        acc = (acc << 6) | v; bits += 6;
        if (bits >= 8) { bits -= 8; out[n++] = (acc >> bits) & 255; }
      }
      return out.subarray(0, n);
    }
    case "latin1": case "ascii": {
      const out = new Uint8Array(str.length);
      for (let i = 0; i < str.length; i++) out[i] = str.charCodeAt(i) & 255;
      return out;
    }
    case "utf16le": {
      const out = new Uint8Array(str.length * 2);
      for (let i = 0; i < str.length; i++) { const c = str.charCodeAt(i); out[i * 2] = c & 255; out[i * 2 + 1] = c >> 8; }
      return out;
    }
  }
}

function decode(bytes, enc) {
  switch (normEnc(enc)) {
    case "utf8": return decodeUtf8Pure(bytes);
    case "hex": {
      let s = "";
      for (let i = 0; i < bytes.length; i++) s += (bytes[i] < 16 ? "0" : "") + bytes[i].toString(16);
      return s;
    }
    case "base64": case "base64url": {
      const url = normEnc(enc) === "base64url";
      const tbl = url ? B64.slice(0, 62) + "-_" : B64;
      let s = "";
      let i = 0;
      for (; i + 2 < bytes.length; i += 3) {
        const v = (bytes[i] << 16) | (bytes[i + 1] << 8) | bytes[i + 2];
        s += tbl[v >> 18] + tbl[(v >> 12) & 63] + tbl[(v >> 6) & 63] + tbl[v & 63];
      }
      if (i < bytes.length) {
        const v = (bytes[i] << 16) | ((i + 1 < bytes.length ? bytes[i + 1] : 0) << 8);
        s += tbl[v >> 18] + tbl[(v >> 12) & 63];
        if (i + 1 < bytes.length) s += tbl[(v >> 6) & 63] + (url ? "" : "=");
        else s += url ? "" : "==";
      }
      return s;
    }
    case "latin1": {
      let s = "";
      for (let i = 0; i < bytes.length; i++) s += String.fromCharCode(bytes[i]);
      return s;
    }
    case "ascii": {
      let s = "";
      for (let i = 0; i < bytes.length; i++) s += String.fromCharCode(bytes[i] & 127);
      return s;
    }
    case "utf16le": {
      let s = "";
      for (let i = 0; i + 1 < bytes.length; i += 2) s += String.fromCharCode(bytes[i] | (bytes[i + 1] << 8));
      return s;
    }
  }
}

export class Buffer extends Uint8Array {
  static from(value, encOrOffset, length) {
    if (typeof value === "string") return toBuffer(encode(value, encOrOffset));
    if (value instanceof ArrayBuffer) {
      return new Buffer(value, encOrOffset || 0, length === undefined ? value.byteLength - (encOrOffset || 0) : length);
    }
    if (ArrayBuffer.isView(value)) {
      const b = new Buffer(value.byteLength);
      b.set(new Uint8Array(value.buffer, value.byteOffset, value.byteLength));
      return b;
    }
    if (Array.isArray(value)) { const b = new Buffer(value.length); b.set(value); return b; }
    if (value && value.type === "Buffer" && Array.isArray(value.data)) return Buffer.from(value.data);
    throw new TypeError("The first argument must be a string, Buffer, ArrayBuffer, Array, or array-like object");
  }
  static alloc(n, fill, enc) {
    const b = new Buffer(n);
    if (fill !== undefined) b.fill(fill, 0, n, enc);
    return b;
  }
  static allocUnsafe(n) { return new Buffer(n); }
  static allocUnsafeSlow(n) { return new Buffer(n); }
  static isBuffer(v) { return v instanceof Buffer; }
  static isEncoding(e) { try { normEnc(e); return true; } catch (_) { return false; } }
  static byteLength(v, enc) {
    if (typeof v === "string") return encode(v, enc).length;
    return v.byteLength;
  }
  static concat(list, total) {
    if (total === undefined) total = list.reduce((n, b) => n + b.length, 0);
    const out = Buffer.alloc(total);
    let at = 0;
    for (const b of list) {
      if (at >= total) break;
      const part = b.length > total - at ? b.subarray(0, total - at) : b;
      out.set(part, at);
      at += part.length;
    }
    return out;
  }
  static compare(a, b) { return a.compare(b); }

  toString(enc, start, end) {
    const s = start === undefined ? 0 : start;
    const e = end === undefined ? this.length : end;
    return decode(new Uint8Array(this.buffer, this.byteOffset + s, Math.max(0, e - s)), enc);
  }
  toJSON() { return { type: "Buffer", data: Array.from(this) }; }
  equals(o) { return this.compare(o) === 0; }
  compare(o) {
    const n = Math.min(this.length, o.length);
    for (let i = 0; i < n; i++) if (this[i] !== o[i]) return this[i] < o[i] ? -1 : 1;
    return this.length === o.length ? 0 : (this.length < o.length ? -1 : 1);
  }
  slice(s, e) { return this.subarray(s, e); }
  subarray(s, e) {
    const u = Uint8Array.prototype.subarray.call(this, s, e);
    return new Buffer(u.buffer, u.byteOffset, u.length);
  }
  write(str, offset, length, enc) {
    if (typeof offset === "string") { enc = offset; offset = 0; length = undefined; }
    else if (typeof length === "string") { enc = length; length = undefined; }
    offset = offset || 0;
    const bytes = encode(str, enc);
    const n = Math.min(bytes.length, this.length - offset, length === undefined ? Infinity : length);
    this.set(bytes.subarray(0, n), offset);
    return n;
  }
  fill(value, start, end, enc) {
    if (typeof start === "string") { enc = start; start = 0; end = this.length; }
    start = start || 0; end = end === undefined ? this.length : end;
    if (typeof value === "string") {
      const bytes = value.length === 1 && value.charCodeAt(0) < 128 ? [value.charCodeAt(0)] : encode(value, enc);
      if (bytes.length === 0) return Uint8Array.prototype.fill.call(this, 0, start, end), this;
      for (let i = start, j = 0; i < end; i++, j = (j + 1) % bytes.length) this[i] = bytes[j];
      return this;
    }
    Uint8Array.prototype.fill.call(this, value & 255, start, end);
    return this;
  }
  copy(target, tStart, sStart, sEnd) {
    tStart = tStart || 0; sStart = sStart || 0; sEnd = sEnd === undefined ? this.length : sEnd;
    const n = Math.min(sEnd - sStart, target.length - tStart);
    target.set(this.subarray(sStart, sStart + n), tStart);
    return n;
  }
  indexOf(v, from, enc) {
    if (typeof v === "number") return Uint8Array.prototype.indexOf.call(this, v, from);
    const needle = typeof v === "string" ? encode(v, enc) : v;
    outer: for (let i = from || 0; i + needle.length <= this.length; i++) {
      for (let j = 0; j < needle.length; j++) if (this[i + j] !== needle[j]) continue outer;
      return i;
    }
    return -1;
  }
  includes(v, from, enc) { return this.indexOf(v, from, enc) !== -1; }
  readUInt8(o) { return this[o || 0]; }
  readUInt16LE(o) { o = o || 0; return this[o] | (this[o + 1] << 8); }
  readUInt16BE(o) { o = o || 0; return (this[o] << 8) | this[o + 1]; }
  readUInt32LE(o) { o = o || 0; return (this[o] | (this[o + 1] << 8) | (this[o + 2] << 16)) + this[o + 3] * 0x1000000; }
  readUInt32BE(o) { o = o || 0; return this[o] * 0x1000000 + ((this[o + 1] << 16) | (this[o + 2] << 8) | this[o + 3]); }
  readInt32LE(o) { return this.readUInt32LE(o) | 0; }
  readInt32BE(o) { return this.readUInt32BE(o) | 0; }
  writeUInt8(v, o) { o = o || 0; this[o] = v; return o + 1; }
  writeUInt16LE(v, o) { o = o || 0; this[o] = v; this[o + 1] = v >>> 8; return o + 2; }
  writeUInt16BE(v, o) { o = o || 0; this[o] = v >>> 8; this[o + 1] = v; return o + 2; }
  writeUInt32LE(v, o) { o = o || 0; this[o] = v; this[o + 1] = v >>> 8; this[o + 2] = v >>> 16; this[o + 3] = v >>> 24; return o + 4; }
  writeUInt32BE(v, o) { o = o || 0; this[o] = v >>> 24; this[o + 1] = v >>> 16; this[o + 2] = v >>> 8; this[o + 3] = v; return o + 4; }
}
Buffer.prototype.readUint8 = Buffer.prototype.readUInt8;
Buffer.prototype.readUint32LE = Buffer.prototype.readUInt32LE;
Buffer.prototype.readUint32BE = Buffer.prototype.readUInt32BE;
Buffer.poolSize = 8192;

function toBuffer(u8) { return new Buffer(u8.buffer, u8.byteOffset, u8.length); }

export const kMaxLength = 0x7fffffff;
export const constants = { MAX_LENGTH: kMaxLength, MAX_STRING_LENGTH: 0x1fffffe8 };
export default { Buffer, kMaxLength, constants };
