// A small PNG reader and writer: 8-bit grey, RGB and RGBA, no interlacing.
import { deflateSync, inflateSync } from 'node:zlib';

export type Image = { w: number; h: number; rgba: Uint8Array };

const TABLE = new Uint32Array(256).map((_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
export const crc32 = (b: Uint8Array): number => {
  let c = 0xffffffff;
  for (const x of b) c = TABLE[(c ^ x) & 255]! ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
};

export function encodePng(w: number, h: number, data: Uint8Array, channels: 1 | 3 | 4): Buffer {
  const chunk = (type: string, body: Uint8Array): Buffer => {
    const out = Buffer.alloc(body.length + 12);
    out.writeUInt32BE(body.length, 0);
    out.write(type, 4, 'latin1');
    out.set(body, 8);
    out.writeUInt32BE(crc32(out.subarray(4, body.length + 8)), body.length + 8);
    return out;
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(w, 0);
  head.writeUInt32BE(h, 4);
  head.set([8, channels === 1 ? 0 : channels === 3 ? 2 : 6, 0, 0, 0], 8);
  const stride = w * channels;
  const raw = Buffer.alloc((stride + 1) * h);
  for (let y = 0; y < h; y++) {
    // "Up" on every line but the first: cheap, and good enough on flat pictures.
    raw[y * (stride + 1)] = y ? 2 : 0;
    for (let x = 0; x < stride; x++) raw[y * (stride + 1) + 1 + x] = data[y * stride + x]! - (y ? data[(y - 1) * stride + x]! : 0);
  }
  return Buffer.concat([
    Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk('IHDR', head), chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', new Uint8Array()),
  ]);
}

export function decodePng(file: Uint8Array): Image {
  const b = Buffer.from(file.buffer, file.byteOffset, file.length);
  if (b.length < 33 || b.readUInt32BE(0) !== 0x89504e47) throw new Error('not a PNG');
  const w = b.readUInt32BE(16), h = b.readUInt32BE(20), type = b[25]!;
  const ch = ({ 0: 1, 2: 3, 4: 2, 6: 4 } as Record<number, number>)[type];
  if (b[24] !== 8 || !ch || b[28] !== 0) throw new Error('unsupported PNG');
  const parts: Buffer[] = [];
  for (let at = 8; at + 12 <= b.length;) {
    const n = b.readUInt32BE(at);
    if (b.toString('latin1', at + 4, at + 8) === 'IDAT') parts.push(b.subarray(at + 8, at + 8 + n));
    at += n + 12;
  }
  const raw = inflateSync(Buffer.concat(parts)), stride = w * ch, px = new Uint8Array(stride * h);
  for (let y = 0; y < h; y++) {
    const f = raw[y * (stride + 1)], from = y * (stride + 1) + 1, to = y * stride;
    for (let x = 0; x < stride; x++) {
      const a = x >= ch ? px[to + x - ch]! : 0, up = y ? px[to + x - stride]! : 0, c = x >= ch && y ? px[to + x - stride - ch]! : 0;
      let p = 0;
      if (f === 1) p = a;
      else if (f === 2) p = up;
      else if (f === 3) p = (a + up) >> 1;
      else if (f === 4) {
        const q = a + up - c, da = Math.abs(q - a), db = Math.abs(q - up), dc = Math.abs(q - c);
        p = da <= db && da <= dc ? a : db <= dc ? up : c;
      }
      px[to + x] = raw[from + x]! + p;
    }
  }
  if (ch === 4) return { w, h, rgba: px };
  const rgba = new Uint8Array(w * h * 4);
  for (let i = 0; i < w * h; i++) {
    const g = px[i * ch]!;
    rgba.set(ch >= 3 ? [g, px[i * ch + 1]!, px[i * ch + 2]!, 255] : [g, g, g, ch === 2 ? px[i * 2 + 1]! : 255], i * 4);
  }
  return { w, h, rgba };
}
