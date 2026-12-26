#!/usr/bin/env node
// Photographs the design (design/screens.mjs) for the Wii, with a local Chrome.
//
//   node tools/bake.mjs            every screen and the letters, into wii/art/
//   node tools/bake.mjs genre ready only these ones
//
// The Wii shows 640 x 480 pixels stretched to 16:9. The design is 854 x 480, so the pictures
// are taken at twice the size, then averaged down on the Wii's own pixel grid.
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';
import { SCREENS, LETTERS } from '../design/screens.mjs';
import { decodePng, encodePng } from '../server/src/png.ts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..'), design = join(root, 'design'), art = join(root, 'wii', 'art');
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

const profile = mkdtempSync(join(tmpdir(), 'wiimagine-bake-'));
const browser = spawn(chrome, ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--no-first-run', '--remote-debugging-port=0', `--user-data-dir=${profile}`, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const address = await new Promise((ok, no) => {
  let t = '';
  browser.stderr.on('data', (d) => { t += d; const m = t.match(/ws:\/\/\S+/); if (m) ok(m[0]); });
  browser.on('exit', () => no(new Error('Chrome stopped: ' + t.slice(-400))));
});
const ws = new WebSocket(address), waiting = new Map();
let n = 0;
await new Promise((ok) => ws.addEventListener('open', ok));
ws.addEventListener('message', ({ data }) => {
  const m = JSON.parse(data), a = waiting.get(m.id);
  if (!a) return;
  waiting.delete(m.id);
  m.error ? a[1](new Error(m.error.message)) : a[0](m.result);
});
const cdp = (method, params = {}, sessionId) => new Promise((ok, no) => { waiting.set(++n, [ok, no]); ws.send(JSON.stringify({ id: n, method, params, sessionId })); });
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

const resize = (h, w = L) => page('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: ZOOM, mobile: false });
await js(`(() => { const s = document.createElement('style'); s.textContent = \`
  *{animation:none!important;transition:none!important}
  [data-t]{color:transparent!important;-webkit-text-stroke-color:transparent!important;text-shadow:none!important}
  .only-on{display:none!important}.on>.only-on{display:grid!important}
  .background [data-w],.background [data-w] *{visibility:hidden!important}
  .piece,.piece *{visibility:hidden}.piece{background:none!important}
  .piece .shown,.piece .shown *{visibility:visible}
\`; document.head.append(s); })()`);

/** Averages a capture down on the Wii's grid. `grid` is the number of pixels across 854. */
function shrink(img, cx, cy, x0, y0, w, h, grid = W) {
  const out = new Uint8Array(w * h * 4), kx = (L / grid) * ZOOM, ky = ZOOM;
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
const transparent = (yes) => page('Emulation.setDefaultBackgroundColorOverride', yes ? { color: { r: 0, g: 0, b: 0, a: 0 } } : {});
const png = (folder, name, img, noAlpha) => {
  mkdirSync(join(art, folder), { recursive: true });
  const { w, h, rgba } = img;
  writeFileSync(join(art, folder, name + '.png'), noAlpha ? encodePng(w, h, rgba.filter((_, i) => i % 4 !== 3), 3) : encodePng(w, h, rgba, 4));
};

const planFile = join(art, 'screens.json');
const plan = existsSync(planFile) ? JSON.parse(readFileSync(planFile, 'utf8')) : { screens: {}, letters: [] };
const wanted = process.argv.slice(2);
const NO_BACKGROUND = new Set(['common', 'qr', 'dialog']);

for (const [name, draw] of Object.entries(SCREENS)) {
  if (wanted.length && !wanted.includes(name)) continue;
  const tall = name === 'common' ? 760 : H;
  await resize(tall);
  await js(`(async () => { document.body.innerHTML = ${JSON.stringify(draw())}; await document.fonts.ready;
    await Promise.all([...document.images].map((i) => i.decode()));
    const urls = [...document.querySelectorAll('*')].flatMap((e) => [...getComputedStyle(e).backgroundImage.matchAll(/url\\("([^"]+)"\\)/g)].map((m) => m[1]));
    await Promise.all([...new Set(urls)].map((u) => { const i = new Image(); i.src = u; return i.decode(); }));
    await document.fonts.load('500 16px Round'); await document.fonts.load('700 16px Round'); await document.fonts.load('800 16px Round');
    await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok))); })()`);
  rmSync(join(art, name), { recursive: true, force: true });
  const info = await js(`(() => { const e = document.querySelector('.e'), r = (x) => { const b = x.getBoundingClientRect(); return [b.x, b.y, b.width, b.height].map((v) => +v.toFixed(2)); };
    return { w: [...e.querySelectorAll('[data-w]')].map((x) => ({ name: x.dataset.w, states: (x.dataset.s || '').split(',').filter(Boolean), box: r(x) })),
      t: [...e.querySelectorAll('[data-t]')].map((x) => { const c = getComputedStyle(x); const col = getComputedStyle(x.parentElement).color; return { name: x.dataset.t, box: r(x), size: parseFloat(c.fontSize), weight: +c.fontWeight, line: +(parseFloat(c.lineHeight) || parseFloat(c.fontSize) * 1.25).toFixed(2), space: +(parseFloat(c.letterSpacing) || 0).toFixed(3), align: x.dataset.a || 'left', middle: x.dataset.v === 'middle', nowrap: c.whiteSpace === 'nowrap' || c.textWrapMode === 'nowrap' }; }),
      z: [...e.querySelectorAll('[data-z]')].map((x) => ({ name: x.dataset.z, box: r(x) })) }; })()`);
  // The colours are hidden while photographing: read them with the rule off.
  const colours = await js(`(() => { const s = [...document.styleSheets].find((s) => !s.href); s.disabled = true; const c = [...document.querySelectorAll('[data-t]')].map((x) => getComputedStyle(x).color); s.disabled = false; return c; })()`);
  info.t.forEach((t, i) => { t.colour = '#' + colours[i].match(/\d+/g).slice(0, 3).map((v) => (+v).toString(16).padStart(2, '0')).join(''); });
  const e = { background: !NO_BACKGROUND.has(name), pieces: [], texts: info.t, zones: info.z };
  if (e.background) {
    await transparent(false);
    await js(`document.querySelector('.e').classList.add('background')`);
    png(name, 'background', shrink(await photo(0, 0, L, H), 0, 0, 0, 0, W, H), true);
    await js(`document.querySelector('.e').classList.remove('background')`);
  }
  await transparent(true);
  await js(`document.querySelector('.e').classList.add('piece')`);
  for (const w of info.w) {
    const piece = { name: w.name, box: w.box, states: [] };
    const [bx, by, bw, bh] = w.box, m = w.name === 'frame' ? 44 : 18;
    const cx = Math.max(0, Math.floor(bx - m)), cy = Math.max(0, Math.floor(by - m)), cw = Math.min(L, Math.ceil(bx + bw + m)) - cx, ch = Math.min(tall, Math.ceil(by + bh + m)) - cy;
    for (const state of ['', ...w.states]) {
      await js(`(() => { const x = document.querySelector('[data-w="${w.name}"]'); x.classList.add('shown', ...${JSON.stringify(state.split('+').filter(Boolean))}); return new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok))); })()`);
      const img = await photo(cx, cy, cw, ch);
      await js(`document.querySelector('[data-w="${w.name}"]').classList.remove('shown', ...${JSON.stringify(state.split('+').filter(Boolean))})`);
      const x0 = Math.floor(cx * W / L), x1 = Math.ceil((cx + cw) * W / L);
      const r = shrink(img, cx, cy, x0, cy, x1 - x0, ch);
      let a = r.w, b = r.h, c = -1, d = -1;
      for (let y = 0; y < r.h; y++) for (let x = 0; x < r.w; x++) if (r.rgba[(y * r.w + x) * 4 + 3] > 2) { a = Math.min(a, x); b = Math.min(b, y); c = Math.max(c, x); d = Math.max(d, y); }
      if (c < 0) throw new Error(`${name}/${w.name} ${state}: empty picture`);
      const cut = { w: c - a + 1, h: d - b + 1, rgba: new Uint8Array((c - a + 1) * (d - b + 1) * 4) };
      for (let y = 0; y < cut.h; y++) cut.rgba.set(r.rgba.subarray(((y + b) * r.w + a) * 4, ((y + b) * r.w + a + cut.w) * 4), y * cut.w * 4);
      const file = w.name + (state ? '-' + state.replace('+', '-') : '');
      png(name, file, cut);
      piece.states.push({ state, file, x: x0 + a, y: cy + b, w: cut.w, h: cut.h });
    }
    e.pieces.push(piece);
  }
  plan.screens[name] = e;
  console.log(`${name.padEnd(10)} ${e.pieces.reduce((s, p) => s + p.states.length, 0)} pieces, ${e.texts.length} texts, ${e.zones.length} zones`);
}

if (!wanted.length || wanted.includes('letters')) {
  // Letters: twice as wide as the screen's own pixels, so that text can sit anywhere and stay sharp.
  const G = W * 2, codes = [];
  for (let c = 33; c < 127; c++) codes.push(c);
  for (let c = 0xa1; c < 0x100; c++) if (c !== 0xad) codes.push(c);
  codes.push(0x152, 0x153, 0x178, 0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2026, 0x20ac);
  plan.letters = [];
  rmSync(join(art, 'letters'), { recursive: true, force: true });
  for (const [size, weight] of LETTERS) {
    const list = size >= 62 ? codes.filter((c) => c >= 48 && c < 58) : codes;
    const pitch = Math.ceil(size * 1.5 * G / L) + 8, perLine = Math.floor((L * G / L) / pitch), lineHeight = Math.ceil(size * 1.6) + 4;
    await resize(Math.ceil(list.length / perLine) * lineHeight);
    const measure = await js(`(async () => { const c = document.createElement('canvas').getContext('2d'); await document.fonts.load('${weight} ${size}px Round'); c.font = '${weight} ${size}px Round';
      const m = c.measureText('Hg'), av = (t) => c.measureText(t).width; const up = m.fontBoundingBoxAscent, down = m.fontBoundingBoxDescent;
      document.body.innerHTML = '<div class="e" style="overflow:visible;height:auto">' + ${JSON.stringify(list)}.map((k, i) => '<span style="position:absolute;white-space:pre;color:#fff;font:${weight} ${size}px/' + (up + down) + 'px Round;left:' + ((i % ${perLine}) * ${pitch} + 4) * ${L / G} + 'px;top:' + (Math.floor(i / ${perLine}) * ${lineHeight} + 2) + 'px">' + (k === 60 ? '&lt;' : k === 38 ? '&amp;' : String.fromCodePoint(k)) + '</span>').join('') + '</div>';
      await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok)));
      return { up, down, space: av(' '), av: ${JSON.stringify(list)}.map((k) => av(String.fromCodePoint(k))) }; })()`);
    const pagePx = { w: G, h: Math.ceil(list.length / perLine) * lineHeight };
    const r = shrink(await photo(0, 0, L, pagePx.h), 0, 0, 0, 0, pagePx.w, pagePx.h, G);
    const glyphs = list.map((code, i) => {
      const ox = (i % perLine) * pitch, oy = Math.floor(i / perLine) * lineHeight;
      let a = pitch, b = lineHeight, c = -1, d = -1;
      for (let y = 0; y < lineHeight; y++) for (let x = 0; x < pitch; x++) if (ox + x < G && r.rgba[((oy + y) * G + ox + x) * 4 + 3] > 6) { a = Math.min(a, x); b = Math.min(b, y); c = Math.max(c, x); d = Math.max(d, y); }
      return { code, sx: ox + a, sy: oy + b, w: Math.max(0, c - a + 1), h: Math.max(0, d - b + 1), dx: a - 4, dy: b - 2, advance: +measure.av[i].toFixed(3) };
    });
    const width = 512;
    let x = 1, y = 1, row = 0;
    for (const g of [...glyphs].sort((p, q) => q.h - p.h)) {
      if (x + g.w + 1 > width) { x = 1; y += row + 1; row = 0; }
      g.x = x; g.y = y; x += g.w + 1; row = Math.max(row, g.h);
    }
    const height = Math.ceil((y + row + 1) / 4) * 4, grey = new Uint8Array(width * height);
    for (const g of glyphs) for (let j = 0; j < g.h; j++) for (let i = 0; i < g.w; i++) grey[(g.y + j) * width + g.x + i] = r.rgba[((g.sy + j) * G + g.sx + i) * 4 + 3];
    mkdirSync(join(art, 'letters'), { recursive: true });
    writeFileSync(join(art, 'letters', `${size}-${weight}.png`), encodePng(width, height, grey, 1));
    plan.letters.push({ size, weight, up: +measure.up.toFixed(2), down: +measure.down.toFixed(2), space: +measure.space.toFixed(3), w: width, h: height, glyphs: glyphs.map(({ code, x, y, w, h, dx, dy, advance }) => [code, x, y, w, h, dx, dy, advance]) });
    console.log(`letters ${size}/${weight}: ${glyphs.length}, ${width} x ${height}`);
  }
}

plan.screens = Object.fromEntries(Object.keys(SCREENS).filter((k) => plan.screens[k]).map((k) => [k, plan.screens[k]]));
writeFileSync(planFile, JSON.stringify(plan));
ws.close();
browser.kill();
site.close();
await new Promise((ok) => browser.exitCode === null && browser.signalCode === null ? browser.on('exit', ok) : ok());
rmSync(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
