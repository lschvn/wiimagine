import assert from 'node:assert/strict';
import { createHmac } from 'node:crypto';
import { mkdtempSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';

process.env.WIIMAGINE_DOSSIER = mkdtempSync(join(tmpdir(), 'wiimagine-test-'));
const { config, fields, lines, plain } = await import('../src/config.ts');
const { objections, outside, program } = await import('../src/check.ts');
const { word } = await import('../src/beacon.ts');
const { knock, known, typed } = await import('../src/pairing.ts');
const { qr, qrRows } = await import('../src/qr.ts');
const { recolour, unyaz, yaz } = await import('../src/textures.ts');
const { header, retune } = await import('../src/discs.ts');
const { coverPx, detail, readPx, writePx } = await import('../src/images.ts');
const { card, keep, newId, game } = await import('../src/library.ts');
const { verdict } = await import('../src/workshop.ts');

test('text for the Wii is one line of letters it can draw', () => {
  assert.equal(plain('  Une loutre\nen kart 🦦 !  ', 240), 'Une loutre en kart !');
  assert.equal(plain('été'.normalize('NFD'), 10), 'été');
  assert.equal(plain('abcdef', 3), 'abc');
  assert.equal(lines({ a: 'x\ny', b: true, c: undefined }), 'a=x y\nb=1\n');
  assert.deepEqual(fields('a=1\nb=x=y\na=2'), { a: '1', b: 'x=y' });
});

test('programs are found in the answer, and kept inside the kit', () => {
  const ok = 'void game_init(void) {}\nvoid game_update(void) {}\nvoid game_draw(void) { wm_text(0, 0, 20, 0, WM_WHITE, "system(open) %d", 3); }\n';
  const { code, note } = program('NOTE: **Des vagues**\n```c\n#include "wiimagine.h"\n' + ok + '```\nEnjoy!');
  assert.equal(note, 'Des vagues');
  assert.deepEqual(objections(code), []);
  for (const bad of ['#include <fat.h>', '#include "/etc/passwd"', '#define H <fat.h>\n#include H', '#inc\\\nlude <fat.h>', 'const char *a = "/*";\n#include <fat.h>\nconst char *b = "*/";',
    'int main(void) { return 0; }', 'void f(void) { *(volatile int *)0x80001800 = 1; }', 'void f(void) { __asm__("nop"); }', '#define A sys##tem', '#pragma GCC poison x'])
    assert.notEqual(objections(bad + '\n' + ok).length, 0, bad);
  assert.equal(objections('int x;').length, 3);
  assert.deepEqual(outside('         U wm_text\n         U sinf\n         U _savegpr_14\n         U __floatdisf\n         U snprintf\n'), []);
  assert.deepEqual(outside('         U fopen\n         U ISFS_Initialize\n         U _open_r\n         U home_leave\n         U net_socket\n'), ['fopen', 'ISFS_Initialize', '_open_r', 'home_leave', 'net_socket']);
});

test('pairing: only the right code gives a key, and the PC proves it knows it too', () => {
  const wii = '00112233aabbccdd', nonce = 'ab'.repeat(16), hmac = (t: string) => createHmac('sha256', '0427').update(t).digest('hex');
  const body = `wii=${wii}\nnonce=${nonce}\npreuve=${hmac(`wii:${wii}:${nonce}`)}`;
  assert.equal(typed('0427'), 'personne');
  assert.equal(knock(body).status, 202);
  assert.equal(typed('1234'), 'faux');
  assert.equal(knock(body).status, 403);
  assert.equal(typed('0427'), 'relie');
  const { status, text } = knock(body), { cle, preuve } = fields(text);
  assert.equal(status, 200);
  assert.equal(preuve, hmac(`pc:${nonce}:${cle}`));
  assert.ok(known(cle));
  assert.ok(!known('0'.repeat(32)) && !known(undefined));
  assert.equal(knock('wii=../../x').status, 400);
  for (let i = 0; i < 5; i++) { knock(body); typed('9999'); }
  assert.equal(typed('9999'), 'attends');
});

test('a new address of the PC is signed for each Wii, address included', () => {
  const key = '5'.repeat(32);
  config.wiis = [{ id: '0'.repeat(16), key: '4'.repeat(32), since: '' }, { id: '1'.repeat(16), key, since: '' }];
  const f = fields(word('192.168.1.20', 80).toString());
  assert.equal(f.p1, createHmac('sha256', key).update(`ici:${config.id}:192.168.1.20:80`).digest('hex'));
  assert.notEqual(f.p1, fields(word('192.168.1.66', 80).toString()).p1);
  config.wiis = [];
});

test('QR codes have the right size and marks', () => {
  const m = qr('HTTP://192.168.1.20/T/7K3P');
  assert.equal(m.length, 25);
  for (const [x, y] of [[0, 0], [18, 0], [0, 18]]) assert.ok(m[y][x] && m[y + 3][x + 3] && !m[y + 1][x + 1]);
  assert.ok(qrRows('HTTP://192.168.1.20/T/7K3P').every((r) => /^[0-9a-f]{7}$/.test(r)));
});

test('textures turn, and what is not a texture is left alone', () => {
  const tpl = Buffer.alloc(0x60);
  tpl.writeUInt32BE(0x0020af30, 0); tpl.writeUInt32BE(1, 4); tpl.writeUInt32BE(12, 8); tpl.writeUInt32BE(0x14, 12);
  tpl.writeUInt16BE(4, 0x14); tpl.writeUInt16BE(4, 0x16); tpl.writeUInt32BE(4, 0x18); tpl.writeUInt32BE(0x40, 0x1c);
  for (let i = 0; i < 16; i++) tpl.writeUInt16BE(0xf800, 0x40 + i * 2); // red
  const look = { hue: 120, saturation: 1, light: 1 }, out = recolour(tpl, look)!;
  const v = out.readUInt16BE(0x40);
  assert.ok(((v >> 5) & 63) / 2 > v >> 11, 'red becomes green');
  assert.deepEqual(out.subarray(0, 0x40), tpl.subarray(0, 0x40));
  assert.deepEqual(unyaz(recolour(yaz(tpl), look)!), out);
  assert.equal(recolour(Buffer.from('nothing to see here, really nothing'), look), null);
  const packed = Buffer.from([...Buffer.from('Yaz0'), 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0b10000000, 0x41, 0x40, 0x00]);
  assert.equal(unyaz(packed)?.toString(), 'AAAAAAA');
});

test('discs are recognised by their first bytes, music by its header', () => {
  const dir = process.env.WIIMAGINE_DOSSIER!, iso = Buffer.alloc(0x400);
  iso.write('RXXE01', 0); iso.writeUInt32BE(0x5d1c9ea3, 0x18); iso.write('A Made Up Game', 0x20);
  writeFileSync(join(dir, 'a.iso'), iso);
  assert.deepEqual(header(join(dir, 'a.iso')), { id: 'RXXE01', name: 'A Made Up Game' });
  const wbfs = Buffer.alloc(0x400);
  wbfs.write('WBFS'); wbfs[8] = 9;
  writeFileSync(join(dir, 'a.wbfs'), Buffer.concat([wbfs.subarray(0, 0x200), iso]));
  assert.equal(header(join(dir, 'a.wbfs'))?.id, 'RXXE01');
  writeFileSync(join(dir, 'b.iso'), 'no');
  assert.equal(header(join(dir, 'b.iso')), null);
  const s = Buffer.alloc(0x100);
  s.write('RSTM'); s.writeUInt16BE(0xfeff, 4); s.writeUInt32BE(0x40, 0x10); s.write('HEAD', 0x40); s.writeUInt32BE(0x18, 0x4c); s.writeUInt16BE(32000, 0x64);
  const r = retune(s, 1.25)!;
  assert.equal(r.readUInt16BE(0x64), 40000);
  assert.equal(r.length, 0x66);
});

test('pictures: to the Wii and back, a cover, and telling an empty screen', () => {
  const w = 640, h = 480, rgb = new Float32Array(w * h * 3).map((_, i) => ((i / 3 / 40) & 1 ? 255 : 0));
  const p = readPx(writePx({ w, h, rgb }))!;
  assert.deepEqual([p.w, p.h, p.rgb[0], p.rgb[40 * 3]], [w, h, 0, 255]);
  assert.equal(coverPx(p).length, 8 + 180 * 336 * 2);
  assert.ok(detail(p) > 1 && detail({ w, h, rgb: new Float32Array(w * h * 3).fill(90) }) === 0);
  assert.equal(readPx(Buffer.from('WMPX')), null);
});

test('games are kept with all their versions', () => {
  assert.equal(newId('Élan d’été !'), 'elan-d-ete');
  const g = { id: 'elan', nom: 'Élan', idee: 'Un élan.', genre: 'course', ambiance: 'nature', joueurs: 2, difficulte: 1, date: '2026-12-26', disque: false, titre: false, revision: 0, versions: [] };
  assert.equal(keep(g, { program: Buffer.from('un'), source: 'a' }, 'Première version'), 1);
  assert.equal(keep(g, { program: Buffer.from('deux'), source: 'b' }, 'Plus de neige|et de vent'), 2);
  assert.equal(game('elan')?.versions.length, 2);
  assert.match(card(g), /revision=2\n(scores=.*\n)?version=1\|2\|[0-9a-f]+\|Première version\nversion=2\|4\|/);
  assert.equal(game('../elan'), null);
  assert.equal(newId('Elan'), 'elan-2');
});

test('what went wrong is told in words', () => {
  const t = { end: 'ok' as const, where: '', moments: [], seconds: 60, leak: 0, pictures: [], exception: 0 };
  assert.equal(verdict(t), '');
  assert.match(verdict({ ...t, end: 'crash', exception: 3, where: 'game_update at jeu.c:12', moments: ['1.0 s: Départ'] }), /crashed[\s\S]*jeu\.c:12[\s\S]*Départ/);
  assert.match(verdict({ ...t, end: 'frozen' }), /froze/);
  assert.match(verdict({ ...t, leak: 9e6 }), /memory/);
});
