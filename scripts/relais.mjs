// For scripts/chaine.sh only: stands between the emulated Wii and the real PC side, in the emulator's network.
// It passes everything on, says where the PC is, and types the four digits as the player would.
// (It finds them by trying all ten thousand: see "Pairing" in the README for what that means.)
import { createHmac } from 'node:crypto';
import { createSocket } from 'node:dgram';
import { createServer } from 'node:http';

const PC = `http://host.docker.internal:${process.env.PORT ?? 8014}`, here = { origin: `http://localhost:${process.env.PORT ?? 8014}` };
const s = createSocket('udp4');
setInterval(() => s.send(`WIIMAGINE1\nid=${process.env.ID}\nport=8014\n`, 8015, '127.0.0.1'), 1000);
let done = '';
createServer(async (req, res) => {
  const parts = [];
  for await (const d of req) parts.push(d);
  const body = Buffer.concat(parts), post = req.method === 'POST';
  if (!/etat|telephone$/.test(req.url)) console.log(req.method, req.url, body.toString().slice(0, 300).replace(/\n/g, ' | '));
  if (req.url === '/wii/relier' && done !== body.toString()) {
    const f = Object.fromEntries(body.toString().split('\n').map((l) => l.split('=')));
    for (let i = 0; i < 10000; i++) {
      const code = String(i).padStart(4, '0');
      if (createHmac('sha256', code).update(`wii:${f.wii}:${f.nonce}`).digest('hex') !== f.preuve) continue;
      done = body.toString();
      setTimeout(() => ask('/pc/code', 'POST', code, here).then((r) => r.text()).then((t) => console.log('code', t)), 2500);
    }
  }
  try {
    const r = await ask(req.url, req.method, post ? body : undefined, req.headers['x-wiimagine'] ? { 'x-wiimagine': req.headers['x-wiimagine'] } : {});
    const b = Buffer.from(await r.arrayBuffer());
    if (process.env.IDEE && req.url === '/wii/telephone' && post) {
      const code = b.toString().match(/code=(\w+)/)[1];
      setTimeout(() => ask(`/t/${code}/envoi`, 'POST', process.env.IDEE), 5000);
    }
    res.writeHead(r.status, { 'content-length': b.length }).end(b);
  } catch (e) { console.log(String(e)); res.destroy(); }
}).listen(8014);

// fetch() always writes its own Host: the PC page only answers to "localhost".
import { request } from 'node:http';
function ask(path, method, body, headers = {}) {
  return new Promise((ok, no) => {
    const r = request(PC + path, { method, headers: { ...headers, host: here.origin.slice(7), ...(body ? { 'content-length': Buffer.byteLength(body) } : {}) } }, async (a) => {
      const p = [];
      for await (const d of a) p.push(d);
      ok(new Response([204, 304].includes(a.statusCode) ? null : Buffer.concat(p), { status: a.statusCode }));
    });
    r.on('error', no);
    r.end(body);
  });
}
