// A small QR encoder: versions 1 to 4, correction level M, letters-and-digits or bytes.
const ALNUM = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:';
const DATA = [16, 28, 44, 64], EC = [10, 16, 26, 18], BLOCKS = [1, 1, 1, 2];

const exp: number[] = [], log: number[] = [];
for (let i = 0, v = 1; i < 255; i++) { exp[i] = v; log[v] = i; v = v & 128 ? (v << 1) ^ 0x11d : v << 1; }
const times = (a: number, b: number) => (a && b ? exp[(log[a] + log[b]) % 255] : 0);

function correction(data: number[], n: number) {
  let g = [1];
  for (let i = 0; i < n; i++) {
    const next = new Array(g.length + 1).fill(0);
    g.forEach((c, k) => { next[k] ^= c; next[k + 1] ^= times(c, exp[i]); });
    g = next;
  }
  const r = [...data, ...new Array(n).fill(0)];
  for (let i = 0; i < data.length; i++) {
    const c = r[i];
    if (c) g.forEach((v, k) => { r[i + k] ^= times(v, c); });
  }
  return r.slice(data.length);
}

const MASKS: ((x: number, y: number) => boolean)[] = [
  (x, y) => (x + y) % 2 === 0, (_, y) => y % 2 === 0, (x) => x % 3 === 0, (x, y) => (x + y) % 3 === 0,
  (x, y) => ((y >> 1) + Math.floor(x / 3)) % 2 === 0, (x, y) => ((x * y) % 2) + ((x * y) % 3) === 0,
  (x, y) => (((x * y) % 2) + ((x * y) % 3)) % 2 === 0, (x, y) => (((x + y) % 2) + ((x * y) % 3)) % 2 === 0,
];

function penalty(m: boolean[][]) {
  const n = m.length, turned = m.map((_, y) => m.map((r) => r[y]));
  let p = 0, dark = 0;
  for (const side of [m, turned]) for (const row of side) {
    const s = row.map((v) => (v ? '1' : '0')).join('');
    for (const run of s.match(/0+|1+/g) ?? []) if (run.length >= 5) p += run.length - 2;
    for (let i = 0; i + 11 <= n; i++) { const t = s.slice(i, i + 11); if (t === '10111010000' || t === '00001011101') p += 40; }
  }
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    dark += +m[y][x];
    if (x + 1 < n && y + 1 < n && m[y][x] === m[y][x + 1] && m[y][x] === m[y + 1][x] && m[y][x] === m[y + 1][x + 1]) p += 3;
  }
  return p + 10 * Math.floor(Math.abs((dark * 100) / (n * n) - 50) / 5);
}

export function qr(text: string): boolean[][] {
  const alnum = [...text].every((c) => ALNUM.includes(c)), bytes = [...Buffer.from(text)];
  const size = alnum ? 4 + 9 + Math.floor(text.length / 2) * 11 + (text.length % 2) * 6 : 4 + 8 + bytes.length * 8;
  const v = DATA.findIndex((d) => size <= d * 8);
  if (v < 0) throw new Error('too long for this QR encoder');
  let bits = '';
  const put = (value: number, n: number) => { bits += value.toString(2).padStart(n, '0'); };
  if (alnum) {
    put(2, 4); put(text.length, 9);
    for (let i = 0; i < text.length; i += 2) {
      const a = ALNUM.indexOf(text[i]);
      i + 1 < text.length ? put(a * 45 + ALNUM.indexOf(text[i + 1]), 11) : put(a, 6);
    }
  } else {
    put(4, 4); put(bytes.length, 8);
    bytes.forEach((b) => put(b, 8));
  }
  bits += '0'.repeat(Math.min(4, DATA[v] * 8 - bits.length));
  bits += '0'.repeat((8 - (bits.length % 8)) % 8);
  const data = (bits.match(/.{8}/g) ?? []).map((b) => parseInt(b, 2));
  for (let i = 0; data.length < DATA[v]; i++) data.push(i % 2 ? 0x11 : 0xec);

  const per = DATA[v] / BLOCKS[v], blocks = Array.from({ length: BLOCKS[v] }, (_, i) => data.slice(i * per, (i + 1) * per)), ecs = blocks.map((b) => correction(b, EC[v]));
  const all: number[] = [];
  for (let i = 0; i < per; i++) blocks.forEach((b) => all.push(b[i]));
  for (let i = 0; i < EC[v]; i++) ecs.forEach((b) => all.push(b[i]));

  const n = 21 + v * 4, m: (boolean | null)[][] = Array.from({ length: n }, () => new Array(n).fill(null));
  const square = (cx: number, cy: number, r: number, on: (d: number) => boolean) => {
    for (let y = -r; y <= r; y++) for (let x = -r; x <= r; x++)
      if (m[cy + y]?.[cx + x] !== undefined) m[cy + y][cx + x] = on(Math.max(Math.abs(x), Math.abs(y)));
  };
  for (const [x, y] of [[3, 3], [n - 4, 3], [3, n - 4]]) square(x, y, 4, (d) => d !== 2 && d !== 4);
  if (v) square(n - 7, n - 7, 2, (d) => d !== 1);
  for (let i = 8; i < n - 8; i++) m[6][i] = m[i][6] = i % 2 === 0;
  const format = (mask: number, into: (boolean | null)[][]) => {
    let f = mask; // level M is 00
    let r = f << 10;
    for (let i = 14; i >= 10; i--) if ((r >> i) & 1) r ^= 0x537 << (i - 10);
    f = ((f << 10) | r) ^ 0x5412;
    for (let i = 0; i < 15; i++) {
      const b = ((f >> i) & 1) === 1;
      into[i < 6 ? i : i < 8 ? i + 1 : n - 15 + i][8] = b;
      into[8][i < 8 ? n - 1 - i : i < 9 ? 7 : 14 - i] = b;
    }
    into[n - 8][8] = true;
  };
  format(0, m);
  const free = m.map((r) => r.map((c) => c === null));
  let k = 0;
  for (let right = n - 1; right > 0; right -= 2) {
    if (right === 6) right--;
    const up = ((right + 1) & 2) === 0;
    for (let i = 0; i < n; i++) for (const x of [right, right - 1]) {
      const y = up ? n - 1 - i : i;
      if (!free[y][x]) continue;
      m[y][x] = k < all.length * 8 && ((all[k >> 3] >> (7 - (k & 7))) & 1) === 1;
      k++;
    }
  }
  let best: boolean[][] = [], score = Infinity;
  MASKS.forEach((mask, i) => {
    const t = m.map((r, y) => r.map((c, x) => (free[y][x] && mask(x, y) ? !c : !!c)));
    format(i, t);
    const p = penalty(t);
    if (p < score) { score = p; best = t; }
  });
  return best;
}

/** One hexadecimal word per row, left to right: what the Wii reads. */
export const qrRows = (text: string) => qr(text).map((r) => (r.map((b) => +b).join('').padEnd(Math.ceil(r.length / 4) * 4, '0').match(/.{4}/g) ?? []).map((h) => parseInt(h, 2).toString(16)).join(''));
