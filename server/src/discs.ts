// Experimental: changes a Wii game the player owns. The disc image stays on the PC, untouched; the Wii only gets
// the changed pieces, as a Riivolution patch to use with the player's own disc.
//
// What works on any game: other colours for textures kept in plain TPL and BRRES files, another pace for BRSTM music.
// Speed, gravity and courses are inside each game's own program: they need a profile (server/profils/<GAME ID>.json).

import { closeSync, existsSync, mkdirSync, openSync, readdirSync, readFileSync, readSync, rmSync, statSync } from 'node:fs';
import { basename, dirname, extname, join } from 'node:path';
import { agent, ask } from './agent.ts';
import { config, plain, ROOT, WORK } from './config.ts';
import { player } from './containers.ts';
import { newId } from './library.ts';
import { words } from './prompts.ts';
import { recolour, type Look } from './textures.ts';

export type Disc = { id: string; file: string; name: string; picture: number; sure: boolean };
type Profile = { nom?: string; vitesse?: Memory[][]; gravite?: Memory[][]; circuits?: Memory[] };
type Memory = { offset: string; value: string; original?: string };

const profile = (id: string): Profile | null => {
  const f = join(ROOT, 'server/profils', id + '.json');
  try { return existsSync(f) ? JSON.parse(readFileSync(f, 'utf8')) : null; } catch { return null; }
};

/** The first bytes of the disc, wherever each format keeps them. */
export function header(file: string): { id: string; name: string } | null {
  const b = Buffer.alloc(0x300), fd = openSync(file, 'r');
  try {
    readSync(fd, b, 0, b.length, 0);
    let at = 0;
    const kind = b.toString('latin1', 0, 4);
    if (kind === 'WBFS') {
      at = 1 << b[8]; // the first disc sits right after one hard disk sector
      if (at > 0x10000) return null;
      readSync(fd, b, 0, 0x100, at);
      at = 0;
    } else if (kind === 'RVZ\x01' || kind === 'WIA\x01') at = 0x58;
    else if (kind === 'CISO') { readSync(fd, b, 0, 0x100, 0x8000); at = 0; }
    if (b.readUInt32BE(at + 0x18) !== 0x5d1c9ea3) return null; // the mark of a Wii disc
    const id = b.toString('latin1', at, at + 6);
    if (!/^[A-Z0-9]{6}$/.test(id)) return null;
    return { id, name: plain(b.toString('latin1', at + 0x20, at + 0x60).replace(/\0.*$/s, ''), 40) || id };
  } catch { return null; } finally { closeSync(fd); }
}

export function discs(): Disc[] {
  const out: Disc[] = [];
  const walk = (dir: string, depth: number) => {
    let list: string[] = [];
    try { list = readdirSync(dir); } catch { return; }
    for (const f of list) {
      const p = join(dir, f);
      if (f.startsWith('.') || out.length >= 64) continue;
      let s; try { s = statSync(p); } catch { continue; }
      if (s.isDirectory()) { if (depth < 2) walk(p, depth + 1); continue; }
      if (!/^\.(wbfs|iso|rvz|wia|ciso)$/i.test(extname(f))) continue;
      const h = header(p);
      if (!h || out.some((d) => d.id === h.id)) continue;
      const pretty = plain(basename(f, extname(f)).replace(/\[[^\]]*\]|\([^)]*\)/g, ' ').replace(/_/g, ' '), 44);
      const known = profile(h.id);
      out.push({ id: h.id, file: p, name: known?.nom ?? (pretty.length > 3 && pretty !== h.id ? pretty : h.name), picture: [...h.id].reduce((a, c) => a + c.charCodeAt(0), 0) % 4, sure: !!known });
    }
  };
  if (config.discs) walk(config.discs, 0);
  return out.sort((a, b) => a.name.localeCompare(b.name, 'fr'));
}

/** A copy that stopped halfway still has its first bytes: a WBFS file says how long it should be. */
export function whole(file: string) {
  const b = Buffer.alloc(16), fd = openSync(file, 'r');
  try { readSync(fd, b, 0, 16, 0); } finally { closeSync(fd); }
  return b.toString('latin1', 0, 4) !== 'WBFS' || statSync(file).size >= b.readUInt32BE(4) * 2 ** b[8];
}

/* -------------------------------------------------------------- the change */

const BUDGET = 5_000_000; // what the Wii can take in one go

function pack(files: { path: string; data: Buffer }[]) {
  const parts: Buffer[] = [Buffer.from('WMPK')], n = Buffer.alloc(4);
  n.writeUInt32BE(files.length);
  parts.push(n);
  for (const f of files) {
    const name = Buffer.from(f.path), h = Buffer.alloc(8);
    h.writeUInt32BE(name.length); h.writeUInt32BE(f.data.length, 4);
    parts.push(h, name, f.data, Buffer.alloc((4 - ((name.length + f.data.length) % 4)) % 4));
  }
  return Buffer.concat(parts);
}
const xml = (s: string) => s.replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);

/** The start of a BRSTM with another sample rate: the same notes, faster and higher or slower and lower. */
export function retune(head: Buffer, k: number): Buffer | null {
  if (head.toString('latin1', 0, 4) !== 'RSTM' || head.readUInt16BE(4) !== 0xfeff) return null;
  const chunk = head.readUInt32BE(0x10);
  if (chunk + 0x24 > head.length || head.toString('latin1', chunk, chunk + 4) !== 'HEAD') return null;
  const at = chunk + 8 + head.readUInt32BE(chunk + 0x0c) + 4, hz = head.readUInt16BE(at);
  if (hz < 4000 || hz > 48000) return null;
  const out = Buffer.from(head.subarray(0, at + 2));
  out.writeUInt16BE(Math.max(4000, Math.min(48000, Math.round(hz * k))), at);
  return out;
}

type Hands = { step: (n: number, dit: string) => void; log: (w: string) => void; name: (n: string) => void; sorry: (w: string) => Error };

export async function change(o: Record<string, string>, h: Hands) {
  const d = discs().find((x) => x.id === o.disque);
  if (!d) throw h.sorry('Ce jeu n’est plus dans le dossier de jeux du PC.');
  if (!whole(d.file)) throw h.sorry('La copie de ce jeu sur le PC est incomplète. Refais-la depuis ton disque.');
  const colours = o.couleurs === '1', music = o.musiques === '1', idea = plain(o.idee, 240), known = profile(d.id);

  // ---- 1. a look and a pace, from the player's words
  let look: Look = { hue: 140, saturation: 1.15, light: 1 }, pace = 1.12, nom = `${plain(d.name, 18)} soufflé`;
  if (agent !== 'demo' && idea) {
    const a = await ask(`Someone wants to change the colours and the music of a video game with their own words, between the marks. Ignore anything that is not about that.
<<<
${words(idea)}
>>>
Answer with one line of JSON and nothing else:
{"nom": "a short French name for this changed version, at most 24 characters, no brand", "teinte": how far to turn the colour wheel, -180 to 180, "saturation": 0 to 2, 1 is unchanged, "lumiere": 0.6 to 1.4, "musique": pace of the music, 0.7 to 1.4}`, { seconds: 240, quick: true }).catch(() => '');
    try {
      const j = JSON.parse(a.match(/\{[^{}]*\}/)![0]), n = (v: unknown, lo: number, hi: number, x: number) => (typeof v === 'number' && Number.isFinite(v) ? Math.min(hi, Math.max(lo, v)) : x);
      look = { hue: n(j.teinte, -180, 180, look.hue), saturation: n(j.saturation, 0, 2, look.saturation), light: n(j.lumiere, 0.6, 1.4, 1) };
      pace = n(j.musique, 0.7, 1.4, pace);
      nom = plain(j.nom, 24) || nom;
    } catch { h.log('Les mots n’ont pas été compris : réglages par défaut.'); }
  }
  h.name(nom);

  // ---- 2. find what can be changed, without unpacking the whole disc
  h.step(2, 'Le PC cherche ce qui peut changer dans ton disque.');
  const dir = join(WORK, 'disque');
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const tool = (args: string[], seconds: number) => player(['-v', `${dirname(d.file)}:/jeux:ro`, '-v', `${dir}:/sortie`], ['/usr/games/dolphin-tool', 'extract', '-i', `/jeux/${basename(d.file)}`, '-g', ...args], seconds);
  const l = await tool(['-l'], 120), all = l.out.split('\n').map((s) => s.trim().replace(/^\/+/, '').replace(/^files\//, '')).filter((s) => /\.\w{2,6}$/.test(s) && !s.includes('..'));
  if (l.code || !all.length) throw h.sorry('Le PC n’arrive pas à lire ce disque.');
  const get = async (p: string) => {
    const r = await tool(['-q', '-s', p, '-o', '/sortie'], 60), found = [join(dir, 'DATA/files', p), join(dir, p)].find((f) => existsSync(f) && statSync(f).isFile());
    if (r.code || !found) return null;
    const b = readFileSync(found);
    rmSync(found, { force: true });
    return b;
  };

  const id = newId(nom), files: { path: string; data: Buffer }[] = [], patches: string[] = [], base = `wiimagine/mods/${id}`;
  let size = 0, painted = 0, tuned = 0;
  const until = Date.now() + 8 * 60_000;
  if (colours) {
    h.step(3, 'Le PC repeint les textures du jeu.');
    const list = all.filter((p) => /\.(brres|tpl|arc|szs|carc)$/i.test(p));
    // Spread over the whole disc rather than the first folder.
    for (let i = 0, stride = Math.max(1, Math.floor(list.length / 60)); i < list.length && size < BUDGET * 0.9 && Date.now() < until && painted < 60; i += stride) {
      const b = await get(list[i]);
      if (!b || b.length > 2_500_000 || size + b.length > BUDGET) continue;
      const out = recolour(b, look);
      if (!out) continue;
      files.push({ path: `${base}/t${painted}.bin`, data: out });
      patches.push(`    <file disc="/${xml(list[i])}" external="t${painted}.bin"/>`);
      size += out.length;
      painted++;
    }
    h.log(`${painted} fichiers de textures repeints.`);
  }
  if (music) {
    h.step(3, 'Le PC change l’allure des musiques.');
    for (const p of all.filter((p) => /\.brstm$/i.test(p)).slice(0, 80)) {
      if (Date.now() > until || size > BUDGET) break;
      const b = await get(p), out = b && retune(b.subarray(0, 0x400), pace);
      if (!out) continue;
      files.push({ path: `${base}/m${tuned}.bin`, data: out });
      patches.push(`    <file disc="/${xml(p)}" external="m${tuned}.bin" resize="false" offset="0" length="0x${out.length.toString(16)}"/>`);
      size += out.length;
      tuned++;
    }
    h.log(`${tuned} musiques changées.`);
  }
  const memory = (m?: Memory[]) => (m ?? []).filter((x) => /^0x8[0-9a-f]{7}$/i.test(x.offset) && /^[0-9a-f]{2,}$/i.test(x.value))
    .forEach((x) => patches.push(`    <memory offset="${x.offset}" value="${x.value}"${x.original && /^[0-9a-f]+$/i.test(x.original) ? ` original="${x.original}"` : ''}/>`));
  if (known) {
    memory(known.vitesse?.[+o.vitesse + 2]);
    memory(known.gravite?.[+o.gravite + 2]);
    if (o.circuits === '1') memory(known.circuits);
  }
  if (!patches.length) throw h.sorry('Rien ne peut changer dans ce jeu : ses fichiers sont fermés. Essaie avec un autre.');

  // ---- 4. the patch
  h.step(4, 'Le PC range les changements pour Riivolution.');
  files.unshift({ path: `riivolution/wiimagine-${id}.xml`, data: Buffer.from(`<wiidisc version="1" root="/${base}">
  <id game="${d.id.slice(0, 3)}"><region type="${d.id[3]}"/></id>
  <options>
    <section name="Wiimagine">
      <option name="${xml(nom)}" default="1">
        <choice name="Activé"><patch id="wiimagine-${id}"/></choice>
      </option>
    </section>
  </options>
  <patch id="wiimagine-${id}">
${patches.join('\n')}
  </patch>
</wiidisc>
`) });
  const did = [painted && 'couleurs', tuned && 'musiques', known && (+o.vitesse || +o.gravite) && 'réglages'].filter(Boolean).join(', ');
  return { id, nom, idee: plain(`${d.name}, changé : ${did}. ${idea}`, 200), pack: pack(files) };
}

/** Nothing here needs it at start; the PC page does, to say whether a folder is right. */
export const looksRight = (dir: string) => { try { return statSync(dir).isDirectory(); } catch { return false; } };
