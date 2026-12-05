// Small PNG color quantizer (pngquant is not needed): decodes an 8-bit
// RGB/RGBA PNG, reduces it to a 256-color palette (with alpha) by median cut
// and writes an indexed PNG. CLI: bun pngq.js file.png... (in place).
const zlib = require('zlib');

function crcTable() {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
  return t;
}
const CRC = crcTable();
function crc32(buf) { let c = 0xffffffff; for (const b of buf) c = CRC[(c ^ b) & 0xff] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }

function decode(png) {
  let p = 8, w, h, ctype, idat = [];
  while (p < png.length) {
    const len = png.readUInt32BE(p), type = png.toString('ascii', p + 4, p + 8), data = png.subarray(p + 8, p + 8 + len);
    if (type === 'IHDR') { w = data.readUInt32BE(0); h = data.readUInt32BE(4); ctype = data[9]; if (data[8] !== 8 || data[12]) throw new Error('unsupported PNG'); }
    if (type === 'IDAT') idat.push(data);
    p += 12 + len;
  }
  const bpp = ctype === 6 ? 4 : ctype === 2 ? 3 : 0;
  if (!bpp) throw new Error('unsupported color type ' + ctype);
  const raw = zlib.inflateSync(Buffer.concat(idat)), stride = w * bpp;
  const out = Buffer.alloc(w * h * 4), prev = Buffer.alloc(stride), cur = Buffer.alloc(stride);
  for (let y = 0; y < h; y++) {
    const f = raw[y * (stride + 1)], line = raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1));
    for (let x = 0; x < stride; x++) {
      const a = x >= bpp ? cur[x - bpp] : 0, b = prev[x], c = x >= bpp ? prev[x - bpp] : 0;
      let v = line[x];
      if (f === 1) v += a; else if (f === 2) v += b; else if (f === 3) v += (a + b) >> 1;
      else if (f === 4) { const pp = a + b - c, pa = Math.abs(pp - a), pb = Math.abs(pp - b), pc = Math.abs(pp - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
      cur[x] = v & 255;
    }
    for (let x = 0; x < w; x++) {
      const o = (y * w + x) * 4, a = bpp === 4 ? cur[x * 4 + 3] : 255;
      for (let k = 0; k < 3; k++) out[o + k] = a ? cur[x * bpp + k] : 0; // one color for fully transparent
      out[o + 3] = a;
    }
    cur.copy(prev);
  }
  return { w, h, px: out };
}

// Median cut over a 5-bit-per-channel RGBA histogram.
function palette(px, n = 256) {
  const hist = new Map();
  for (let i = 0; i < px.length; i += 4) {
    const k = ((px[i] >> 3) << 15) | ((px[i + 1] >> 3) << 10) | ((px[i + 2] >> 3) << 5) | (px[i + 3] >> 3);
    hist.set(k, (hist.get(k) || 0) + 1);
  }
  const cols = [...hist].map(([k, c]) => [(k >> 15) & 31, (k >> 10) & 31, (k >> 5) & 31, k & 31, c]);
  let boxes = [cols];
  while (boxes.length < n) {
    let bi = -1, best = 0, ch = 0;
    boxes.forEach((b, i) => {
      if (b.length < 2) return;
      for (let c = 0; c < 4; c++) {
        let lo = 99, hi = -1, cnt = 0;
        for (const e of b) { lo = Math.min(lo, e[c]); hi = Math.max(hi, e[c]); cnt += e[4]; }
        const score = (hi - lo) * Math.sqrt(cnt);
        if (score > best) { best = score; bi = i; ch = c; }
      }
    });
    if (bi < 0) break;
    const b = boxes[bi].sort((x, y) => x[ch] - y[ch]);
    const total = b.reduce((s, e) => s + e[4], 0);
    let acc = 0, cut = 1;
    for (let i = 0; i < b.length - 1; i++) { acc += b[i][4]; if (acc >= total / 2) { cut = i + 1; break; } cut = i + 1; }
    boxes.splice(bi, 1, b.slice(0, cut), b.slice(cut));
  }
  return boxes.map(b => {
    const s = [0, 0, 0, 0]; let c = 0;
    for (const e of b) { for (let k = 0; k < 4; k++) s[k] += e[k] * e[4]; c += e[4]; }
    return s.map(v => Math.min(255, Math.round(v / c * 8.226)));
  });
}

function quantizePng(png) {
  const { w, h, px } = decode(png);
  const pal = palette(px);
  const cache = new Map(), idx = Buffer.alloc((w + 1) * h);
  for (let y = 0; y < h; y++) {
    idx[y * (w + 1)] = 0;
    for (let x = 0; x < w; x++) {
      const i = (y * w + x) * 4, k = px.readUInt32BE(i);
      let best = cache.get(k);
      if (best === undefined) {
        let bd = Infinity;
        pal.forEach((p, j) => { const d = (p[0] - px[i]) ** 2 * 2 + (p[1] - px[i + 1]) ** 2 * 4 + (p[2] - px[i + 2]) ** 2 * 3 + (p[3] - px[i + 3]) ** 2 * 6; if (d < bd) { bd = d; best = j; } });
        cache.set(k, best);
      }
      idx[y * (w + 1) + 1 + x] = best;
    }
  }
  const chunk = (type, data) => {
    const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
    const td = Buffer.concat([Buffer.from(type, 'ascii'), data]);
    const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
    return Buffer.concat([len, td, crc]);
  };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 3;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr),
    chunk('PLTE', Buffer.from(pal.flatMap(p => p.slice(0, 3)))),
    ...(pal.some(p => p[3] < 255) ? [chunk('tRNS', Buffer.from(pal.map(p => p[3])))] : []), chunk('IDAT', zlib.deflateSync(idx, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}

module.exports = { quantizePng, decode };

if (require.main === module) {
  const fs = require('fs');
  for (const f of process.argv.slice(2)) {
    const before = fs.statSync(f).size;
    fs.writeFileSync(f, quantizePng(fs.readFileSync(f)));
    console.log(f, before, '->', fs.statSync(f).size, 'bytes');
  }
}
