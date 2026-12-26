#!/usr/bin/env node
// Turns the baked pictures (wii/art) into what the Wii reads fast:
//   wii/build/data/<screen>.scr   textures in the GPU's own tiled formats
//   wii/build/data/letters.bin    every size of letter for the app
//   wii/build/gen/letters_game.bin the two sizes that ship inside each game
//   wii/build/gen/screens.h        where everything goes
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodePng } from '../server/src/png.ts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..'), art = join(root, 'wii/art');
const data = join(root, 'wii/build/data'), gen = join(root, 'wii/build/gen');
mkdirSync(data, { recursive: true });
mkdirSync(gen, { recursive: true });
const plan = JSON.parse(readFileSync(join(art, 'screens.json'), 'utf8'));
const load = (...p) => decodePng(readFileSync(join(art, ...p)));
const RGB565 = 4, RGBA8 = 6, I8 = 1;

const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5].map((v) => (v + .5) / 16 - .5);
export function rgb565({ w, h, rgba }) {
  const W = (w + 3) & ~3, H = (h + 3) & ~3, out = Buffer.alloc(W * H * 2);
  let o = 0;
  const q = (v, n, d) => Math.max(0, Math.min(n, Math.round(v / 255 * n + d)));
  for (let by = 0; by < H; by += 4) for (let bx = 0; bx < W; bx += 4) for (let y = by; y < by + 4; y++) for (let x = bx; x < bx + 4; x++, o += 2) {
    const k = (Math.min(y, h - 1) * w + Math.min(x, w - 1)) * 4, d = BAYER[(y & 3) * 4 + (x & 3)] * .9;
    out.writeUInt16BE((q(rgba[k], 31, d) << 11) | (q(rgba[k + 1], 63, d) << 5) | q(rgba[k + 2], 31, d), o);
  }
  return out;
}
function rgba8({ w, h, rgba }) {
  const W = (w + 3) & ~3, H = (h + 3) & ~3, out = Buffer.alloc(W * H * 4);
  let o = 0;
  for (let by = 0; by < H; by += 4) for (let bx = 0; bx < W; bx += 4, o += 64) for (let j = 0; j < 4; j++) for (let i = 0; i < 4; i++) {
    const x = bx + i, y = by + j, n = j * 4 + i;
    // Outside the picture: no alpha, but the nearest colour, so that filtering stays clean.
    const k = (Math.min(y, h - 1) * w + Math.min(x, w - 1)) * 4;
    out[o + n * 2] = x < w && y < h ? rgba[k + 3] : 0;
    out[o + n * 2 + 1] = rgba[k];
    out[o + 32 + n * 2] = rgba[k + 1];
    out[o + 33 + n * 2] = rgba[k + 2];
  }
  return out;
}
function i8(w, h, grey) {
  const out = Buffer.alloc(w * h);
  let o = 0;
  for (let by = 0; by < h; by += 4) for (let bx = 0; bx < w; bx += 8) for (let y = by; y < by + 4; y++) for (let x = bx; x < bx + 8; x++) out[o++] = grey[y * w + x];
  return out;
}
/** Transparent pixels take the colour of their neighbours: no dark fringe once filtered. */
function bleed({ w, h, rgba }) {
  for (let pass = 0; pass < 2; pass++) {
    const src = rgba.slice();
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      const k = (y * w + x) * 4;
      if (src[k + 3] || src[k] || src[k + 1] || src[k + 2]) continue;
      let r = 0, g = 0, b = 0, n = 0;
      for (const [i, j] of [[-1, 0], [1, 0], [0, -1], [0, 1]]) {
        const X = x + i, Y = y + j;
        if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
        const m = (Y * w + X) * 4;
        if (src[m + 3] || src[m] || src[m + 1] || src[m + 2]) { r += src[m]; g += src[m + 1]; b += src[m + 2]; n++; }
      }
      if (n) { rgba[k] = r / n; rgba[k + 1] = g / n; rgba[k + 2] = b / n; }
    }
  }
}
const align = (n) => (n + 31) & ~31;

/** A pack: "WMSC", count, then {w, h, format, x, y, offset} and the textures. */
function bundle(images) {
  let at = align(8 + images.length * 16);
  const head = Buffer.alloc(at);
  head.write('WMSC', 0, 'latin1');
  head.writeUInt32BE(images.length, 4);
  const parts = [head];
  images.forEach(({ w, h, x, y, fmt, tex }, i) => {
    const o = 8 + i * 16;
    [w, h].forEach((v, k) => head.writeUInt16BE(v, o + k * 2));
    [x, y].forEach((v, k) => head.writeInt16BE(v, o + 4 + k * 2));
    head.writeUInt32BE(fmt, o + 8);
    head.writeUInt32BE(at, o + 12);
    parts.push(tex);
    at += tex.length;
  });
  return Buffer.concat(parts);
}

const STATES = ['', 'focus', 'on', 'on+focus', 'off'];
const h = ['// Written by tools/pack.mjs from design/screens.mjs. Do not edit.', '#pragma once', ''];
const names = Object.keys(plan.screens), upper = (s) => s.toUpperCase().replace(/[^A-Z0-9]/g, '_');
h.push(`enum { ${names.map((n) => 'S_' + upper(n)).join(', ')}, S_COUNT };`, '');
const font = (t) => {
  const i = plan.letters.findIndex((l) => l.size === t.size && l.weight === t.weight);
  if (i < 0) throw new Error(`no letters for ${t.name}: ${t.size}/${t.weight}`);
  return i;
};
h.push(`enum { ${plan.letters.map((l) => `F${l.size}_${l.weight}`).join(', ')}, F_COUNT };`, '');
let total = 0;
const f1 = (v) => (+v).toFixed(2).replace(/\.?0+$/, '') + (Number.isInteger(+(+v).toFixed(2)) ? '.f' : 'f');
const tables = { P: [], T: [], Z: [] };
for (const [name, e] of Object.entries(plan.screens)) {
  const images = [], N = upper(name);
  if (e.background) { const im = load(name, 'background.png'); images.push({ w: im.w, h: im.h, x: 0, y: 0, fmt: RGB565, tex: rgb565(im) }); }
  const rows = [];
  for (const p of e.pieces) {
    const idx = STATES.map(() => -1);
    for (const s of p.states) {
      const im = load(name, s.file + '.png');
      bleed(im);
      idx[STATES.indexOf(s.state)] = images.length;
      images.push({ w: im.w, h: im.h, x: s.x, y: s.y, fmt: RGBA8, tex: rgba8(im) });
    }
    rows.push(`{{${p.box.map(f1).join(',')}},{${idx.join(',')}}}`);
  }
  const scr = bundle(images);
  writeFileSync(join(data, name + '.scr'), scr);
  total += scr.length;
  if (e.pieces.length) h.push(`enum { ${e.pieces.map((p) => `P_${N}_${upper(p.name)}`).join(', ')}, P_${N}_COUNT };`, `static const PieceDef PIECES_${N}[] = { ${rows.join(', ')} };`);
  if (e.texts.length) h.push(`enum { ${e.texts.map((t) => `T_${N}_${upper(t.name)}`).join(', ')} };`, `static const TextDef TEXTS_${N}[] = { ${e.texts.map((t) => `{{${t.box.map(f1).join(',')}},${font(t)},0x${t.colour.slice(1)}ff,${f1(t.line)},${f1(t.space)},${{ left: 0, center: 1, right: 2 }[t.align]},${+t.middle},${+t.nowrap}}`).join(', ')} };`);
  if (e.zones.length) h.push(`enum { ${e.zones.map((z) => `Z_${N}_${upper(z.name)}`).join(', ')} };`, `static const RectF ZONES_${N}[] = { ${e.zones.map((z) => `{${z.box.map(f1).join(',')}}`).join(', ')} };`);
  tables.P.push(e.pieces.length ? `{PIECES_${N}, P_${N}_COUNT}` : '{0, 0}');
  h.push('');
}
h.push(`static const char *const SCREEN_FILES[S_COUNT] = { ${names.map((n) => JSON.stringify(n)).join(', ')} };`);
h.push(`static const struct { const PieceDef *p; int n; } SCREEN_PIECES[S_COUNT] = { ${tables.P.join(', ')} };`, '');
writeFileSync(join(gen, 'screens.h'), h.join('\n'));

/** "WMLT", count, then per font a 32-byte header; 12-byte glyphs {code, x, y, advance*64, w, h, dx, dy}. */
function letters(list) {
  const G = 12, start = align(8 + list.length * 32);
  let at = start;
  const head = Buffer.alloc(start), parts = [head];
  head.write('WMLT', 0, 'latin1');
  head.writeUInt32BE(list.length, 4);
  list.forEach((l, i) => {
    const im = load('letters', `${l.size}-${l.weight}.png`), grey = new Uint8Array(im.w * im.h).map((_, k) => im.rgba[k * 4]);
    const gl = Buffer.alloc(align(l.glyphs.length * G));
    l.glyphs.sort((a, b) => a[0] - b[0]).forEach(([code, x, y, w, hh, dx, dy, av], k) => {
      const o = k * G;
      gl.writeUInt16BE(code, o); gl.writeUInt16BE(x, o + 2); gl.writeUInt16BE(y, o + 4);
      gl.writeUInt16BE(Math.round(av * 64), o + 6);
      gl[o + 8] = w; gl[o + 9] = hh; gl.writeInt8(dx, o + 10); gl.writeInt8(dy, o + 11);
    });
    const o = 8 + i * 32, tex = i8(im.w, im.h, grey);
    [l.size, l.weight, Math.round(l.up * 64), Math.round(l.down * 64), Math.round(l.space * 64), im.w, im.h, l.glyphs.length].forEach((v, k) => head.writeUInt16BE(v, o + k * 2));
    head.writeUInt32BE(at, o + 16);
    head.writeUInt32BE(at + gl.length, o + 20);
    parts.push(gl, tex);
    at += gl.length + tex.length;
  });
  return Buffer.concat(parts);
}
const all = letters(plan.letters);
writeFileSync(join(data, 'letters.bin'), all);
writeFileSync(join(gen, 'letters_game.bin'), letters(plan.letters.filter((l) => l.weight === 800 && (l.size === 20 || l.size === 40))));
console.log(`${names.length} screens, ${(total / 1e6).toFixed(1)} MB of textures, ${(all.length / 1e3).toFixed(0)} kB of letters`);
