// The two containers: one compiles, the other plays. No network, few rights, a limit on everything:
// what runs inside was written by a machine from what someone typed.
import { spawn, spawnSync } from 'node:child_process';
import { createHash, randomBytes } from 'node:crypto';
import { chmodSync, copyFileSync, existsSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { outside } from './check.ts';
import { ROOT } from './config.ts';
import { readPx, type Picture } from './images.ts';

export const DEVKIT = 'devkitpro/devkitppc@sha256:04bab308c032848c1ca5a09c02b4aaa4d505efd7996aab05b9a4eb15231b2868';
const RECIPE = join(ROOT, 'docker');
const PLAYER = 'wiimagine-essai:' + createHash('sha1').update(Buffer.concat(['essai.Dockerfile', 'essai.sh'].map((f) => readFileSync(join(RECIPE, f))))).digest('hex').slice(0, 10);
const CPUS = process.env.WIIMAGINE_CPUS ?? '2';
const me = process.getuid ? ['-u', `${process.getuid()}:${process.getgid!()}`] : [];

export type Result = { code: number; out: string };
export function run(cmd: string, args: string[], { seconds = 120, input = '', cwd }: { seconds?: number; input?: string; cwd?: string } = {}): Promise<Result> {
  return new Promise((ok) => {
    const p = spawn(cmd, args, { cwd, stdio: ['pipe', 'pipe', 'pipe'] });
    let out = '';
    const more = (d: Buffer) => { if (out.length < 2_000_000) out += d; };
    p.stdout.on('data', more); p.stderr.on('data', more);
    const t = setTimeout(() => p.kill('SIGKILL'), seconds * 1000);
    p.on('error', (e) => { clearTimeout(t); ok({ code: 127, out: String(e.message) }); });
    p.on('close', (code) => { clearTimeout(t); ok({ code: code ?? 137, out }); });
    p.stdin.on('error', () => {});
    p.stdin.end(input);
  });
}

async function container(args: string[], image: string, command: string[], seconds: number) {
  const name = 'wiimagine-' + randomBytes(5).toString('hex');
  const r = await run('docker', ['run', '--rm', '--name', name, '--network', 'none', '--cap-drop', 'ALL', '--security-opt', 'no-new-privileges',
    '--read-only', '--pids-limit', '256', '--cpus', CPUS, ...me, ...args, image, ...command], { seconds });
  if (r.code === 137) spawnSync('docker', ['kill', name], { stdio: 'ignore' }); // killing the client leaves the container
  return r;
}
const TMP = (mb: number) => ['--tmpfs', `/tmp:rw,exec,size=${mb}m,mode=1777`];

export const dockerReady = async () => (await run('docker', ['version', '--format', '{{.Server.Version}}'], { seconds: 15 })).code === 0;

let ready: Promise<void> | null = null;
/** Once: the images, and the library every game is linked with. */
export function prepare(say: (what: string) => void = () => {}) {
  return (ready ??= (async () => {
    if (!(await dockerReady())) throw new Error('Docker n’est pas lancé.');
    const missing = async (i: string) => (await run('docker', ['image', 'inspect', i], { seconds: 20 })).code !== 0;
    if (await missing(DEVKIT)) {
      say('Téléchargement des outils Wii (une seule fois)');
      if ((await run('docker', ['pull', '-q', DEVKIT], { seconds: 3600 })).code) throw new Error('Les outils Wii ne se téléchargent pas.');
    }
    if (await missing(PLAYER)) {
      say('Préparation du testeur de jeux (une seule fois)');
      const r = await run('docker', ['build', '-q', '-t', PLAYER, '-f', join(RECIPE, 'essai.Dockerfile'), RECIPE], { seconds: 3600 });
      if (r.code) throw new Error('Le testeur ne se construit pas : ' + r.out.slice(-300));
    }
    if (!existsSync(join(ROOT, 'wii/build/gen/lettres_jeu.bin'))) await run(process.execPath, [join(ROOT, 'tools/pack.mjs')], { seconds: 300 });
    say('Assemblage de la bibliothèque de jeu');
    const r = await container(['-v', `${join(ROOT, 'wii')}:/wii`, '-w', '/wii', ...TMP(128)], DEVKIT, ['make', '-s', '-j2', 'lib'], 300);
    if (r.code) throw new Error('La bibliothèque ne s’assemble pas : ' + r.out.slice(-400));
  })().catch((e) => { ready = null; throw e; }));
}

/** jeu.c in `dir` becomes jeu.elf and jeu.dol. */
export async function compile(dir: string) {
  for (const f of ['jeu.dol', 'jeu.elf', 'jeu.sym']) rmSync(join(dir, f), { force: true });
  const r = await container(['--memory', '1g', '-v', `${join(ROOT, 'wii')}:/wii:ro`, '-v', `${dir}:/work`, '-w', '/wii', ...TMP(256)], DEVKIT,
    ['make', '-s', 'jeu', 'SRC=/work/jeu.c', 'OUT=/work/jeu'], 180);
  const stray = existsSync(join(dir, 'jeu.sym')) ? outside(readFileSync(join(dir, 'jeu.sym'), 'utf8')) : [];
  if (stray.length) return { ok: false, log: `Games only use wiimagine.h, and sprintf, string and math functions. These are not allowed: ${stray.join(', ')}` };
  const log = r.out.replaceAll('/work/', '').split('\n').filter((l) => !/^make: \*\*\*|compilation terminated/.test(l)).join('\n').trim();
  return { ok: r.code === 0 && existsSync(join(dir, 'jeu.dol')), log: log.slice(0, 6000) };
}

/** Another program of the same image, for reading discs. */
export const player = (args: string[], command: string[], seconds: number) =>
  container([...args, '-e', 'HOME=/tmp', '--memory', '1g', '--entrypoint', command[0], ...TMP(256)], PLAYER, command.slice(1), seconds);

export type Trial = { end: 'ok' | 'crash' | 'frozen' | 'home' | 'none'; where: string; moments: string[]; seconds: number; leak: number; pictures: Picture[]; exception: number };
/** Lets random hands play jeu.dol. */
export async function play(dir: string, { frames = 3600, seed = 3 } = {}): Promise<Trial> {
  const box = join(dir, 'essai');
  rmSync(box, { recursive: true, force: true });
  const sd = join(box, 'sd', 'wiimagine');
  mkdirSync(sd, { recursive: true });
  copyFileSync(join(dir, 'jeu.dol'), join(box, 'jeu.dol'));
  copyFileSync(join(dir, 'jeu.dol'), join(sd, 'essai.dol'));
  const shots = [0.03, 0.15, 0.3, 0.45, 0.6, 0.75, 0.9].map((k) => Math.max(20, Math.round(frames * k)));
  writeFileSync(join(sd, 'essai.txt'), `bot ${seed}\nframes ${frames}\n` + shots.map((f, i) => `shot ${f} ${i}\n`).join(''));
  chmodSync(box, 0o777);
  await container(['--memory', '2g', '--shm-size', '512m', '-e', 'ESSAI_SECONDES=100', '-v', `${box}:/essai`, ...TMP(700)], PLAYER, [], 130);
  const back = join(box, 'sortie', 'wiimagine'), t: Trial = { end: 'none', where: '', moments: [], seconds: 0, leak: 0, pictures: [], exception: 0 };
  if (!existsSync(join(back, 'rapport.txt'))) return t;
  const trace: string[] = [];
  for (const l of readFileSync(join(back, 'rapport.txt'), 'utf8').split('\n')) {
    const [k, ...v] = l.split(' ');
    if (k === 'end') t.end = v[0] as Trial['end'];
    else if (k === 'played_ms') t.seconds = +v[0] / 1000;
    else if (k === 'memory') t.leak = +v[0];
    else if (k === 'exception') t.exception = +v[0];
    else if (k === 'event') t.moments.push(`${(+v[0] / 1000).toFixed(1)} s: ${v.slice(1).join(' ')}`);
    else if (k === 'pc' || k === 'lr' || k === 'trace') trace.push(...v);
  }
  if (t.end === 'ok') t.seconds = frames / 60;
  if (trace.length && (t.end === 'crash' || t.end === 'frozen')) t.where = await places(join(dir, 'jeu.elf'), trace);
  for (const f of readdirSync(back).filter((f) => f.endsWith('.px')).sort()) {
    const p = readPx(readFileSync(join(back, f)));
    if (p) t.pictures.push(p);
  }
  return t;
}

/** Addresses of a crash, as functions and lines of the game. */
export async function places(elf: string, addresses: string[]) {
  const list = [...new Set(addresses)].filter((a) => /^[0-9a-f]{8}$/.test(a) && a !== '00000000').slice(0, 18);
  if (!list.length || !existsSync(elf)) return '';
  const r = await container(['-v', `${elf}:/jeu.elf:ro`], DEVKIT, ['/opt/devkitpro/devkitPPC/bin/powerpc-eabi-addr2line', '-f', '-p', '-s', '-e', '/jeu.elf', ...list], 60);
  return r.code ? '' : r.out.split('\n').filter((l) => l && !l.startsWith('??')).slice(0, 10).join('\n');
}
