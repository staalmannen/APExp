// Pure-JS DEFLATE decoder (RFC 1951) and gzip unwrapper (RFC 1952) for
// engines with no zlib (QuickJS). Decode only; npm tarballs are .tgz.
//
// Every malformed input throws rather than returning a short buffer:
// a truncated tarball that inflated "successfully" would reach parseTar
// as a different archive.

const LEN_BASE = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
  35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258];
const LEN_EXTRA = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
  3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0];
const DIST_BASE = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
  257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577];
const DIST_EXTRA = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
  7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13];
const CLEN_ORDER = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15];

/** Canonical Huffman table: counts per length and symbols sorted by code. */
function buildTable(lengths, n) {
  const counts = new Uint16Array(16);
  for (let i = 0; i < n; i++) counts[lengths[i]]++;
  counts[0] = 0;
  // Over-subscribed sets are invalid; incomplete ones are allowed only
  // for the degenerate one-code distance tree, which decode() tolerates.
  let left = 1;
  for (let len = 1; len < 16; len++) {
    left = (left << 1) - counts[len];
    if (left < 0) throw new Error("inflate: over-subscribed Huffman code");
  }
  const offs = new Uint16Array(16);
  for (let len = 1; len < 15; len++) offs[len + 1] = offs[len] + counts[len];
  const symbols = new Uint16Array(n);
  for (let i = 0; i < n; i++) if (lengths[i]) symbols[offs[lengths[i]]++] = i;
  return { counts, symbols };
}

let FIXED_LIT = null, FIXED_DIST = null;
function fixedTables() {
  if (!FIXED_LIT) {
    const l = new Uint8Array(288);
    for (let i = 0; i < 144; i++) l[i] = 8;
    for (let i = 144; i < 256; i++) l[i] = 9;
    for (let i = 256; i < 280; i++) l[i] = 7;
    for (let i = 280; i < 288; i++) l[i] = 8;
    FIXED_LIT = buildTable(l, 288);
    const d = new Uint8Array(30).fill(5);
    FIXED_DIST = buildTable(d, 30);
  }
}

/**
 * Inflate a raw DEFLATE stream.
 * @param {Uint8Array} src
 * @param {number} [start=0]  offset of the first byte of the stream
 * @returns {{data: Uint8Array, end: number}}  end = offset just past the stream
 */
export function inflateRaw(src, start) {
  let pos = start || 0;
  let bitBuf = 0, bitCnt = 0;
  let out = new Uint8Array(Math.max(1024, src.length * 4));
  let outLen = 0;

  function need(n) {
    while (bitCnt < n) {
      if (pos >= src.length) throw new Error("inflate: unexpected end of data");
      bitBuf |= src[pos++] << bitCnt;
      bitCnt += 8;
    }
  }
  function bits(n) {
    if (n === 0) return 0;
    need(n);
    const v = bitBuf & ((1 << n) - 1);
    bitBuf >>>= n;
    bitCnt -= n;
    return v;
  }
  function decode(t) {
    // Walk the canonical code one bit at a time (puff.c's slow decoder):
    // small, and fast enough for package-sized archives.
    let code = 0, first = 0, index = 0;
    for (let len = 1; len < 16; len++) {
      code |= bits(1);
      const count = t.counts[len];
      if (code - count < first) return t.symbols[index + (code - first)];
      index += count;
      first += count;
      first <<= 1;
      code <<= 1;
    }
    throw new Error("inflate: invalid Huffman code");
  }
  function grow(extra) {
    if (outLen + extra <= out.length) return;
    let size = out.length * 2;
    while (size < outLen + extra) size *= 2;
    const next = new Uint8Array(size);
    next.set(out.subarray(0, outLen));
    out = next;
  }

  let last = 0;
  do {
    last = bits(1);
    const type = bits(2);
    if (type === 0) {
      bitBuf = 0; bitCnt = 0;           // drop to a byte boundary
      if (pos + 4 > src.length) throw new Error("inflate: unexpected end of data");
      const len = src[pos] | (src[pos + 1] << 8);
      const nlen = src[pos + 2] | (src[pos + 3] << 8);
      pos += 4;
      if (len !== (~nlen & 0xffff)) throw new Error("inflate: stored block length mismatch");
      if (pos + len > src.length) throw new Error("inflate: unexpected end of data");
      grow(len);
      out.set(src.subarray(pos, pos + len), outLen);
      outLen += len;
      pos += len;
      continue;
    }
    let lit, dist;
    if (type === 1) {
      fixedTables();
      lit = FIXED_LIT; dist = FIXED_DIST;
    } else if (type === 2) {
      const hlit = bits(5) + 257, hdist = bits(5) + 1, hclen = bits(4) + 4;
      if (hlit > 286 || hdist > 30) throw new Error("inflate: bad table sizes");
      const cl = new Uint8Array(19);
      for (let i = 0; i < hclen; i++) cl[CLEN_ORDER[i]] = bits(3);
      const clt = buildTable(cl, 19);
      const lens = new Uint8Array(hlit + hdist);
      for (let i = 0; i < hlit + hdist;) {
        const sym = decode(clt);
        if (sym < 16) { lens[i++] = sym; continue; }
        let rep, val = 0;
        if (sym === 16) {
          if (i === 0) throw new Error("inflate: repeat with no previous length");
          val = lens[i - 1]; rep = 3 + bits(2);
        } else if (sym === 17) rep = 3 + bits(3);
        else rep = 11 + bits(7);
        if (i + rep > hlit + hdist) throw new Error("inflate: too many code lengths");
        while (rep--) lens[i++] = val;
      }
      if (lens[256] === 0) throw new Error("inflate: no end-of-block code");
      lit = buildTable(lens.subarray(0, hlit), hlit);
      dist = buildTable(lens.subarray(hlit), hdist);
    } else {
      throw new Error("inflate: invalid block type 3");
    }
    for (;;) {
      let sym = decode(lit);
      if (sym < 256) {
        grow(1);
        out[outLen++] = sym;
      } else if (sym === 256) {
        break;
      } else {
        sym -= 257;
        if (sym >= 29) throw new Error("inflate: bad length symbol");
        const len = LEN_BASE[sym] + bits(LEN_EXTRA[sym]);
        const ds = decode(dist);
        if (ds >= 30) throw new Error("inflate: bad distance symbol");
        const d = DIST_BASE[ds] + bits(DIST_EXTRA[ds]);
        if (d > outLen) throw new Error("inflate: distance too far back");
        grow(len);
        // Byte at a time: the copy may overlap itself (d < len).
        for (let k = 0; k < len; k++, outLen++) out[outLen] = out[outLen - d];
      }
    }
  } while (!last);

  return { data: out.slice(0, outLen), end: pos };
}

let CRC_TABLE = null;
export function crc32(data) {
  if (!CRC_TABLE) {
    CRC_TABLE = new Int32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      CRC_TABLE[n] = c;
    }
  }
  let c = -1;
  for (let i = 0; i < data.length; i++) c = CRC_TABLE[(c ^ data[i]) & 0xff] ^ (c >>> 8);
  return (c ^ -1) >>> 0;
}

/**
 * Decompress a gzip file. Concatenated members are joined, as gunzip does.
 * The CRC-32 and length trailer of every member are checked.
 * @param {Uint8Array} src
 * @returns {Uint8Array}
 */
export function gunzip(src) {
  const parts = [];
  let total = 0;
  let pos = 0;
  while (pos < src.length) {
    if (src.length - pos < 18) throw new Error("gunzip: truncated header");
    if (src[pos] !== 0x1f || src[pos + 1] !== 0x8b) {
      if (parts.length) break;          // trailing garbage after a member
      throw new Error("gunzip: not gzip data");
    }
    if (src[pos + 2] !== 8) throw new Error("gunzip: unknown compression method " + src[pos + 2]);
    const flg = src[pos + 3];
    let p = pos + 10;
    if (flg & 4) {                       // FEXTRA
      const xlen = src[p] | (src[p + 1] << 8);
      p += 2 + xlen;
    }
    if (flg & 8) { while (p < src.length && src[p] !== 0) p++; p++; }   // FNAME
    if (flg & 16) { while (p < src.length && src[p] !== 0) p++; p++; }  // FCOMMENT
    if (flg & 2) p += 2;                 // FHCRC
    if (p > src.length) throw new Error("gunzip: truncated header");
    const { data, end } = inflateRaw(src, p);
    if (end + 8 > src.length) throw new Error("gunzip: truncated trailer");
    const crc = (src[end] | (src[end + 1] << 8) | (src[end + 2] << 16) | (src[end + 3] << 24)) >>> 0;
    const isize = (src[end + 4] | (src[end + 5] << 8) | (src[end + 6] << 16) | (src[end + 7] << 24)) >>> 0;
    if (crc32(data) !== crc) throw new Error("gunzip: CRC mismatch");
    if ((data.length >>> 0) !== isize) throw new Error("gunzip: length mismatch");
    parts.push(data);
    total += data.length;
    pos = end + 8;
  }
  if (parts.length === 1) return parts[0];
  const out = new Uint8Array(total);
  let o = 0;
  for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}
