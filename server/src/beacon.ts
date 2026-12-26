// Being found: a word on the network every two seconds for the Wii, and "wiimagine.local" for phones.
import { createHmac } from 'node:crypto';
import { createSocket } from 'node:dgram';
import { networkInterfaces } from 'node:os';
import { BEACON_PORT, config } from './config.ts';

type Address = { address: string; netmask: string };
export const addresses = (): Address[] => Object.entries(networkInterfaces())
  .flatMap(([name, l]) => (l ?? []).filter((a) => a.family === 'IPv4' && !a.internal && !/^(utun|docker|br-|veth|bridge|vmnet)/.test(name)));
const everyone = (a: Address) => {
  const ip = a.address.split('.').map(Number), m = a.netmask.split('.').map(Number);
  return ip.map((v, i) => (v & m[i]) | (~m[i] & 255)).join('.');
};

/** Signed for each paired Wii, address included: another machine cannot say "your PC is here now". */
export const word = (address: string, port: number) => Buffer.from(`WIIMAGINE1\nid=${config.id}\nport=${port}\n`
  + config.wiis.slice(-8).map((w, i) => `p${i}=${createHmac('sha256', w.key).update(`here:${config.id}:${address}:${port}`).digest('hex')}\n`).join(''));

export function beacons(port: number) {
  const s = createSocket({ type: 'udp4', reuseAddr: true });
  const extra = (process.env.WIIMAGINE_BEACONS ?? '').split(',').filter(Boolean);
  s.on('error', () => {});
  s.bind(() => {
    s.setBroadcast(true);
    const say = () => {
      for (const a of addresses()) s.send(word(a.address, port), BEACON_PORT, everyone(a), () => {});
      for (const to of extra) s.send(word(to, port), BEACON_PORT, to, () => {});
    };
    say();
    setInterval(say, 2000).unref();
  });
}

const NAME = Buffer.from('\x09wiimagine\x05local\x00', 'latin1');
export function mdns() {
  const s = createSocket({ type: 'udp4', reuseAddr: true });
  s.on('error', () => {}); // the QR code gives the address in numbers: this one is a comfort
  s.on('message', (q, from) => {
    if (q.length < 12 || q[2] & 0x80) return;
    const at = q.toString('latin1').toLowerCase().indexOf(NAME.toString('latin1'));
    if (at < 12) return;
    const type = q.readUInt16BE(at + NAME.length);
    if (type !== 1 && type !== 255) return;
    const same = addresses().find((a) => everyone(a) === everyone({ address: from.address, netmask: a.netmask })) ?? addresses()[0];
    if (!same) return;
    const head = Buffer.alloc(12), tail = Buffer.alloc(14);
    head.writeUInt16BE(0x8400, 2); head.writeUInt16BE(1, 6);
    tail.writeUInt16BE(1, 0); tail.writeUInt16BE(0x8001, 2); tail.writeUInt32BE(120, 4); tail.writeUInt16BE(4, 8);
    same.address.split('.').forEach((v, i) => { tail[10 + i] = +v; });
    s.send(Buffer.concat([head, NAME, tail]), 5353, '224.0.0.251', () => {});
  });
  s.bind(5353, () => { for (const a of addresses()) try { s.addMembership('224.0.0.251', a.address); } catch { /* not a multicast interface */ } });
}
