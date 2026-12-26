// The PC side of Wiimagine: finds the Wii, makes the games, keeps them.
//
//   /wii/...  for the Wii, with the key it got when it was paired
//   /t/CODE   for a phone, while the Wii shows that code
//   /         on this computer only: pairing, what is happening, the games
import { randomInt } from 'node:crypto';
import { createServer, type IncomingMessage, type ServerResponse } from 'node:http';
import { existsSync, readFileSync } from 'node:fs';
import { extname, join } from 'node:path';
import { agent, agentTrouble } from './agent.ts';
import { addresses, beacons, mdns } from './beacon.ts';
import { config, fields, HOME, lines, plain, ROOT, saveConfig, today } from './config.ts';
import { dockerReady, prepare } from './containers.ts';
import { discs, looksRight } from './discs.ts';
import { readPx, toPng } from './images.ts';
import { card, folder, game, games, keepNotes, shelfRevision } from './library.ts';
import { knock, known, someoneWaits, typed } from './pairing.ts';
import { qrRows } from './qr.ts';
import { again, job, preview, seen, start } from './workshop.ts';

class No extends Error { status: number; constructor(status: number, why = '') { super(why); this.status = status; } }
type Phone = { code: string; type: string; name: string; text: string; until: number };
let phone: Phone | null = null, guesses = 0, port = 0;
setInterval(() => { guesses = 0; }, 60_000).unref();

function body(req: IncomingMessage, max = 65536): Promise<string> {
  return new Promise((ok, no) => {
    const parts: Buffer[] = [];
    let n = 0;
    req.on('data', (d: Buffer) => { n += d.length; if (n > max) { no(new No(413)); req.destroy(); } else parts.push(d); });
    req.on('end', () => ok(Buffer.concat(parts).toString('utf8')));
    req.on('error', no);
  });
}
function send(res: ServerResponse, status: number, data: string | Buffer = '', type = 'text/plain; charset=utf-8', more: Record<string, string> = {}) {
  const b = Buffer.from(data as string);
  res.writeHead(status, {
    'content-type': type, 'content-length': b.length, 'cache-control': 'no-store', 'x-content-type-options': 'nosniff', 'referrer-policy': 'no-referrer',
    'content-security-policy': "default-src 'none'; style-src 'self' 'unsafe-inline'; script-src 'self'; img-src 'self' data:; font-src 'self'; connect-src 'self'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'", ...more,
  });
  res.end(b);
}
const json = (res: ServerResponse, o: unknown) => send(res, 200, JSON.stringify(o), 'application/json');

/* ----------------------------------------------------------------- the Wii */

async function wii(req: IncomingMessage, res: ServerResponse, path: string) {
  const post = req.method === 'POST';
  if (path === 'pair' && post) {
    const r = knock(await body(req, 2000));
    return send(res, r.status, r.text);
  }
  if (!known(req.headers['x-wiimagine'])) throw new No(401);
  const id = path.match(/^games\/([a-z0-9-]{1,27})\/(card|cover|v(\d{1,4}))$/);
  if (id && !post) {
    const g = game(id[1]);
    if (!g) throw new No(404);
    if (id[2] === 'card') return send(res, 200, card(g));
    if (id[2] !== 'cover' && !g.versions.some((v) => v.n === +id[3])) throw new No(404);
    const f = join(folder(g.id), id[2] === 'cover' ? 'cover.px' : `v${+id[3]}.${g.disc ? 'pak' : 'dol'}`);
    if (!existsSync(f)) throw new No(404);
    return send(res, 200, readFileSync(f), 'application/octet-stream');
  }
  switch (`${post ? 'POST' : 'GET'} ${path}`) {
    case 'GET state': {
      const j = job && !job.seen ? job : null;
      return send(res, 200, lines({
        state: j?.state ?? 'idle', job: j?.id, game: j?.game, name: j?.name, step: j?.step, say: j ? plain(j.say, 150) : undefined, preview: j?.preview,
        version: j?.version || undefined, why: j?.why || undefined, games: shelfRevision(),
      }));
    }
    case 'POST create': {
      let n = 0;
      const o = fields((await body(req)).replace(/^moment=/gm, () => `moment${n++}=`));
      return begin(res, () => start(o));
    }
    case 'POST redo': { const o = fields(await body(req)); return begin(res, () => again(o.job)); }
    case 'POST seen': seen(fields(await body(req)).job); return send(res, 200);
    case 'GET preview': if (!preview) throw new No(404); return send(res, 200, preview, 'application/octet-stream');
    case 'GET discs': return send(res, 200, discs().map((d) => `${d.id}|${d.picture}|${+d.sure}|${plain(d.name, 44)}\n`).join(''));
    case 'GET games': return send(res, 200, games().map((g) => `${g.id}|${g.revision}\n`).join(''));
    case 'POST backup': {
      for (const l of (await body(req)).split('\n')) {
        const [name, version, scores = ''] = l.trim().split('|'), g = name ? game(name) : null;
        if (!g || !/^(-?\d{1,10} ?){1,16}$/.test(scores)) continue;
        g.scores = scores.trim(); g.chosen = +version || undefined;
        keepNotes(g);
      }
      return send(res, 200, lines({ date: today() }));
    }
    case 'POST phone': {
      const o = fields(await body(req)), letters = 'ACDEFGHJKLMNPQRTUVWXY34679';
      phone = { code: Array.from({ length: 4 }, () => letters[randomInt(letters.length)]).join(''), type: ['new', 'disc', 'improve'].includes(o.type) ? o.type : 'new', name: plain(o.name, 40), text: '', until: Date.now() + 30 * 60_000 };
      return send(res, 200, phoneCard(req));
    }
    case 'GET phone':
      if (!phone || Date.now() > phone.until) throw new No(404);
      return send(res, 200, phone.text ? lines({ text: phone.text }) : phoneCard(req));
    case 'POST phone/close': phone = null; return send(res, 200);
  }
  throw new No(404);
}
function begin(res: ServerResponse, f: () => { id: string; name: string }) {
  try {
    const j = f();
    send(res, 200, lines({ job: j.id, name: j.name }));
  } catch (e) { send(res, 200, lines({ why: plain((e as Error).message, 170) })); }
}
function phoneCard(req: IncomingMessage) {
  // The address the Wii itself used to reach this PC is one a phone on the same network can use.
  const at = (req.socket.localAddress ?? '').replace('::ffff:', '') + (port === 80 ? '' : ':' + port);
  return lines({ code: phone!.code, address: 'wiimagine.local' + (port === 80 ? '' : ':' + port) }) + qrRows(`HTTP://${at}/T/${phone!.code}`).map((r) => `qr=${r}\n`).join('');
}

/* ------------------------------------------------------- the phone, the PC */

const TYPES: Record<string, string> = { '.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.webp': 'image/webp', '.svg': 'image/svg+xml', '.woff2': 'font/woff2' };
function file(res: ServerResponse, dir: string, name: string) {
  const f = join(ROOT, dir, name);
  if (!/^[a-z0-9-]+\.[a-z0-9]+$/.test(name) || !TYPES[extname(name)] || !existsSync(f)) throw new No(404);
  send(res, 200, readFileSync(f), TYPES[extname(name)], extname(name) === '.html' ? {} : { 'cache-control': 'max-age=3600' });
}

async function fromPhone(req: IncomingMessage, res: ServerResponse, code: string) {
  if (guesses > 40) throw new No(429);
  const p = phone && Date.now() < phone.until && phone.code === code.toUpperCase() ? phone : null;
  if (!p) { guesses++; throw new No(404); }
  if (req.method !== 'POST') return json(res, { type: p.type, name: p.name, sent: !!p.text });
  const text = plain(await body(req, 4000), 240);
  if (!text) throw new No(400);
  p.text = text;
  json(res, { sent: true });
}

let health = { docker: false, agent: '', ready: false, doing: '' };
async function check() {
  health.docker = await dockerReady();
  health.agent = await agentTrouble();
  if (!health.docker || health.ready) return;
  try {
    await prepare((w) => { health.doing = w; console.log('  ' + w); });
    Object.assign(health, { ready: true, doing: '' });
  } catch (e) { health.doing = (e as Error).message; }
}

async function pc(req: IncomingMessage, res: ServerResponse, path: string) {
  // Only this computer, and only its own page: another site open in the browser must not be able to answer for you.
  const host = req.headers.host ?? '', mine = /^(localhost|127\.0\.0\.1)(:\d+)?$/.test(host);
  if (!mine || (req.method === 'POST' && req.headers.origin !== `http://${host}`)) throw new No(403);
  if (path === 'state') {
    const { order: _, ...j } = job ?? ({} as Partial<NonNullable<typeof job>>);
    return json(res, {
      ...health, who: agent, waiting: someoneWaits(), wiis: config.wiis.map((w) => w.since), job: job ? j : null,
      games: games().map((g) => ({ id: g.id, name: g.name, idea: g.idea, disc: g.disc, versions: g.versions.map((v) => ({ n: v.n, note: v.note })) })),
      folder: config.discs, discs: discs().length, home: HOME, addresses: addresses().map((a) => a.address),
    });
  }
  if (path === 'id') return send(res, 200, config.id);
  if (path === 'preview' && preview) return send(res, 200, toPng(readPx(preview)!), 'image/png');
  const f = path.match(/^games\/([a-z0-9-]{1,27})\/v(\d{1,4})\.(png|c)$/);
  if (f) {
    const at = join(folder(f[1]), `v${+f[2]}.${f[3]}`);
    if (!existsSync(at)) throw new No(404);
    return send(res, 200, readFileSync(at), f[3] === 'png' ? 'image/png' : 'text/plain; charset=utf-8');
  }
  if (req.method === 'POST' && path === 'code') return json(res, { result: typed((await body(req, 100)).trim()) });
  if (req.method === 'POST' && path === 'forget') { config.wiis = []; saveConfig(); return json(res, {}); }
  if (req.method === 'POST' && path === 'folder') {
    const dir = (await body(req, 2000)).trim();
    if (dir && !looksRight(dir)) return json(res, { error: 'This folder does not exist.' });
    config.discs = dir;
    saveConfig();
    return json(res, { discs: discs().length });
  }
  throw new No(404);
}

const server = createServer(async (req, res) => {
  try {
    const path = decodeURIComponent((req.url ?? '/').split('?')[0]).replace(/^\/+/, ''), local = /^(::ffff:)?127\./.test(req.socket.remoteAddress ?? '');
    if (path.startsWith('wii/')) return await wii(req, res, path.slice(4));
    if (path.startsWith('pc/')) { if (!local) throw new No(403); return await pc(req, res, path.slice(3)); }
    const t = path.match(/^t\/([a-z0-9]{4})\/send$/i);
    if (t) return await fromPhone(req, res, t[1]);
    if (path === '') return file(res, 'server/page', local ? 'pc.html' : 'phone.html');
    if (/^t(\/[a-z0-9]{0,8})?$/i.test(path)) return file(res, 'server/page', 'phone.html');
    if (path.startsWith('page/')) return file(res, 'server/page', path.slice(5));
    if (path.startsWith('art/')) return file(res, 'design/art', path.slice(4));
    if (path.startsWith('fonts/')) return file(res, 'design/fonts', path.slice(6));
    throw new No(404);
  } catch (e) {
    if (!(e instanceof No)) console.error(e);
    if (!res.headersSent) send(res, e instanceof No ? e.status : 500);
    else res.destroy();
  }
});
server.requestTimeout = 60_000;

const wanted = process.env.WIIMAGINE_PORT ? [+process.env.WIIMAGINE_PORT] : [80, 8014, 0];
function listen() {
  const p = wanted.shift();
  if (p === undefined) { console.error('No port is free.'); process.exit(1); }
  server.once('error', listen);
  server.listen(p, '0.0.0.0', () => {
    server.removeListener('error', listen);
    port = (server.address() as { port: number }).port;
    const here = `http://localhost${port === 80 ? '' : ':' + port}`;
    console.log(`Wiimagine is ready: open ${here}\nYour games are in ${HOME}`);
    beacons(port);
    if (process.env.WIIMAGINE_MDNS !== '0') mdns();
    check();
    setInterval(check, 60_000).unref();
  });
}
listen();
