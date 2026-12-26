// Reads what the machine answered, and refuses programs that reach outside the kit.
// This catches mistakes and laziness; what protects the PC is the container.

export function program(answer: string) {
  const blocks = [...answer.matchAll(/```(?:c|C|cpp)?[ \t]*\r?\n([\s\S]*?)```/g)].map((m) => m[1]);
  const code = blocks.sort((a, b) => b.length - a.length)[0] ?? '';
  const note = answer.match(/^\W*NOTE\s*:\s*(.+)$/m)?.[1]?.replace(/[*_`"]/g, '').trim() ?? '';
  return { code, note };
}

const HEADERS = new Set(['wiimagine.h', 'stdio.h', 'stdlib.h', 'string.h', 'math.h', 'stdbool.h', 'stdint.h', 'stddef.h', 'stdarg.h', 'float.h', 'limits.h']);
const OUTSIDE = /\b(asm|__asm__|__attribute__|fopen|freopen|fdopen|open|creat|remove|rename|unlink|rmdir|mkdir|opendir|chdir|truncate|system|execv?e?|fork|syscall|exit|abort|longjmp|setjmp|(?:IOS|ISFS|ES|STM|DI|SYS|VIDEO|WPAD|PAD|GX|LWP|KEYBOARD|CONF|AUDIO|DSP|USB|SD|FAT|WII)_\w+|fat[A-Z]\w+|net_\w+|if_config\w*|home_\w+|bench_\w+|video_\w+|main)\b/;

export function objections(code: string): string[] {
  const bare = code.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, ' ').replace(/"(?:\\.|[^"\\\n])*"/g, (s, i, all) => (/#\s*include\s*$/.test(all.slice(0, i)) ? s : '""'));
  const r: string[] = [];
  if (code.length > 200_000) r.push('The program is too long.');
  for (const m of bare.matchAll(/^\s*#\s*include\s*[<"]([^>"\n]*)[>"]?/gm)) if (!HEADERS.has(m[1])) r.push(`#include of ${m[1]} is not allowed: only "wiimagine.h".`);
  if (/^\s*#\s*(?:pragma|embed|include_next|line)|_Pragma|%:|\?\?=|##/m.test(bare)) r.push('Only #include, #define and #if lines are allowed, without ## or _Pragma.');
  const o = bare.match(OUTSIDE);
  if (o) r.push(`"${o[0]}" is not part of the kit: games only use wiimagine.h.`);
  if (/0x[89cd][0-9a-f]{7}\s*\)?\s*[;)\]]?/i.test(bare) && /\(\s*(?:volatile\s+)?\w+(?:\s+\w+)*\s*\*\s*\)\s*0x/i.test(bare)) r.push('No fixed memory address.');
  for (const f of ['game_init', 'game_update', 'game_draw']) if (!new RegExp(`\\bvoid\\s+${f}\\s*\\(`).test(bare)) r.push(`${f}() is missing.`);
  return r;
}
