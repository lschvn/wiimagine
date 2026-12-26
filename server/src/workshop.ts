// One idea at a time, from the words to a game on the Wii: understand, write, compile, play, send.
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { randomBytes } from 'node:crypto';
import { agent, ask } from './agent.ts';
import { objections, program } from './check.ts';
import { plain, readJson, save, today, WORK } from './config.ts';
import { compile, places, play, prepare, type Trial } from './containers.ts';
import { change as changeDisc } from './discs.ts';
import { coverPx, detail, previewPx, tvPng, type Picture } from './images.ts';
import { folder, game, keep, newId, source, type Game } from './library.ts';
import * as prompts from './prompts.ts';

export type Order = Record<string, string>;
export type Job = {
  id: string; order: Order; etat: 'creation' | 'pret' | 'echec'; etape: number; dit: string; nom: string; jeu: string;
  version: number; apercu: number; raison: string; seen: boolean; log: string[]; since: number;
};
const file = join(WORK, 'travail.json');
export let job: Job | null = readJson<Job | null>(file, null);
export let preview: Buffer | null = null;
if (job?.etat === 'creation') Object.assign(job, { etat: 'echec', raison: 'Le PC s’est arrêté pendant la création. Souffle encore pour reprendre.' });
const note = () => job && save(file, JSON.stringify(job, null, 2));

const GENRES = ['plateforme', 'course', 'tir', 'reflexion', 'aventure', 'surprise'], MOODS = ['mignon', 'rigolo', 'sombre', 'retro', 'nature', 'espace'];
const whole = (v: string | undefined, lo: number, hi: number, d: number) => { const n = parseInt(v ?? '', 10); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : d; };
class Sorry extends Error {} // a reason the player can read

export const busy = () => job?.etat === 'creation';

export function start(order: Order): Job {
  if (busy()) throw new Sorry('Un autre jeu est en train de pousser. Un seul à la fois.');
  const g = order.jeu ? game(order.jeu) : null;
  if (!['neuf', 'ameliore', 'repare', 'disque'].includes(order.type)) throw new Sorry('Cette demande n’est pas comprise.');
  if ((order.type === 'ameliore' || order.type === 'repare') && (!g || g.disque)) throw new Sorry('Ce jeu n’est plus sur le PC.');
  job = { id: randomBytes(6).toString('hex'), order, etat: 'creation', etape: 1, dit: 'Hermès lit ton idée. Tu peux éteindre la Wii, pas le PC.', nom: g?.nom ?? '', jeu: g?.id ?? '', version: 0, apercu: 0, raison: '', seen: false, log: [], since: Date.now() };
  preview = null;
  note();
  const mine = job;
  grow(mine).catch((e) => {
    if (!(e instanceof Sorry)) console.error('[atelier]', e);
    Object.assign(mine, { etat: 'echec', raison: e instanceof Sorry || /^(Hermès|Docker|Les outils|Le testeur|La bibliothèque)/.test(e?.message) ? plain(e.message, 170) : 'Le PC a rencontré un problème. Le détail est sur la page Wiimagine du PC.' });
    log(mine, 'Arrêt : ' + (e?.message ?? e));
  }).finally(note);
  return mine;
}
export function again(id: string) {
  if (!job || job.id !== id || job.etat !== 'echec') throw new Sorry('Cette création n’existe plus.');
  return start(job.order);
}
export function seen(id: string) {
  if (job?.id !== id || job.etat === 'creation') return;
  job.seen = true;
  note();
}

function log(j: Job, what: string) {
  j.log.push(`${new Date().toLocaleTimeString('fr-FR')}  ${what}`);
  if (j.log.length > 80) j.log.shift();
  console.log('[atelier]', what);
}
function step(j: Job, etape: number, dit: string) {
  j.etape = etape; j.dit = dit;
  log(j, dit);
  note();
}
const show = (j: Job, p: Picture) => { preview = previewPx(p); j.apercu++; };
const best = (t: Trial) => [...t.pictures].sort((a, b) => detail(b) - detail(a))[0];

async function grow(j: Job) {
  if (j.order.type === 'disque') return growDisc(j);
  const o = j.order, old = o.jeu ? game(o.jeu)! : null, dir = join(WORK, 'jeu');
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const wish: prompts.Wish = old ?? {
    idee: plain(o.idee, 240), genre: GENRES.includes(o.genre) ? o.genre : 'surprise', ambiance: MOODS.includes(o.ambiance) ? o.ambiance : 'rigolo',
    joueurs: whole(o.joueurs, 1, 4, 1), difficulte: whole(o.difficulte, 0, 4, 2),
  };
  await prepare((what) => { j.dit = what + '...'; log(j, what); });

  // ---- 1. understand
  let summary = old?.idee ?? wish.idee, question = '';
  if (!old) {
    const a = agent === 'demo' ? 'NOM: Loutre Turbo\nRESUME: Une loutre en kart sur des vagues géantes.' : await ask(prompts.plan(wish), { seconds: 240, quick: true });
    const line = (k: string) => a.match(new RegExp(`^\\W*${k}\\s*:\\s*(.+)$`, 'm'))?.[1]?.replace(/[*_`"«»]/g, '').trim() ?? '';
    j.nom = plain(line('NOM'), 24) || 'Mon jeu';
    summary = plain(line('RESUME'), 110) || wish.idee;
    log(j, `Nom trouvé : ${j.nom}`);
    question = prompts.write(wish, j.nom, [line('BOUCLE') && 'Core loop: ' + line('BOUCLE'), line('IDEES') && 'Touches: ' + line('IDEES')].filter(Boolean).join('\n'));
  } else {
    const n = whole(o.version, 1, 9999, old.versions.at(-1)!.n);
    if (!old.versions.some((v) => v.n === n)) throw new Sorry('Cette version n’est plus sur le PC.');
    question = o.type === 'repare'
      ? prompts.repair(old.nom, source(old, n), await crashReport(old, n, o))
      : prompts.change(old.nom, source(old, n), plain(o.idee, 240));
  }

  // ---- 2 to 4. write, compile, play, and again while something is wrong
  const TRIES = 5;
  let code = '', said = '', trial: Trial | null = null, looked = false;
  for (let turn = 1; ; turn++) {
    step(j, 2, turn === 1 ? 'Hermès écrit le programme du jeu. C’est l’étape la plus longue.' : `Hermès corrige le programme, essai ${turn} sur ${TRIES}.`);
    const answer = agent === 'demo' ? '```c\n' + prompts.sample() + '\n```' : await ask(question);
    const p = program(answer);
    if (p.code) code = p.code;
    if (p.note && !said) said = p.note;
    writeFileSync(join(dir, 'jeu.c'), code);
    let trouble = '';
    const no = code ? objections(code) : ['There was no ```c block in the answer.'];
    if (no.length) trouble = 'It was refused before compiling:\n' + no.join('\n');
    else {
      step(j, 3, 'Le PC assemble le jeu.');
      const c = await compile(dir);
      if (!c.ok) trouble = 'It does not compile:\n' + c.log;
      else {
        step(j, 4, 'Hermès joue à ton jeu et corrige les bugs. Tu peux éteindre la Wii, pas le PC.');
        trial = await play(dir);
        const pic = best(trial);
        if (pic) show(j, pic);
        trouble = verdict(trial);
        if (!trouble && pic && !looked && agent === 'hermes' && process.env.WIIMAGINE_REGARD !== '0') {
          // One look at the result, by whoever wrote it.
          looked = true;
          writeFileSync(join(dir, 'photo.png'), tvPng(pic));
          j.dit = 'Hermès regarde si ton jeu est beau et lisible.';
          log(j, j.dit);
          const kept = readFileSync(join(dir, 'jeu.dol')), keptElf = readFileSync(join(dir, 'jeu.elf'));
          const better = program(await ask(prompts.look(j.nom, code), { image: join(dir, 'photo.png') }).catch(() => ''));
          if (better.code && !objections(better.code).length) {
            writeFileSync(join(dir, 'jeu.c'), better.code);
            const c2 = await compile(dir), t2 = c2.ok ? await play(dir) : null;
            if (t2 && !verdict(t2)) {
              code = better.code; trial = t2;
              if (best(t2)) show(j, best(t2));
            } else {
              log(j, 'La retouche ne marche pas : la version d’avant est gardée.');
              writeFileSync(join(dir, 'jeu.c'), code);
              writeFileSync(join(dir, 'jeu.dol'), kept);
              writeFileSync(join(dir, 'jeu.elf'), keptElf);
            }
          }
        }
      }
    }
    if (!trouble) break;
    log(j, trouble.split('\n').slice(0, 6).join(' / ').slice(0, 500));
    if (turn >= TRIES || agent === 'demo') throw new Sorry('Hermès n’a pas réussi à faire marcher ce jeu. Essaie avec une idée plus simple, ou souffle encore.');
    question = prompts.repair(j.nom, code || '/* nothing yet */', trouble + (code ? '' : '\n\n' + question));
  }

  // ---- 5. keep and send
  step(j, 5, 'Le jeu part vers ta Wii.');
  const pic = best(trial!);
  const g: Game = old ?? { id: newId(j.nom), nom: j.nom, idee: summary, genre: wish.genre, ambiance: wish.ambiance, joueurs: wish.joueurs, difficulte: wish.difficulte, date: today(), disque: false, titre: false, revision: 0, versions: [] };
  j.version = keep(g, {
    source: code, program: readFileSync(join(dir, 'jeu.dol')), elf: readFileSync(join(dir, 'jeu.elf')),
    cover: !old && pic ? coverPx(pic) : undefined, picture: pic ? tvPng(pic) : undefined,
  }, o.type === 'repare' ? 'Réparée' : old ? said || plain(o.idee, 28) : 'Première version');
  j.jeu = g.id;
  j.etat = 'pret';
  log(j, `${g.nom}, version ${j.version}, est prêt.`);
}

/** What went wrong while it was played, in words the writer can use. Empty: nothing. */
export function verdict(t: Trial): string {
  const where = [t.where && `Where, innermost first:\n${t.where}`, t.moments.length && `Last events:\n${t.moments.slice(-6).join('\n')}`].filter(Boolean).join('\n');
  if (t.end === 'crash') return `Random hands played it and it crashed after ${t.seconds.toFixed(1)} s (processor exception ${t.exception}: a bad pointer or an index out of bounds most of the time).\n${where}`;
  if (t.end === 'frozen') return `Random hands played it and it froze after ${t.seconds.toFixed(1)} s: a loop never ends, or a picture takes more than ten seconds.\n${where}`;
  if (t.end !== 'ok') return 'It never got through one minute of play: it is far too slow, or stuck in game_init().';
  if (t.leak > 6_000_000) return `It takes ${Math.round(t.leak / 1e6)} MB more memory in one minute of play. Create sprites once in game_init, never in update or draw.`;
  if (t.pictures.length && t.pictures.every((p) => detail(p) < 0.35)) return 'The screen stays almost empty: one flat colour in every picture. Check what is drawn, the order, the coordinates and the 3D camera.';
  return '';
}

async function crashReport(g: Game, n: number, o: Order) {
  const where = await places(join(folder(g.id), `v${n}.elf`), [o.pc, o.lr, ...(o.trace ?? '').split(' ')].filter(Boolean));
  const moments = Object.entries(o).filter(([k]) => /^moment\d*$/.test(k)).map(([, v]) => { const [ms, ...t] = v.split('|'); return `${(whole(ms, 0, 1e9, 0) / 1000).toFixed(1)} s: ${plain(t.join('|'), 90)}`; });
  return `On the player's real console it ${o.fin === 'bloque' ? 'froze' : 'crashed'} after ${(whole(o.duree, 0, 1e9, 0) / 1000).toFixed(1)} s${o.fin === 'bloque' ? '' : ` (processor exception ${whole(o.exception, 0, 99, 0)})`}.
${where ? `Where, innermost first:\n${where}` : ''}
${moments.length ? `Last events:\n${moments.slice(-12).join('\n')}` : ''}`;
}

async function growDisc(j: Job) {
  await prepare((what) => { j.dit = what + '...'; log(j, what); });
  const r = await changeDisc(j.order, {
    step: (n, dit) => step(j, n, dit), log: (w) => log(j, w), name: (n) => { j.nom = n; }, sorry: (w) => new Sorry(w),
  });
  const g: Game = { id: r.id, nom: r.nom, idee: r.idee, genre: 'disque', ambiance: 'rigolo', joueurs: 1, difficulte: 2, date: today(), disque: true, titre: false, revision: 0, versions: [] };
  step(j, 5, 'Les changements partent vers ta Wii.');
  j.version = keep(g, { program: r.pack }, 'Première version');
  j.jeu = g.id;
  j.etat = 'pret';
}
