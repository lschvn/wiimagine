// Whoever writes the games. It is only ever asked for text: the idea comes from the living room, so it must not
// be able to reach a file or a command. What it writes is compiled and played inside a container.
//
//   WIIMAGINE_AGENT=hermes    Hermes Agent, with no tools (default)
//   WIIMAGINE_AGENT=command   WIIMAGINE_COMMAND, a program that reads the question on its input and prints the answer
//   WIIMAGINE_AGENT=demo      no AI at all: the sample game, for a first try and for the tests
import { existsSync, mkdtempSync, rmSync } from 'node:fs';
import { homedir, tmpdir } from 'node:os';
import { join } from 'node:path';
import { run } from './containers.ts';

export const agent = process.env.WIIMAGINE_AGENT ?? 'hermes';
const hermes = process.env.HERMES ?? ([join(homedir(), '.local/bin/hermes'), '/opt/homebrew/bin/hermes', '/usr/local/bin/hermes'].find(existsSync) || 'hermes');

const NO_MODEL = 'Hermes is not set up on the PC yet: run “hermes setup” once in a terminal.';

/** What is missing, in the player's words. Empty: nothing. */
export async function agentTrouble(): Promise<string> {
  if (agent === 'demo') return '';
  if (agent === 'command') return process.env.WIIMAGINE_COMMAND ? '' : 'WIIMAGINE_COMMAND is empty.';
  if (agent !== 'hermes') return `There is no such agent: ${agent}.`;
  const s = await run(hermes, ['status'], { seconds: 30 });
  if (s.code) return 'Hermes is not installed on this computer.';
  return !process.env.WIIMAGINE_MODEL && /^\s*Model:\s*\(not set\)/m.test(s.out) ? NO_MODEL : '';
}

export async function ask(question: string, { seconds = 900, image = '', quick = false } = {}): Promise<string> {
  const empty = mkdtempSync(join(tmpdir(), 'wiimagine-')); // it starts in a folder with nothing in it
  try {
    let r;
    if (agent === 'hermes') {
      const model = process.env.WIIMAGINE_MODEL, effort = quick ? 'low' : process.env.WIIMAGINE_EFFORT;
      r = await run(hermes, ['chat', '-Q', '--query-file', '-', '--ignore-rules', '--max-turns', '1', '-t', 'todo', '--source', 'tool',
        ...(model ? ['-m', model] : []), ...(effort ? ['--reasoning', effort] : []), ...(image ? ['--image', image] : [])], { seconds, input: question, cwd: empty });
    } else if (agent === 'command') {
      r = await run('/bin/sh', ['-c', process.env.WIIMAGINE_COMMAND ?? 'false'], { seconds, input: question, cwd: empty });
    } else throw new Error('There is no such agent: ' + agent);
    if (r.code === 137) throw new Error('Hermes took too long to answer.');
    if (r.code || !r.out.trim()) {
      console.error('[agent]', r.code, r.out.slice(-800));
      if (/hermes setup/.test(r.out)) throw new Error(NO_MODEL);
      throw new Error('Hermes did not answer on the PC.');
    }
    return r.out;
  } finally {
    rmSync(empty, { recursive: true, force: true });
  }
}
