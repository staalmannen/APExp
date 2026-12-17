// node:string_decoder -- utf8 (holding back a split character between
// writes), plus the single-byte encodings through Buffer.  Pure JS.
import { Buffer } from "./buffer.js";

export class StringDecoder {
  constructor(enc) {
    this.encoding = String(enc || "utf8").toLowerCase().replace("-", "");
    this.pending = new Uint8Array(0);
  }
  write(buf) {
    if (typeof buf === "string") return buf;
    let bytes = buf;
    if (this.pending.length) {
      bytes = new Uint8Array(this.pending.length + buf.length);
      bytes.set(this.pending); bytes.set(buf, this.pending.length);
    }
    if (this.encoding !== "utf8") { this.pending = new Uint8Array(0); return Buffer.from(bytes).toString(this.encoding); }
    // Find where a trailing incomplete sequence starts, if any.
    let cut = bytes.length;
    for (let i = Math.max(0, bytes.length - 3); i < bytes.length; i++) {
      const b = bytes[i];
      const need = b >= 0xf0 ? 4 : b >= 0xe0 ? 3 : b >= 0xc0 ? 2 : 0;
      if (need && i + need > bytes.length) { cut = i; break; }
    }
    this.pending = bytes.slice(cut);
    return Buffer.from(bytes.subarray(0, cut)).toString("utf8");
  }
  end(buf) {
    let s = buf ? this.write(buf) : "";
    if (this.pending.length) { s += Buffer.from(this.pending).toString("utf8"); this.pending = new Uint8Array(0); }
    return s;
  }
}
export default { StringDecoder };
