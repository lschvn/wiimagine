#!/usr/bin/env node
// Photographs the design (design/ecrans.mjs) for the Wii, with a local Chrome.
//
//   node tools/bake.mjs            every screen and the letters, into wii/art/
//   node tools/bake.mjs genre pret only these ones
//
// The Wii shows 640 x 480 pixels stretched to 16:9. The design is 854 x 480, so the pictures
// are taken at twice the size, then averaged down on the Wii's own pixel grid.
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';
import { ECRANS, LETTRES } from '../design/ecrans.mjs';
import { decodePng, encodePng } from '../server/src/png.ts';

const racine = join(dirname(fileURLToPath(import.meta.url)), '..'), design = join(racine, 'design'), sortie = join(racine, 'wii', 'art');
const L = 854, H = 480, W = 640, ZOOM = 2;
const chrome = [process.env.CHROME, '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser']
  .find((p) => p && existsSync(p));
if (!chrome) throw new Error('Chrome not found: set CHROME=/path/to/chrome');

const TYPES = { '.css': 'text/css', '.svg': 'image/svg+xml', '.webp': 'image/webp', '.woff2': 'font/woff2' };
const site = createServer((req, res) => {
  const p = normalize(decodeURIComponent(new URL(req.url, 'http://x').pathname));
  if (p === '/') return res.setHeader('content-type', 'text/html').end('<!doctype html><meta charset="utf-8"><link rel="stylesheet" href="style.css"><body>');
  const f = join(design, p);
  if (p.includes('..') || !existsSync(f)) return res.writeHead(404).end();
  res.setHeader('content-type', TYPES[extname(f)] ?? 'application/octet-stream').end(readFileSync(f));
});
await new Promise((ok) => site.listen(0, '127.0.0.1', ok));

const profil = mkdtempSync(join(tmpdir(), 'wiimagine-bake-'));
const nav = spawn(chrome, ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--no-first-run', '--remote-debugging-port=0', `--user-data-dir=${profil}`, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const adresse = await new Promise((ok, non) => {
  let t = '';
  nav.stderr.on('data', (d) => { t += d; const m = t.match(/ws:\/\/\S+/); if (m) ok(m[0]); });
  nav.on('exit', () => non(new Error('Chrome stopped: ' + t.slice(-400))));
});
const ws = new WebSocket(adresse), attente = new Map();
let n = 0;
await new Promise((ok) => ws.addEventListener('open', ok));
ws.addEventListener('message', ({ data }) => {
  const m = JSON.parse(data), a = attente.get(m.id);
  if (!a) return;
  attente.delete(m.id);
  m.error ? a[1](new Error(m.error.message)) : a[0](m.result);
});
const cdp = (method, params = {}, sessionId) => new Promise((ok, non) => { attente.set(++n, [ok, non]); ws.send(JSON.stringify({ id: n, method, params, sessionId })); });
const { targetId } = await cdp('Target.createTarget', { url: `http://127.0.0.1:${site.address().port}/` });
const { sessionId } = await cdp('Target.attachToTarget', { targetId, flatten: true });
const page = (m, p) => cdp(m, p, sessionId);
const js = async (expression) => {
  const r = await page('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description ?? 'page error');
  return r.result.value;
};
await page('Page.enable');
await new Promise((ok) => setTimeout(ok, 300));

const taille = (h, w = L) => page('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: ZOOM, mobile: false });
await js(`(() => { const s = document.createElement('style'); s.textContent = \`
  *{animation:none!important;transition:none!important}
  [data-t]{color:transparent!important;-webkit-text-stroke-color:transparent!important;text-shadow:none!important}
  .seulement-choisi{display:none!important}.choisi>.seulement-choisi{display:grid!important}
  .fond [data-w],.fond [data-w] *{visibility:hidden!important}
  .piece,.piece *{visibility:hidden}.piece{background:none!important}
  .piece .montre,.piece .montre *{visibility:visible}
\`; document.head.append(s); })()`);

/** Averages a capture down on the Wii's grid. `grille` is the number of pixels across 854. */
function reduire(img, cx, cy, x0, y0, w, h, grille = W) {
  const out = new Uint8Array(w * h * 4), kx = (L / grille) * ZOOM, ky = ZOOM;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const ax = (x0 + x) * kx - cx * ZOOM, bx = ax + kx, ay = (y0 + y) * ky - cy * ZOOM, by = ay + ky;
    let r = 0, g = 0, b = 0, a = 0, s = 0;
    for (let j = Math.floor(ay); j < Math.ceil(by); j++) for (let i = Math.floor(ax); i < Math.ceil(bx); i++) {
      const p = (Math.min(bx, i + 1) - Math.max(ax, i)) * (Math.min(by, j + 1) - Math.max(ay, j));
      s += p;
      if (i < 0 || j < 0 || i >= img.w || j >= img.h) continue;
      const k = (j * img.w + i) * 4, al = img.rgba[k + 3] * p;
      r += img.rgba[k] * al; g += img.rgba[k + 1] * al; b += img.rgba[k + 2] * al; a += al;
    }
    const k = (y * w + x) * 4;
    if (a > 0) { out[k] = r / a + .5; out[k + 1] = g / a + .5; out[k + 2] = b / a + .5; out[k + 3] = a / s + .5; }
  }
  return { w, h, rgba: out };
}
const photo = async (x, y, w, h) => decodePng(Buffer.from((await page('Page.captureScreenshot', { format: 'png', optimizeForSpeed: true, clip: { x, y, width: w, height: h, scale: 1 } })).data, 'base64'));
const transparent = (oui) => page('Emulation.setDefaultBackgroundColorOverride', oui ? { color: { r: 0, g: 0, b: 0, a: 0 } } : {});
const png = (dossier, nom, img, sansAlpha) => {
  mkdirSync(join(sortie, dossier), { recursive: true });
  const { w, h, rgba } = img;
  writeFileSync(join(sortie, dossier, nom + '.png'), sansAlpha ? encodePng(w, h, rgba.filter((_, i) => i % 4 !== 3), 3) : encodePng(w, h, rgba, 4));
};

const planFichier = join(sortie, 'ecrans.json');
const plan = existsSync(planFichier) ? JSON.parse(readFileSync(planFichier, 'utf8')) : { ecrans: {}, lettres: [] };
const voulus = process.argv.slice(2);
const SANS_FOND = new Set(['commun', 'qr', 'boite']);

for (const [nom, dessine] of Object.entries(ECRANS)) {
  if (voulus.length && !voulus.includes(nom)) continue;
  const haut = nom === 'commun' ? 760 : H;
  await taille(haut);
  await js(`(async () => { document.body.innerHTML = ${JSON.stringify(dessine())}; await document.fonts.ready;
    await Promise.all([...document.images].map((i) => i.decode()));
    const urls = [...document.querySelectorAll('*')].flatMap((e) => [...getComputedStyle(e).backgroundImage.matchAll(/url\\("([^"]+)"\\)/g)].map((m) => m[1]));
    await Promise.all([...new Set(urls)].map((u) => { const i = new Image(); i.src = u; return i.decode(); }));
    await document.fonts.load('500 16px Rond'); await document.fonts.load('700 16px Rond'); await document.fonts.load('800 16px Rond');
    await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok))); })()`);
  rmSync(join(sortie, nom), { recursive: true, force: true });
  const infos = await js(`(() => { const e = document.querySelector('.e'), r = (x) => { const b = x.getBoundingClientRect(); return [b.x, b.y, b.width, b.height].map((v) => +v.toFixed(2)); };
    return { w: [...e.querySelectorAll('[data-w]')].map((x) => ({ nom: x.dataset.w, etats: (x.dataset.s || '').split(',').filter(Boolean), boite: r(x) })),
      t: [...e.querySelectorAll('[data-t]')].map((x) => { const c = getComputedStyle(x); const col = getComputedStyle(x.parentElement).color; return { nom: x.dataset.t, boite: r(x), taille: parseFloat(c.fontSize), gras: +c.fontWeight, ligne: +(parseFloat(c.lineHeight) || parseFloat(c.fontSize) * 1.25).toFixed(2), espace: +(parseFloat(c.letterSpacing) || 0).toFixed(3), sens: x.dataset.a || 'left', milieu: x.dataset.v === 'middle', nowrap: c.whiteSpace === 'nowrap' || c.textWrapMode === 'nowrap' }; }),
      z: [...e.querySelectorAll('[data-z]')].map((x) => ({ nom: x.dataset.z, boite: r(x) })) }; })()`);
  // The colours are hidden while photographing: read them with the rule off.
  const couleurs = await js(`(() => { const s = [...document.styleSheets].find((s) => !s.href); s.disabled = true; const c = [...document.querySelectorAll('[data-t]')].map((x) => getComputedStyle(x).color); s.disabled = false; return c; })()`);
  infos.t.forEach((t, i) => { t.couleur = '#' + couleurs[i].match(/\d+/g).slice(0, 3).map((v) => (+v).toString(16).padStart(2, '0')).join(''); });
  const e = { fond: !SANS_FOND.has(nom), pieces: [], textes: infos.t, zones: infos.z };
  if (e.fond) {
    await transparent(false);
    await js(`document.querySelector('.e').classList.add('fond')`);
    png(nom, 'fond', reduire(await photo(0, 0, L, H), 0, 0, 0, 0, W, H), true);
    await js(`document.querySelector('.e').classList.remove('fond')`);
  }
  await transparent(true);
  await js(`document.querySelector('.e').classList.add('piece')`);
  for (const w of infos.w) {
    const piece = { nom: w.nom, boite: w.boite, etats: [] };
    const [bx, by, bw, bh] = w.boite, m = w.nom === 'cadre' ? 44 : 18;
    const cx = Math.max(0, Math.floor(bx - m)), cy = Math.max(0, Math.floor(by - m)), cw = Math.min(L, Math.ceil(bx + bw + m)) - cx, ch = Math.min(haut, Math.ceil(by + bh + m)) - cy;
    for (const etat of ['', ...w.etats]) {
      await js(`(() => { const x = document.querySelector('[data-w="${w.nom}"]'); x.classList.add('montre', ...${JSON.stringify(etat.split('+').filter(Boolean))}); return new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok))); })()`);
      const img = await photo(cx, cy, cw, ch);
      await js(`document.querySelector('[data-w="${w.nom}"]').classList.remove('montre', ...${JSON.stringify(etat.split('+').filter(Boolean))})`);
      const x0 = Math.floor(cx * W / L), x1 = Math.ceil((cx + cw) * W / L);
      const r = reduire(img, cx, cy, x0, cy, x1 - x0, ch);
      let a = r.w, b = r.h, c = -1, d = -1;
      for (let y = 0; y < r.h; y++) for (let x = 0; x < r.w; x++) if (r.rgba[(y * r.w + x) * 4 + 3] > 2) { a = Math.min(a, x); b = Math.min(b, y); c = Math.max(c, x); d = Math.max(d, y); }
      if (c < 0) throw new Error(`${nom}/${w.nom} ${etat}: empty picture`);
      const coupe = { w: c - a + 1, h: d - b + 1, rgba: new Uint8Array((c - a + 1) * (d - b + 1) * 4) };
      for (let y = 0; y < coupe.h; y++) coupe.rgba.set(r.rgba.subarray(((y + b) * r.w + a) * 4, ((y + b) * r.w + a + coupe.w) * 4), y * coupe.w * 4);
      const fichier = w.nom + (etat ? '-' + etat.replace('+', '-') : '');
      png(nom, fichier, coupe);
      piece.etats.push({ etat, fichier, x: x0 + a, y: cy + b, w: coupe.w, h: coupe.h });
    }
    e.pieces.push(piece);
  }
  plan.ecrans[nom] = e;
  console.log(`${nom.padEnd(10)} ${e.pieces.reduce((s, p) => s + p.etats.length, 0)} pieces, ${e.textes.length} texts, ${e.zones.length} zones`);
}

if (!voulus.length || voulus.includes('lettres')) {
  // Letters: twice as wide as the screen's own pixels, so that text can sit anywhere and stay sharp.
  const G = W * 2, codes = [];
  for (let c = 33; c < 127; c++) codes.push(c);
  for (let c = 0xa1; c < 0x100; c++) if (c !== 0xad) codes.push(c);
  codes.push(0x152, 0x153, 0x178, 0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2026, 0x20ac);
  plan.lettres = [];
  rmSync(join(sortie, 'lettres'), { recursive: true, force: true });
  for (const [corps, gras] of LETTRES) {
    const liste = corps >= 62 ? codes.filter((c) => c >= 48 && c < 58) : codes;
    const pas = Math.ceil(corps * 1.5 * G / L) + 8, parLigne = Math.floor((L * G / L) / pas), hautLigne = Math.ceil(corps * 1.6) + 4;
    await taille(Math.ceil(liste.length / parLigne) * hautLigne);
    const mesure = await js(`(async () => { const c = document.createElement('canvas').getContext('2d'); await document.fonts.load('${gras} ${corps}px Rond'); c.font = '${gras} ${corps}px Rond';
      const m = c.measureText('Hg'), av = (t) => c.measureText(t).width; const haut = m.fontBoundingBoxAscent, bas = m.fontBoundingBoxDescent;
      document.body.innerHTML = '<div class="e" style="overflow:visible;height:auto">' + ${JSON.stringify(liste)}.map((k, i) => '<span style="position:absolute;white-space:pre;color:#fff;font:${gras} ${corps}px/' + (haut + bas) + 'px Rond;left:' + ((i % ${parLigne}) * ${pas} + 4) * ${L / G} + 'px;top:' + (Math.floor(i / ${parLigne}) * ${hautLigne} + 2) + 'px">' + (k === 60 ? '&lt;' : k === 38 ? '&amp;' : String.fromCodePoint(k)) + '</span>').join('') + '</div>';
      await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok)));
      return { haut, bas, espace: av(' '), av: ${JSON.stringify(liste)}.map((k) => av(String.fromCodePoint(k))) }; })()`);
    const pagePx = { w: G, h: Math.ceil(liste.length / parLigne) * hautLigne };
    const r = reduire(await photo(0, 0, L, pagePx.h), 0, 0, 0, 0, pagePx.w, pagePx.h, G);
    const glyphes = liste.map((code, i) => {
      const ox = (i % parLigne) * pas, oy = Math.floor(i / parLigne) * hautLigne;
      let a = pas, b = hautLigne, c = -1, d = -1;
      for (let y = 0; y < hautLigne; y++) for (let x = 0; x < pas; x++) if (ox + x < G && r.rgba[((oy + y) * G + ox + x) * 4 + 3] > 6) { a = Math.min(a, x); b = Math.min(b, y); c = Math.max(c, x); d = Math.max(d, y); }
      return { code, sx: ox + a, sy: oy + b, w: Math.max(0, c - a + 1), h: Math.max(0, d - b + 1), dx: a - 4, dy: b - 2, avance: +mesure.av[i].toFixed(3) };
    });
    const largeur = 512;
    let x = 1, y = 1, rang = 0;
    for (const g of [...glyphes].sort((p, q) => q.h - p.h)) {
      if (x + g.w + 1 > largeur) { x = 1; y += rang + 1; rang = 0; }
      g.x = x; g.y = y; x += g.w + 1; rang = Math.max(rang, g.h);
    }
    const hauteur = Math.ceil((y + rang + 1) / 4) * 4, gris = new Uint8Array(largeur * hauteur);
    for (const g of glyphes) for (let j = 0; j < g.h; j++) for (let i = 0; i < g.w; i++) gris[(g.y + j) * largeur + g.x + i] = r.rgba[((g.sy + j) * G + g.sx + i) * 4 + 3];
    mkdirSync(join(sortie, 'lettres'), { recursive: true });
    writeFileSync(join(sortie, 'lettres', `${corps}-${gras}.png`), encodePng(largeur, hauteur, gris, 1));
    plan.lettres.push({ corps, gras, haut: +mesure.haut.toFixed(2), bas: +mesure.bas.toFixed(2), espace: +mesure.espace.toFixed(3), w: largeur, h: hauteur, glyphes: glyphes.map(({ code, x, y, w, h, dx, dy, avance }) => [code, x, y, w, h, dx, dy, avance]) });
    console.log(`letters ${corps}/${gras}: ${glyphes.length}, ${largeur} x ${hauteur}`);
  }
}

plan.ecrans = Object.fromEntries(Object.keys(ECRANS).filter((k) => plan.ecrans[k]).map((k) => [k, plan.ecrans[k]]));
writeFileSync(planFichier, JSON.stringify(plan));
ws.close();
nav.kill();
site.close();
await new Promise((ok) => nav.exitCode === null && nav.signalCode === null ? nav.on('exit', ok) : ok());
rmSync(profil, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
