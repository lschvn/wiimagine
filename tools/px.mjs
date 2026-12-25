#!/usr/bin/env node
// Turns the pictures a test run leaves (.px) into PNG, stretched to the shape of a wide TV.
//   node tools/px.mjs out.png in.px [in.px ...]      side by side, two per row
import { readFileSync, writeFileSync } from 'node:fs';
import { encodePng } from '../server/src/png.ts';
const [, , out, ...files] = process.argv, W = 854, H = 480, cols = Math.min(2, files.length), rows = Math.ceil(files.length / cols), gap = 6;
const w = cols * W + (cols - 1) * gap, h = rows * H + (rows - 1) * gap, px = new Uint8Array(w * h * 3).fill(24);
files.forEach((f, i) => {
  const b = readFileSync(f), sw = b.readUInt16BE(4), sh = b.readUInt16BE(6), ox = (i % cols) * (W + gap), oy = Math.floor(i / cols) * (H + gap);
  const at = (x, y) => { const v = b.readUInt16BE(8 + (y * sw + x) * 2); return [(v >> 11) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31]; };
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const fx = Math.max(0, Math.min(sw - 1.001, (x + .5) * sw / W - .5)), x0 = Math.floor(fx), t = fx - x0, sy = Math.min(sh - 1, Math.floor(y * sh / H));
    const a = at(x0, sy), c = at(x0 + 1, sy);
    for (let k = 0; k < 3; k++) px[((oy + y) * w + ox + x) * 3 + k] = a[k] * (1 - t) + c[k] * t + .5;
  }
});
writeFileSync(out, encodePng(w, h, px, 3));
