// The games: one folder each, with every version's source, program and picture.
import { existsSync, mkdirSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { GAMES, lines, plain, readJson, save } from './config.ts';
import { crc32 } from './png.ts';

export type Version = { n: number; note: string; size: number; crc: string };
export type Game = {
  id: string; nom: string; idee: string; genre: string; ambiance: string; joueurs: number; difficulte: number;
  date: string; disque: boolean; titre: boolean; revision: number; versions: Version[]; scores?: string; choix?: number;
};
const TIDY = /^[a-z0-9-]{1,27}$/;
export const folder = (id: string) => {
  if (!TIDY.test(id)) throw new Error('bad game id');
  return join(GAMES, id);
};
export const game = (id: string) => (TIDY.test(id) ? readJson<Game | null>(join(GAMES, id, 'jeu.json'), null) : null);
export const games = () => readdirSync(GAMES).map(game).filter((g): g is Game => !!g?.versions?.length).sort((a, b) => b.date.localeCompare(a.date) || b.id.localeCompare(a.id));
/** Moves whenever something the Wii must fetch changes. */
export const shelfRevision = () => parseInt(crc32(Buffer.from(games().map((g) => `${g.id}|${g.revision}`).join('\n'))).toString(16).slice(0, 7) || '0', 16);

export function newId(name: string) {
  const base = plain(name, 40).normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '').slice(0, 22).replace(/-+$/, '') || 'jeu';
  for (let i = 1; ; i++) {
    const id = i === 1 ? base : `${base}-${i}`;
    if (!existsSync(join(GAMES, id))) return id;
  }
}

export function keep(g: Game, files: { source?: string; program: Buffer; elf?: Buffer; cover?: Buffer; picture?: Buffer }, note: string) {
  const dir = folder(g.id), n = (g.versions.at(-1)?.n ?? 0) + 1;
  mkdirSync(dir, { recursive: true });
  save(join(dir, `v${n}.${g.disque ? 'pak' : 'dol'}`), files.program);
  if (files.source) save(join(dir, `v${n}.c`), files.source);
  if (files.elf) save(join(dir, `v${n}.elf`), files.elf);
  if (files.picture) save(join(dir, `v${n}.png`), files.picture);
  if (files.cover) save(join(dir, 'jaquette.px'), files.cover);
  g.versions.push({ n, note: plain(note, 28) || (n === 1 ? 'Première version' : 'Nouvelle version'), size: files.program.length, crc: crc32(files.program).toString(16) });
  g.revision++;
  save(join(dir, 'jeu.json'), JSON.stringify(g, null, 2));
  return n;
}
export const keepNotes = (g: Game) => save(join(folder(g.id), 'jeu.json'), JSON.stringify(g, null, 2));
export const source = (g: Game, n: number) => readFileSync(join(folder(g.id), `v${n}.c`), 'utf8');

/** The card the Wii keeps with the game. */
export const card = (g: Game) =>
  lines({ nom: g.nom, idee: g.idee, genre: g.genre, ambiance: g.ambiance, joueurs: g.joueurs, date: g.date, disque: g.disque, titre: g.titre, revision: g.revision, scores: g.scores })
  + g.versions.slice(-12).map((v) => `version=${v.n}|${v.size}|${v.crc}|${v.note}\n`).join('');
