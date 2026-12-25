#!/usr/bin/env node
// Turns the baked pictures (wii/art) into what the Wii reads fast:
//   wii/build/data/<screen>.scr   textures in the GPU's own tiled formats
//   wii/build/data/lettres.bin    every size of letter for the app
//   wii/build/gen/lettres_jeu.bin the two sizes that ship inside each game
//   wii/build/gen/ecrans.h        where everything goes
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodePng } from '../server/src/png.ts';

const racine = join(dirname(fileURLToPath(import.meta.url)), '..'), art = join(racine, 'wii/art');
const data = join(racine, 'wii/build/data'), gen = join(racine, 'wii/build/gen');
mkdirSync(data, { recursive: true });
mkdirSync(gen, { recursive: true });
const plan = JSON.parse(readFileSync(join(art, 'ecrans.json'), 'utf8'));
const lire = (...p) => decodePng(readFileSync(join(art, ...p)));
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
function i8(w, h, gris) {
  const out = Buffer.alloc(w * h);
  let o = 0;
  for (let by = 0; by < h; by += 4) for (let bx = 0; bx < w; bx += 8) for (let y = by; y < by + 4; y++) for (let x = bx; x < bx + 8; x++) out[o++] = gris[y * w + x];
  return out;
}
/** Transparent pixels take the colour of their neighbours: no dark fringe once filtered. */
function saigner({ w, h, rgba }) {
  for (let tour = 0; tour < 2; tour++) {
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
const aligne = (n) => (n + 31) & ~31;

/** A pack: "WMSC", count, then {w, h, format, x, y, offset} and the textures. */
function paquet(images) {
  let at = aligne(8 + images.length * 16);
  const tete = Buffer.alloc(at);
  tete.write('WMSC', 0, 'latin1');
  tete.writeUInt32BE(images.length, 4);
  const corps = [tete];
  images.forEach(({ w, h, x, y, fmt, tex }, i) => {
    const o = 8 + i * 16;
    [w, h].forEach((v, k) => tete.writeUInt16BE(v, o + k * 2));
    [x, y].forEach((v, k) => tete.writeInt16BE(v, o + 4 + k * 2));
    tete.writeUInt32BE(fmt, o + 8);
    tete.writeUInt32BE(at, o + 12);
    corps.push(tex);
    at += tex.length;
  });
  return Buffer.concat(corps);
}

const ETATS = ['', 'vise', 'choisi', 'choisi+vise', 'eteint'];
const h = ['// Written by tools/pack.mjs from design/ecrans.mjs. Do not edit.', '#pragma once', ''];
const noms = Object.keys(plan.ecrans), maj = (s) => s.toUpperCase().replace(/[^A-Z0-9]/g, '_');
h.push(`enum { ${noms.map((n) => 'S_' + maj(n)).join(', ')}, S_COUNT };`, '');
const police = (t) => {
  const i = plan.lettres.findIndex((l) => l.corps === t.taille && l.gras === t.gras);
  if (i < 0) throw new Error(`no letters for ${t.nom}: ${t.taille}/${t.gras}`);
  return i;
};
h.push(`enum { ${plan.lettres.map((l) => `F${l.corps}_${l.gras}`).join(', ')}, F_COUNT };`, '');
let total = 0;
const f1 = (v) => (+v).toFixed(2).replace(/\.?0+$/, '') + (Number.isInteger(+(+v).toFixed(2)) ? '.f' : 'f');
const tables = { P: [], T: [], Z: [] };
for (const [nom, e] of Object.entries(plan.ecrans)) {
  const images = [], N = maj(nom);
  if (e.fond) { const im = lire(nom, 'fond.png'); images.push({ w: im.w, h: im.h, x: 0, y: 0, fmt: RGB565, tex: rgb565(im) }); }
  const lignes = [];
  for (const p of e.pieces) {
    const idx = ETATS.map(() => -1);
    for (const s of p.etats) {
      const im = lire(nom, s.fichier + '.png');
      saigner(im);
      idx[ETATS.indexOf(s.etat)] = images.length;
      images.push({ w: im.w, h: im.h, x: s.x, y: s.y, fmt: RGBA8, tex: rgba8(im) });
    }
    lignes.push(`{{${p.boite.map(f1).join(',')}},{${idx.join(',')}}}`);
  }
  const scr = paquet(images);
  writeFileSync(join(data, nom + '.scr'), scr);
  total += scr.length;
  if (e.pieces.length) h.push(`enum { ${e.pieces.map((p) => `P_${N}_${maj(p.nom)}`).join(', ')}, P_${N}_COUNT };`, `static const PieceDef PIECES_${N}[] = { ${lignes.join(', ')} };`);
  if (e.textes.length) h.push(`enum { ${e.textes.map((t) => `T_${N}_${maj(t.nom)}`).join(', ')} };`, `static const TextDef TEXTS_${N}[] = { ${e.textes.map((t) => `{{${t.boite.map(f1).join(',')}},${police(t)},0x${t.couleur.slice(1)}ff,${f1(t.ligne)},${f1(t.espace)},${{ left: 0, center: 1, right: 2 }[t.sens]},${+t.milieu},${+t.nowrap}}`).join(', ')} };`);
  if (e.zones.length) h.push(`enum { ${e.zones.map((z) => `Z_${N}_${maj(z.nom)}`).join(', ')} };`, `static const RectF ZONES_${N}[] = { ${e.zones.map((z) => `{${z.boite.map(f1).join(',')}}`).join(', ')} };`);
  tables.P.push(e.pieces.length ? `{PIECES_${N}, P_${N}_COUNT}` : '{0, 0}');
  h.push('');
}
h.push(`static const char *const SCREEN_FILES[S_COUNT] = { ${noms.map((n) => JSON.stringify(n)).join(', ')} };`);
h.push(`static const struct { const PieceDef *p; int n; } SCREEN_PIECES[S_COUNT] = { ${tables.P.join(', ')} };`, '');
writeFileSync(join(gen, 'ecrans.h'), h.join('\n'));

/** "WMLT", count, then per font a 32-byte header; 12-byte glyphs {code, x, y, advance*64, w, h, dx, dy}. */
function lettres(liste) {
  const G = 12, tetes = aligne(8 + liste.length * 32);
  let at = tetes;
  const tete = Buffer.alloc(tetes), corps = [tete];
  tete.write('WMLT', 0, 'latin1');
  tete.writeUInt32BE(liste.length, 4);
  liste.forEach((l, i) => {
    const im = lire('lettres', `${l.corps}-${l.gras}.png`), gris = new Uint8Array(im.w * im.h).map((_, k) => im.rgba[k * 4]);
    const gl = Buffer.alloc(aligne(l.glyphes.length * G));
    l.glyphes.sort((a, b) => a[0] - b[0]).forEach(([code, x, y, w, hh, dx, dy, av], k) => {
      const o = k * G;
      gl.writeUInt16BE(code, o); gl.writeUInt16BE(x, o + 2); gl.writeUInt16BE(y, o + 4);
      gl.writeUInt16BE(Math.round(av * 64), o + 6);
      gl[o + 8] = w; gl[o + 9] = hh; gl.writeInt8(dx, o + 10); gl.writeInt8(dy, o + 11);
    });
    const o = 8 + i * 32, tex = i8(im.w, im.h, gris);
    [l.corps, l.gras, Math.round(l.haut * 64), Math.round(l.bas * 64), Math.round(l.espace * 64), im.w, im.h, l.glyphes.length].forEach((v, k) => tete.writeUInt16BE(v, o + k * 2));
    tete.writeUInt32BE(at, o + 16);
    tete.writeUInt32BE(at + gl.length, o + 20);
    corps.push(gl, tex);
    at += gl.length + tex.length;
  });
  return Buffer.concat(corps);
}
const toutes = lettres(plan.lettres);
writeFileSync(join(data, 'lettres.bin'), toutes);
writeFileSync(join(gen, 'lettres_jeu.bin'), lettres(plan.lettres.filter((l) => l.gras === 800 && (l.corps === 20 || l.corps === 40))));
console.log(`${noms.length} screens, ${(total / 1e6).toFixed(1)} MB of textures, ${(toutes.length / 1e3).toFixed(0)} kB of letters`);
