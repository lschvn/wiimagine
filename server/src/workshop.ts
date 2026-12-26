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
  id: string; order: Order; state: 'growing' | 'ready' | 'failed'; step: number; say: string; name: string; game: string;
  version: number; preview: number; why: string; seen: boolean; log: string[]; since: number;
};
const file = join(WORK, 'job.json');
export let job: Job | null = readJson<Job | null>(file, null);
export let preview: Buffer | null = null;
if (job?.state === 'growing') Object.assign(job, { state: 'failed', why: 'The PC stopped while the game was growing. Blow again to start over.' });
const note = () => job && save(file, JSON.stringify(job, null, 2));

const GENRES = ['platformer', 'racing', 'shooter', 'puzzle', 'adventure', 'surprise'], MOODS = ['cute', 'funny', 'dark', 'retro', 'nature', 'space'];
const whole = (v: string | undefined, lo: number, hi: number, d: number) => { const n = parseInt(v ?? '', 10); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : d; };
class Sorry extends Error {} // a reason the player can read

export const busy = () => job?.state === 'growing';

export function start(order: Order): Job {
  if (busy()) throw new Sorry('Another game is growing. One at a time.');
  const g = order.game ? game(order.game) : null;
  if (!['new', 'improve', 'repair', 'disc'].includes(order.type)) throw new Sorry('This request is not understood.');
  if ((order.type === 'improve' || order.type === 'repair') && (!g || g.disc)) throw new Sorry('This game is no longer on the PC.');
  job = { id: randomBytes(6).toString('hex'), order, state: 'growing', step: 1, say: 'Hermes is reading your idea. You can turn off the Wii, not the PC.', name: g?.name ?? '', game: g?.id ?? '', version: 0, preview: 0, why: '', seen: false, log: [], since: Date.now() };
  preview = null;
  note();
  const mine = job;
  grow(mine).catch((e) => {
    if (!(e instanceof Sorry)) console.error('[workshop]', e);
    Object.assign(mine, { state: 'failed', why: e instanceof Sorry || /^(Hermes|Docker|The Wii tools|The test player|The game library)/.test(e?.message) ? plain(e.message, 170) : 'The PC ran into a problem. The details are on the Wiimagine page of the PC.' });
    log(mine, 'Stopped: ' + (e?.message ?? e));
  }).finally(note);
  return mine;
}
export function again(id: string) {
  if (!job || job.id !== id || job.state !== 'failed') throw new Sorry('This request no longer exists.');
  return start(job.order);
}
export function seen(id: string) {
  if (job?.id !== id || job.state === 'growing') return;
  job.seen = true;
  note();
}

function log(j: Job, what: string) {
  j.log.push(`${new Date().toLocaleTimeString('en-GB')}  ${what}`);
  if (j.log.length > 80) j.log.shift();
  console.log('[workshop]', what);
}
function step(j: Job, step: number, say: string) {
  j.step = step; j.say = say;
  log(j, say);
  note();
}
const show = (j: Job, p: Picture) => { preview = previewPx(p); j.preview++; };
const best = (t: Trial) => [...t.pictures].sort((a, b) => detail(b) - detail(a))[0];

async function grow(j: Job) {
  if (j.order.type === 'disc') return growDisc(j);
  const o = j.order, old = o.game ? game(o.game)! : null, dir = join(WORK, 'game');
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const wish: prompts.Wish = old ?? {
    idea: plain(o.idea, 240), genre: GENRES.includes(o.genre) ? o.genre : 'surprise', mood: MOODS.includes(o.mood) ? o.mood : 'funny',
    players: whole(o.players, 1, 4, 1), difficulty: whole(o.difficulty, 0, 4, 2),
  };
  await prepare((what) => { j.say = what + '...'; log(j, what); });

  // ---- 1. understand
  let summary = old?.idea ?? wish.idea, question = '';
  if (!old) {
    const a = agent === 'demo' ? 'NAME: Turbo Otter\nSUMMARY: An otter in a kart on giant waves.' : await ask(prompts.plan(wish), { seconds: 240, quick: true });
    const line = (k: string) => a.match(new RegExp(`^\\W*${k}\\s*:\\s*(.+)$`, 'm'))?.[1]?.replace(/[*_`"“”]/g, '').trim() ?? '';
    j.name = plain(line('NAME'), 24) || 'My game';
    summary = plain(line('SUMMARY'), 110) || wish.idea;
    log(j, `Name found: ${j.name}`);
    question = prompts.write(wish, j.name, [line('LOOP') && 'Core loop: ' + line('LOOP'), line('IDEAS') && 'Touches: ' + line('IDEAS')].filter(Boolean).join('\n'));
  } else {
    const n = whole(o.version, 1, 9999, old.versions.at(-1)!.n);
    if (!old.versions.some((v) => v.n === n)) throw new Sorry('This version is no longer on the PC.');
    question = o.type === 'repair'
      ? prompts.repair(old.name, source(old, n), await crashReport(old, n, o))
      : prompts.change(old.name, source(old, n), plain(o.idea, 240));
  }

  // ---- 2 to 4. write, compile, play, and again while something is wrong
  const TRIES = 5;
  let code = '', said = '', trial: Trial | null = null, looked = false;
  for (let turn = 1; ; turn++) {
    step(j, 2, turn === 1 ? 'Hermes is writing the game’s program. This is the longest step.' : `Hermes is fixing the program, try ${turn} of ${TRIES}.`);
    const answer = agent === 'demo' ? '```c\n' + prompts.sample() + '\n```' : await ask(question);
    const p = program(answer);
    if (p.code) code = p.code;
    if (p.note && !said) said = p.note;
    writeFileSync(join(dir, 'game.c'), code);
    let trouble = '';
    const no = code ? objections(code) : ['There was no ```c block in the answer.'];
    if (no.length) trouble = 'It was refused before compiling:\n' + no.join('\n');
    else {
      step(j, 3, 'The PC is building the game.');
      const c = await compile(dir);
      if (!c.ok) trouble = 'It does not compile:\n' + c.log;
      else {
        step(j, 4, 'Hermes plays your game and fixes the bugs. You can turn off the Wii, not the PC.');
        trial = await play(dir);
        const pic = best(trial);
        if (pic) show(j, pic);
        trouble = verdict(trial);
        if (!trouble && pic && !looked && agent === 'hermes' && process.env.WIIMAGINE_LOOK !== '0') {
          // One look at the result, by whoever wrote it.
          looked = true;
          writeFileSync(join(dir, 'photo.png'), tvPng(pic));
          j.say = 'Hermes is checking that your game looks good and reads well.';
          log(j, j.say);
          const kept = readFileSync(join(dir, 'game.dol')), keptElf = readFileSync(join(dir, 'game.elf'));
          const better = program(await ask(prompts.look(j.name, code), { image: join(dir, 'photo.png') }).catch(() => ''));
          if (better.code && !objections(better.code).length) {
            writeFileSync(join(dir, 'game.c'), better.code);
            const c2 = await compile(dir), t2 = c2.ok ? await play(dir) : null;
            if (t2 && !verdict(t2)) {
              code = better.code; trial = t2;
              if (best(t2)) show(j, best(t2));
            } else {
              log(j, 'The touch-up does not work: the version before it is kept.');
              writeFileSync(join(dir, 'game.c'), code);
              writeFileSync(join(dir, 'game.dol'), kept);
              writeFileSync(join(dir, 'game.elf'), keptElf);
            }
          }
        }
      }
    }
    if (!trouble) break;
    log(j, trouble.split('\n').slice(0, 6).join(' / ').slice(0, 500));
    if (turn >= TRIES || agent === 'demo') throw new Sorry('Hermes did not get this game to work. Try a simpler idea, or blow again.');
    question = prompts.repair(j.name, code || '/* nothing yet */', trouble + (code ? '' : '\n\n' + question));
  }

  // ---- 5. keep and send
  step(j, 5, 'The game is on its way to your Wii.');
  const pic = best(trial!);
  const g: Game = old ?? { id: newId(j.name), name: j.name, idea: summary, genre: wish.genre, mood: wish.mood, players: wish.players, difficulty: wish.difficulty, date: today(), disc: false, title: false, revision: 0, versions: [] };
  j.version = keep(g, {
    source: code, program: readFileSync(join(dir, 'game.dol')), elf: readFileSync(join(dir, 'game.elf')),
    cover: !old && pic ? coverPx(pic) : undefined, picture: pic ? tvPng(pic) : undefined,
  }, o.type === 'repair' ? 'Repaired' : old ? said || plain(o.idea, 28) : 'First version');
  j.game = g.id;
  j.state = 'ready';
  log(j, `${g.name}, version ${j.version}, is ready.`);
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
  return `On the player's real console it ${o.end === 'frozen' ? 'froze' : 'crashed'} after ${(whole(o.lasted, 0, 1e9, 0) / 1000).toFixed(1)} s${o.end === 'frozen' ? '' : ` (processor exception ${whole(o.exception, 0, 99, 0)})`}.
${where ? `Where, innermost first:\n${where}` : ''}
${moments.length ? `Last events:\n${moments.slice(-12).join('\n')}` : ''}`;
}

async function growDisc(j: Job) {
  await prepare((what) => { j.say = what + '...'; log(j, what); });
  const r = await changeDisc(j.order, {
    step: (n, say) => step(j, n, say), log: (w) => log(j, w), name: (n) => { j.name = n; }, sorry: (w) => new Sorry(w),
  });
  const g: Game = { id: r.id, name: r.name, idea: r.idea, genre: 'disc', mood: 'funny', players: 1, difficulty: 2, date: today(), disc: true, title: false, revision: 0, versions: [] };
  step(j, 5, 'The changes are on their way to your Wii.');
  j.version = keep(g, { program: r.pack }, 'First version');
  j.game = g.id;
  j.state = 'ready';
}
