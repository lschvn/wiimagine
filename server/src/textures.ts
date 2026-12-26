// Turns the colours of GX textures in place, inside TPL and BRRES files, U8 archives and Yaz0 packing.
export type Look = { hue: number; saturation: number; light: number };

/** Yaz0, both ways. The way back stores everything as is: correct, only a little bigger. */
export function unyaz(b: Buffer): Buffer | null {
  if (b.toString('latin1', 0, 4) !== 'Yaz0') return null;
  const n = b.readUInt32BE(4), out = Buffer.alloc(n);
  if (n > 20_000_000) return null;
  let i = 16, o = 0;
  while (o < n && i < b.length) {
    const code = b[i++];
    for (let k = 7; k >= 0 && o < n; k--) {
      if ((code >> k) & 1) { out[o++] = b[i++]; continue; }
      const v = (b[i] << 8) | b[i + 1];
      i += 2;
      const len = v >> 12 ? (v >> 12) + 2 : b[i++] + 18, from = o - (v & 0xfff) - 1;
      if (from < 0) return null;
      for (let q = 0; q < len && o < n; q++, o++) out[o] = out[from + q];
    }
  }
  return o === n ? out : null;
}
export function yaz(b: Buffer): Buffer {
  const head = Buffer.alloc(16);
  head.write('Yaz0', 'latin1'); head.writeUInt32BE(b.length, 4);
  const parts: Buffer[] = [head];
  for (let i = 0; i < b.length; i += 8) parts.push(Buffer.from([255]), b.subarray(i, i + 8));
  return Buffer.concat(parts);
}

function turner({ hue, saturation, light }: Look) {
  // The usual rotation around the grey axis, with saturation and light folded in.
  const c = Math.cos((hue * Math.PI) / 180), s = Math.sin((hue * Math.PI) / 180), L = [0.213, 0.715, 0.072];
  const m = [
    [L[0] + c * (1 - L[0]) - s * L[0], L[1] - c * L[1] - s * L[1], L[2] - c * L[2] + s * (1 - L[2])],
    [L[0] - c * L[0] + s * 0.143, L[1] + c * (1 - L[1]) + s * 0.14, L[2] - c * L[2] - s * 0.283],
    [L[0] - c * L[0] - s * (1 - L[0]), L[1] - c * L[1] + s * L[1], L[2] + c * (1 - L[2]) + s * L[2]],
  ];
  return (r: number, g: number, b: number): [number, number, number] => {
    const t = m.map((k) => k[0] * r + k[1] * g + k[2] * b), y = L[0] * t[0] + L[1] * t[1] + L[2] * t[2];
    return t.map((v) => Math.max(0, Math.min(255, Math.round((y + (v - y) * saturation) * light)))) as [number, number, number];
  };
}
type Turn = ReturnType<typeof turner>;

const five = (v: number) => (v << 3) | (v >> 2), six = (v: number) => (v << 2) | (v >> 4), four = (v: number) => v * 17;
function rgb565(v: number, t: Turn) {
  const [r, g, b] = t(five(v >> 11), six((v >> 5) & 63), five(v & 31));
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}
function rgb5a3(v: number, t: Turn) {
  if (v & 0x8000) {
    const [r, g, b] = t(five((v >> 10) & 31), five((v >> 5) & 31), five(v & 31));
    return 0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
  }
  const [r, g, b] = t(four((v >> 8) & 15), four((v >> 4) & 15), four(v & 15));
  return (v & 0x7000) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4);
}

/** Bytes of a w x h image in a GX format, all its smaller copies included. */
function bytes(format: number, w: number, h: number, levels = 1) {
  const SHAPE: Record<number, [number, number, number]> = { 4: [4, 4, 32], 5: [4, 4, 32], 6: [4, 4, 64], 14: [8, 8, 32] };
  const s = SHAPE[format];
  if (!s) return 0;
  let n = 0;
  for (let i = 0; i < levels; i++) {
    n += Math.ceil(w / s[0]) * Math.ceil(h / s[1]) * s[2];
    w = Math.max(1, w >> 1); h = Math.max(1, h >> 1);
  }
  return n;
}

function image(b: Buffer, at: number, format: number, n: number, t: Turn) {
  if (at < 0 || at + n > b.length || !n) return false;
  if (format === 4 || format === 5) {
    const f = format === 4 ? rgb565 : rgb5a3;
    for (let i = at; i + 1 < at + n; i += 2) b.writeUInt16BE(f(b.readUInt16BE(i), t), i);
  } else if (format === 6) {
    for (let i = at; i + 63 < at + n; i += 64) for (let k = 0; k < 16; k++) {
      const [r, g, u] = t(b[i + k * 2 + 1], b[i + 32 + k * 2], b[i + 33 + k * 2]);
      b[i + k * 2 + 1] = r; b[i + 32 + k * 2] = g; b[i + 33 + k * 2] = u;
    }
  } else if (format === 14) {
    for (let i = at; i + 7 < at + n; i += 8) {
      const a = b.readUInt16BE(i), c = b.readUInt16BE(i + 2);
      let x = rgb565(a, t), y = rgb565(c, t), bits = b.readUInt32BE(i + 4);
      // Which of the two is larger tells whether the block has a hole: that must not change.
      if (a > c ? x <= y : x > y) {
        if (x === y) { if (y > 0) y--; else x++; } else {
          [x, y] = [y, x];
          let flipped = 0;
          for (let k = 0; k < 16; k++) {
            const v = (bits >>> (k * 2)) & 3, w = v < 2 ? v ^ 1 : a > c ? v ^ 1 : v;
            flipped = (flipped | (w << (k * 2))) >>> 0;
          }
          bits = flipped;
        }
      }
      b.writeUInt16BE(x, i); b.writeUInt16BE(y, i + 2); b.writeUInt32BE(bits, i + 4);
    }
  } else return false;
  return true;
}
function palette(b: Buffer, at: number, count: number, format: number, t: Turn) {
  if ((format !== 1 && format !== 2) || at < 0 || at + count * 2 > b.length) return false;
  for (let i = 0; i < count; i++) b.writeUInt16BE((format === 1 ? rgb565 : rgb5a3)(b.readUInt16BE(at + i * 2), t), at + i * 2);
  return true;
}

/** Paints what it recognises. Returns the new file, or null when there was nothing to paint. */
export function recolour(file: Buffer, look: Look): Buffer | null {
  const packed = file.toString('latin1', 0, 4) === 'Yaz0', plainFile = packed ? unyaz(file) : Buffer.from(file);
  if (!plainFile) return null;
  const b = Buffer.from(plainFile), t = turner(look);
  let done = 0;
  try {
    // BRRES pieces, wherever they are (alone or inside an archive): "TEX0" and "PLT0" sections.
    for (let i = b.indexOf('TEX0', 0, 'latin1'); i >= 0; i = b.indexOf('TEX0', i + 4, 'latin1')) {
      if (i + 0x40 > b.length || b.readUInt32BE(i + 4) > b.length - i) continue;
      const w = b.readUInt16BE(i + 0x1c), h = b.readUInt16BE(i + 0x1e), f = b.readUInt32BE(i + 0x20), levels = b.readUInt32BE(i + 0x24);
      if (w && h && w <= 1024 && h <= 1024 && levels <= 11) done += +image(b, i + b.readUInt32BE(i + 0x10), f, bytes(f, w, h, levels || 1), t);
    }
    for (let i = b.indexOf('PLT0', 0, 'latin1'); i >= 0; i = b.indexOf('PLT0', i + 4, 'latin1')) {
      if (i + 0x20 > b.length || b.readUInt32BE(i + 4) > b.length - i) continue;
      done += +palette(b, i + b.readUInt32BE(i + 0x10), b.readUInt16BE(i + 0x1c), b.readUInt32BE(i + 0x18), t);
    }
    // TPL files, the same way.
    const mark = Buffer.from([0, 0x20, 0xaf, 0x30]);
    for (let i = b.indexOf(mark); i >= 0; i = b.indexOf(mark, i + 4)) {
      const n = b.readUInt32BE(i + 4), list = i + b.readUInt32BE(i + 8);
      if (n > 256 || list + n * 8 > b.length) continue;
      const seen = new Set<number>();
      for (let k = 0; k < n; k++) {
        const img = i + b.readUInt32BE(list + k * 8), pal = b.readUInt32BE(list + k * 8 + 4);
        const h = b.readUInt16BE(img), w = b.readUInt16BE(img + 2), f = b.readUInt32BE(img + 4), at = i + b.readUInt32BE(img + 8);
        if (!seen.has(at)) { seen.add(at); done += +image(b, at, f, bytes(f, w, h), t); }
        if (pal) {
          const p = i + pal, pd = i + b.readUInt32BE(p + 8);
          if (!seen.has(pd)) { seen.add(pd); done += +palette(b, pd, b.readUInt16BE(p), b.readUInt32BE(p + 4), t); }
        }
      }
    }
  } catch { return null; } // an odd file is left alone
  return done ? (packed ? yaz(b) : b) : null;
}
