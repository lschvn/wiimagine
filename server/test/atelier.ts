// The making of a game with everything real but the writer (needs Docker): npm run test:atelier
// This writer is clumsy on purpose: its first program does not compile, the second crashes, the third works.
import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

// Not in the system's temporary folder: Docker Desktop does not see it on a Mac.
const scratch = join(import.meta.dirname, '../../.travail');
mkdirSync(scratch, { recursive: true });
const dir = mkdtempSync(join(scratch, 'atelier-')), good = readFileSync(join(import.meta.dirname, '../../jeux/minuscule.c'), 'utf8');
const say = (n: number, text: string) => writeFileSync(join(dir, `reponse${n}`), text);
say(1, 'NOM: Élan d’été\nRESUME: Saute par-dessus les collines.\nBOUCLE: Jump.\nIDEES: hills');
say(2, 'NOTE: Rien\n```c\n' + good.replace('wm_clamp(', 'wm_serre(') + '```');
say(3, '```c\n#define CASSE 1\n' + good + '```');
say(4, 'NOTE: Sauts plus sûrs\n```c\n' + good + '```');
writeFileSync(join(dir, 'n'), '0');
process.env.WIIMAGINE_DOSSIER = join(dir, 'maison');
process.env.WIIMAGINE_AGENT = 'commande';
process.env.WIIMAGINE_COMMANDE = `n=$(( $(cat ${dir}/n) + 1 )); echo $n > ${dir}/n; cat > ${dir}/question$n; cat ${dir}/reponse$n`;

const { start } = await import('../src/workshop.ts'), { game, source } = await import('../src/library.ts');
const j = start({ type: 'neuf', idee: 'Un élan saute.', genre: 'plateforme', ambiance: 'nature', joueurs: '1', difficulte: '1' });
while (j.etat === 'creation') await new Promise((ok) => setTimeout(ok, 200));
assert.equal(j.etat, 'pret', j.raison);
const question = (n: number) => readFileSync(join(dir, `question${n}`), 'utf8');
assert.match(question(2), /Name: Élan d’été[\s\S]*wm_sprite_make/);
assert.match(question(3), /does not compile[\s\S]*jeu\.c:\d+[\s\S]*wm_serre/);
assert.match(question(4), /crashed after[\s\S]*exception 3[\s\S]*game_update at jeu\.c:\d+[\s\S]*Deuxième tour/);
const g = game(j.jeu)!;
assert.equal(g.nom, 'Élan d’été');
assert.equal(g.versions.length, 1);
assert.equal(source(g, 1).trim(), good.trim());
console.log('ok: wrong, wrong, right. ' + dir);
