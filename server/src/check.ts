// Reads what the machine answered, and refuses programs that reach outside the kit.
// On the PC, the container is what protects. On the Wii there is no such thing: this is the only fence there,
// good against mistakes, not against someone who writes a bad program on purpose.

export function program(answer: string) {
  const blocks = [...answer.matchAll(/```(?:c|C|cpp)?[ \t]*\r?\n([\s\S]*?)```/g)].map((m) => m[1]);
  const code = blocks.sort((a, b) => b.length - a.length)[0] ?? '';
  const note = answer.match(/^\W*NOTE\s*:\s*(.+)$/m)?.[1]?.replace(/[*_`"]/g, '').trim() ?? '';
  return { code, note };
}

const HEADERS = new Set(['wiimagine.h', 'stdio.h', 'stdlib.h', 'string.h', 'math.h', 'stdbool.h', 'stdint.h', 'stddef.h', 'stdarg.h', 'float.h', 'limits.h']);

/** Before compiling: what the source may not hold. */
export function objections(code: string): string[] {
  // Comments and texts are read in one go, so that neither can hide inside the other.
  const bare = code.replace(/\\\r?\n/g, '').replace(/"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, (s) => (s[0] === '"' ? s : s[0] === "'" ? '0' : ' '));
  const words = bare.replace(/^\s*#\s*include[^\n]*/gm, '').replace(/"(?:\\.|[^"\\\n])*"/g, '""');
  const r: string[] = [];
  if (code.length > 200_000) r.push('The program is too long.');
  for (const m of bare.matchAll(/^\s*(?:#|%:)\s*include\b\s*([^\n]*)/gm)) {
    const name = m[1].match(/^[<"]([\w.]+)[>"]\s*$/)?.[1];
    if (!name || !HEADERS.has(name)) r.push(`#include ${m[1].trim()} is not allowed: only "wiimagine.h".`);
  }
  if (/^\s*#\s*(?:pragma|embed|include_next|line)|_Pragma|%:|##/m.test(words)) r.push('Only #include, #define and #if lines are allowed, without ## or _Pragma.');
  if (/\b(?:__)?asm(?:__)?\b|__attribute|__builtin_(?!expect|clz|ctz|popcount)|\b__has_/.test(words)) r.push('No assembly, attribute or compiler built-in.');
  if (/\bmain\s*\(/.test(words)) r.push('Do not define main().');
  if (/\*\s*\)\s*\(*\s*(?:0x[0-9a-f]{5,}|\d{6,})/i.test(words)) r.push('No fixed memory address.');
  for (const f of ['game_init', 'game_update', 'game_draw']) if (!new RegExp(`\\bvoid\\s+${f}\\s*\\(`).test(words)) r.push(`${f}() is missing.`);
  return r;
}

const MATHS = 'sin cos tan asin acos atan atan2 sinh cosh tanh exp exp2 expm1 log log2 log10 log1p pow sqrt cbrt hypot floor ceil round trunc rint nearbyint lround lrint fmod remainder modf frexp ldexp fabs fmin fmax fdim fma copysign'.split(' ');
const REST = `memcpy memmove memset memcmp memchr strlen strnlen strcpy strncpy strcat strncat strcmp strncmp strchr strrchr strstr strspn strcspn strpbrk strtok
  snprintf sprintf vsnprintf sscanf malloc calloc realloc free abs labs atoi atof strtol strtoul strtod strtof rand srand qsort bsearch div isalpha isdigit isalnum isspace isupper islower toupper tolower _ctype_ __errno`.split(/\s+/);
const ALLOWED = new Set([...MATHS, ...MATHS.map((m) => m + 'f'), ...REST]);

/** After compiling: every function the program calls that is neither the kit's nor plain calculation. */
export const outside = (symbols: string) => [...new Set(symbols.split('\n').map((l) => l.trim().split(/\s+/).pop() ?? '')
  .filter((s) => s && !s.startsWith('wm_') && !ALLOWED.has(s) && !/^_(?:save|rest)[gf]pr_|^__[a-z]+[sdt][if]\d?$|^_SDA2?_BASE_$/.test(s)))];
