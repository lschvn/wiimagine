// Whoever writes the games. It is only ever asked for text: the idea comes from the living room, so it must not
// be able to reach a file or a command. What it writes is compiled and played inside a container.
//
//   WIIMAGINE_AGENT=hermes    Hermes Agent, with no tools (default)
//   WIIMAGINE_AGENT=commande  WIIMAGINE_COMMANDE, a program that reads the question on its input and prints the answer
//   WIIMAGINE_AGENT=demo      no AI at all: the sample game, for a first try and for the tests
import { existsSync, mkdtempSync, rmSync } from 'node:fs';
import { homedir, tmpdir } from 'node:os';
import { join } from 'node:path';
import { run } from './containers.ts';

export const agent = process.env.WIIMAGINE_AGENT ?? 'hermes';
const hermes = process.env.HERMES ?? ([join(homedir(), '.local/bin/hermes'), '/opt/homebrew/bin/hermes', '/usr/local/bin/hermes'].find(existsSync) || 'hermes');

const NO_MODEL = 'Hermès n’est pas encore réglé sur le PC : lance « hermes setup » une fois dans un terminal.';

/** What is missing, in the player's words. Empty: nothing. */
export async function agentTrouble(): Promise<string> {
  if (agent === 'demo') return '';
  if (agent === 'commande') return process.env.WIIMAGINE_COMMANDE ? '' : 'WIIMAGINE_COMMANDE est vide.';
  if (agent !== 'hermes') return `Cet agent n’existe pas : ${agent}.`;
  const s = await run(hermes, ['status'], { seconds: 30 });
  if (s.code) return 'Hermès n’est pas installé sur cet ordinateur.';
  return !process.env.WIIMAGINE_MODELE && /^\s*Model:\s*\(not set\)/m.test(s.out) ? NO_MODEL : '';
}

export async function ask(question: string, { seconds = 900, image = '', quick = false } = {}): Promise<string> {
  const empty = mkdtempSync(join(tmpdir(), 'wiimagine-')); // it starts in a folder with nothing in it
  try {
    let r;
    if (agent === 'hermes') {
      const model = process.env.WIIMAGINE_MODELE, effort = quick ? 'low' : process.env.WIIMAGINE_REFLEXION;
      r = await run(hermes, ['chat', '-Q', '--query-file', '-', '--ignore-rules', '--max-turns', '1', '-t', 'todo', '--source', 'tool',
        ...(model ? ['-m', model] : []), ...(effort ? ['--reasoning', effort] : []), ...(image ? ['--image', image] : [])], { seconds, input: question, cwd: empty });
    } else if (agent === 'commande') {
      r = await run('/bin/sh', ['-c', process.env.WIIMAGINE_COMMANDE ?? 'false'], { seconds, input: question, cwd: empty });
    } else throw new Error('Cet agent n’existe pas : ' + agent);
    if (r.code === 137) throw new Error('Hermès a mis trop de temps à répondre.');
    if (r.code || !r.out.trim()) {
      console.error('[agent]', r.code, r.out.slice(-800));
      if (/hermes setup/.test(r.out)) throw new Error(NO_MODEL);
      throw new Error('Hermès n’a pas répondu sur le PC.');
    }
    return r.out;
  } finally {
    rmSync(empty, { recursive: true, force: true });
  }
}
