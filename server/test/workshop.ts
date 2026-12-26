// The making of a game with everything real but the writer (needs Docker): npm run test:workshop
// This writer is clumsy on purpose: its first program does not compile, the second crashes, the third works.
import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

// Not in the system's temporary folder: Docker Desktop does not see it on a Mac.
const scratch = join(import.meta.dirname, '../../.work');
mkdirSync(scratch, { recursive: true });
const dir = mkdtempSync(join(scratch, 'workshop-')), good = readFileSync(join(import.meta.dirname, '../../games/tiny.c'), 'utf8');
const say = (n: number, text: string) => writeFileSync(join(dir, `answer${n}`), text);
say(1, 'NAME: Café Hop\nSUMMARY: Jump over the hills.\nLOOP: Jump.\nIDEAS: hills');
say(2, 'NOTE: Nothing\n```c\n' + good.replace('wm_clamp(', 'wm_squeeze(') + '```');
say(3, '```c\n#define BROKEN 1\n' + good + '```');
say(4, 'NOTE: Safer jumps\n```c\n' + good + '```');
writeFileSync(join(dir, 'n'), '0');
process.env.WIIMAGINE_HOME = join(dir, 'home');
process.env.WIIMAGINE_AGENT = 'command';
process.env.WIIMAGINE_COMMAND = `n=$(( $(cat ${dir}/n) + 1 )); echo $n > ${dir}/n; cat > ${dir}/question$n; cat ${dir}/answer$n`;

const { start } = await import('../src/workshop.ts'), { game, source } = await import('../src/library.ts');
const j = start({ type: 'new', idea: 'A cup of coffee hops.', genre: 'platformer', mood: 'nature', players: '1', difficulty: '1' });
while (j.state === 'growing') await new Promise((ok) => setTimeout(ok, 200));
assert.equal(j.state, 'ready', j.why);
const question = (n: number) => readFileSync(join(dir, `question${n}`), 'utf8');
assert.match(question(2), /Name: Café Hop[\s\S]*wm_sprite_make/);
assert.match(question(3), /does not compile[\s\S]*game\.c:\d+[\s\S]*wm_squeeze/);
assert.match(question(4), /crashed after[\s\S]*exception 3[\s\S]*game_update at game\.c:\d+[\s\S]*Second lap/);
const g = game(j.game)!;
assert.equal(g.name, 'Café Hop');
assert.equal(g.versions.length, 1);
assert.equal(source(g, 1).trim(), good.trim());
console.log('ok: wrong, wrong, right. ' + dir);
