// "WMPX" pictures: what the Wii reads and writes. "WMPX", width, height (16 bits), then RGB565, big-endian.
import { encodePng } from './png.ts';

export type Picture = { w: number; h: number; rgb: Float32Array };

export function readPx(b: Buffer): Picture | null {
  if (b.length < 8 || b.toString('latin1', 0, 4) !== 'WMPX') return null;
  const w = b.readUInt16BE(4), h = b.readUInt16BE(6);
  if (!w || !h || b.length < 8 + w * h * 2) return null;
  const rgb = new Float32Array(w * h * 3);
  for (let i = 0; i < w * h; i++) {
    const v = b.readUInt16BE(8 + i * 2);
    rgb[i * 3] = ((v >> 11) * 255) / 31; rgb[i * 3 + 1] = (((v >> 5) & 63) * 255) / 63; rgb[i * 3 + 2] = ((v & 31) * 255) / 31;
  }
  return { w, h, rgb };
}

/** Cuts a box out of a picture and gives it a new size, each pixel the average of what it covers. */
export function resize(p: Picture, w: number, h: number, x0 = 0, y0 = 0, cw = p.w, ch = p.h): Picture {
  const rgb = new Float32Array(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const ax = x0 + (x * cw) / w, bx = x0 + ((x + 1) * cw) / w, ay = y0 + (y * ch) / h, by = y0 + ((y + 1) * ch) / h;
    let r = 0, g = 0, b = 0, t = 0;
    for (let sy = Math.floor(ay); sy < by && sy < p.h; sy++) for (let sx = Math.floor(ax); sx < bx && sx < p.w; sx++) {
      const k = (Math.min(bx, sx + 1) - Math.max(ax, sx)) * (Math.min(by, sy + 1) - Math.max(ay, sy)), i = (sy * p.w + sx) * 3;
      if (k <= 0) continue;
      r += p.rgb[i] * k; g += p.rgb[i + 1] * k; b += p.rgb[i + 2] * k; t += k;
    }
    const o = (y * w + x) * 3;
    rgb[o] = r / t; rgb[o + 1] = g / t; rgb[o + 2] = b / t;
  }
  return { w, h, rgb };
}

export function writePx(p: Picture) {
  const b = Buffer.alloc(8 + p.w * p.h * 2);
  b.write('WMPX', 'latin1'); b.writeUInt16BE(p.w, 4); b.writeUInt16BE(p.h, 6);
  const DITHER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
  for (let y = 0; y < p.h; y++) for (let x = 0; x < p.w; x++) {
    const i = (y * p.w + x) * 3, d = (DITHER[(y & 3) * 4 + (x & 3)] + 0.5) / 16;
    const q = (v: number, max: number) => Math.min(max, Math.floor((v / 255) * max + d));
    b.writeUInt16BE((q(p.rgb[i], 31) << 11) | (q(p.rgb[i + 1], 63) << 5) | q(p.rgb[i + 2], 31), 8 + (y * p.w + x) * 2);
  }
  return b;
}

export const toPng = (p: Picture) => encodePng(p.w, p.h, Uint8Array.from(p.rgb, (v) => Math.max(0, Math.min(255, Math.round(v)))), 3);
/** As seen on a wide TV. */
export const tvPng = (p: Picture) => {
  const w = 854, rgb = new Float32Array(w * p.h * 3);
  for (let y = 0; y < p.h; y++) for (let x = 0; x < w; x++) {
    const fx = Math.max(0, Math.min(p.w - 1.001, ((x + 0.5) * p.w) / w - 0.5)), a = Math.floor(fx), t = fx - a;
    for (let k = 0; k < 3; k++) rgb[(y * w + x) * 3 + k] = p.rgb[(y * p.w + a) * 3 + k] * (1 - t) + p.rgb[(y * p.w + a + 1) * 3 + k] * t;
  }
  return toPng({ w, h: p.h, rgb });
};
export const previewPx = (p: Picture) => writePx(resize(p, 208, 156));
/** The box: 240 x 336 on screen, which is 180 TV pixels across, from the middle of a picture of the game.
 *  The top is left out: that is where games write their score, and where the box has its title. */
export const coverPx = (p: Picture) => {
  const top = Math.round(p.h * 0.2), ch = p.h - top, cw = (((ch * 240) / 336) * p.w) / 854;
  return writePx(resize(p, 180, 336, (p.w - cw) / 2, top, cw, ch));
};
/** How much there is to see: 0 for a single flat colour. */
export function detail(p: Picture) {
  const s = resize(p, 64, 48);
  let sum = 0;
  for (let y = 0; y < 47; y++) for (let x = 0; x < 63; x++) for (let k = 0; k < 3; k++) {
    const i = (y * 64 + x) * 3 + k;
    sum += Math.min(40, Math.abs(s.rgb[i] - s.rgb[i + 3])) + Math.min(40, Math.abs(s.rgb[i] - s.rgb[i + 192]));
  }
  return sum / (47 * 63 * 6);
}
