// The Wii shows four digits, the player types them on the PC. Each side proves to the other that it knows them,
// then the PC gives the Wii a long key, sent with every question from then on.
import { createHmac, randomBytes, timingSafeEqual } from 'node:crypto';
import { config, fields, saveConfig, today } from './config.ts';

const proof = (code: string, text: string) => createHmac('sha256', code).update(text).digest('hex');
const same = (a: string, b: string) => a.length === b.length && timingSafeEqual(Buffer.from(a), Buffer.from(b));
type Waiting = { nonce: string; proof: string; seen: number; answer?: string; refused?: boolean };
const waiting = new Map<string, Waiting>();
let wrong = 0, blocked = 0;

const recent = () => [...waiting].filter(([, w]) => Date.now() - w.seen < 6000);
export const someoneWaits = () => recent().length > 0;

/** A Wii asks. 202: not yet. 403: a wrong code was typed. 200: here is your key. */
export function knock(body: string): { status: number; text: string } {
  const { wii = '', nonce = '', proof = '' } = fields(body);
  if (!/^[0-9a-f]{16}$/.test(wii) || !/^[0-9a-f]{32}$/.test(nonce) || !/^[0-9a-f]{64}$/.test(proof)) return { status: 400, text: '' };
  let w = waiting.get(wii);
  if (!w || w.nonce !== nonce || w.proof !== proof) {
    if (waiting.size > 20) for (const [k, v] of waiting) if (Date.now() - v.seen > 6000) waiting.delete(k);
    if (waiting.size > 20) return { status: 429, text: '' };
    waiting.set(wii, (w = { nonce, proof: proof, seen: 0 }));
  }
  w.seen = Date.now();
  if (w.answer) {
    waiting.delete(wii);
    return { status: 200, text: w.answer };
  }
  if (w.refused) {
    w.refused = false;
    return { status: 403, text: '' };
  }
  return { status: 202, text: '' };
}

export function typed(code: string): 'paired' | 'wrong' | 'wait' | 'nobody' {
  if (Date.now() < blocked) return 'wait';
  if (!recent().length) return 'nobody';
  for (const [id, w] of recent()) {
    if (!/^\d{4}$/.test(code) || !same(proof(code, `wii:${id}:${w.nonce}`), w.proof)) continue;
    const key = randomBytes(16).toString('hex');
    w.answer = `key=${key}\nproof=${proof(code, `pc:${w.nonce}:${key}`)}\n`;
    config.wiis = [...config.wiis.filter((x) => x.id !== id), { id, key, since: today() }];
    saveConfig();
    wrong = 0;
    return 'paired';
  }
  for (const [, w] of recent()) w.refused = true;
  if (++wrong % 5 === 0) blocked = Date.now() + 30_000;
  return 'wrong';
}

export const known = (key: unknown) => typeof key === 'string' && key.length === 32 && config.wiis.some((w) => same(w.key, key));
