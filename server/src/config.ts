// Where things live, and what the player chose. Everything of theirs is in one folder: ~/Wiimagine.
import { randomBytes } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, renameSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

export const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
export const HOME = process.env.WIIMAGINE_DOSSIER || join(homedir(), 'Wiimagine');
export const GAMES = join(HOME, 'jeux'), WORK = join(HOME, 'atelier');
export const BEACON_PORT = 8015;

export type Wii = { id: string; key: string; since: string };
type Config = { id: string; wiis: Wii[]; discs: string };

for (const d of [HOME, GAMES, WORK]) mkdirSync(d, { recursive: true, mode: 0o700 });

/** Beside, then swapped: a power cut leaves the old file or the new one. */
export function save(file: string, data: string | Uint8Array) {
  writeFileSync(file + '.new', data, { mode: 0o600 });
  renameSync(file + '.new', file);
}
export const readJson = <T>(file: string, otherwise: T): T => {
  try { return JSON.parse(readFileSync(file, 'utf8')); } catch { return otherwise; }
};

const file = join(HOME, 'config.json');
export const config: Config = { id: '', wiis: [], discs: process.env.WIIMAGINE_JEUX_WII ?? '', ...(existsSync(file) ? readJson<Partial<Config>>(file, {}) : {}) };
if (process.env.WIIMAGINE_JEUX_WII) config.discs = process.env.WIIMAGINE_JEUX_WII;
export const saveConfig = () => save(file, JSON.stringify(config, null, 2));
if (!config.id) {
  config.id = randomBytes(8).toString('hex');
  saveConfig();
}

export const today = () => new Date().toLocaleDateString('sv-SE'); // 2026-12-23
/** Text the Wii can show: one line, only the letters its font has. */
export function plain(text: unknown, max: number) {
  const s = String(text ?? '').normalize('NFC').replace(/[\u2010\u2011\u2212]/g, '-').replace(/[\u00a0\u2009\u202f\s]+/g, ' ')
    .replace(/[^\x20-\x7e\u00a1-\u00ac\u00ae-\u00ff\u0152\u0153\u0178\u2013\u2014\u2018\u2019\u201c\u201d\u2022\u2026\u20ac]/g, '').replace(/ +/g, ' ').trim();
  return [...s].slice(0, max).join('').trim();
}
/** "key=value" lines, the only format the Wii reads. */
export const lines = (o: Record<string, string | number | boolean | undefined>) =>
  Object.entries(o).filter(([, v]) => v !== undefined).map(([k, v]) => `${k}=${typeof v === 'boolean' ? +v : String(v).replace(/[\r\n]+/g, ' ')}\n`).join('');
export function fields(text: string) {
  const o: Record<string, string> = {};
  for (const l of text.split(/\r?\n/)) {
    const i = l.indexOf('=');
    if (i > 0 && !(l.slice(0, i) in o)) o[l.slice(0, i)] = l.slice(i + 1);
  }
  return o;
}
