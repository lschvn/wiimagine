const $ = (id) => document.getElementById(id);
const post = (path, body) => fetch('/pc/' + path, { method: 'POST', body }).then((r) => r.json());
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
let shelf = '', shown = -1, touched = false;

async function refresh() {
  const e = await fetch('/pc/state').then((r) => r.json()).catch(() => null);
  if (!e) { $('state').textContent = 'The Wiimagine program is stopped.'; $('state').className = 'bad'; return; }
  const wrong = !e.docker ? 'Docker is not running: open Docker, Wiimagine will carry on by itself.' : e.agent;
  $('state').className = wrong ? 'bad' : '';
  $('state').textContent = wrong || (e.ready ? 'Ready. Leave this computer on while a game is being made.' : e.doing ? e.doing + '...' : 'Getting ready...');
  $('paired').textContent = e.waiting ? 'Your Wii is waiting: type here the four digits shown on the TV.' : e.wiis.length
    ? 'Your Wii is linked. To link another one, open Wiimagine on it and type its code here.' : 'Open Wiimagine on the Wii and type here the four digits shown on the TV.';

  const j = e.job;
  $('workshop').hidden = !j;
  if (j) {
    $('name').textContent = j.name || 'A new game';
    $('say').textContent = j.state === 'ready' ? 'It is ready, on your Wii.' : j.state === 'failed' ? j.why : `Step ${j.step} of 5. ${j.say}`;
    $('say').className = j.state === 'failed' ? 'bad' : '';
    $('log').textContent = j.log.join('\n');
    if (j.preview !== shown) {
      shown = j.preview;
      $('preview').hidden = !shown;
      if (shown) { $('preview').onerror = () => { $('preview').hidden = true; }; $('preview').src = '/pc/preview?' + shown; }
    }
  }

  const now = JSON.stringify(e.games);
  if (now !== shelf) {
    shelf = now;
    $('none').hidden = e.games.length > 0;
    $('games').replaceChildren(...e.games.map((g) => {
      const v = g.versions.at(-1);
      return el('li', {}, g.disc ? el('div', { className: 'empty' }) : el('img', { src: `/pc/games/${g.id}/v${v.n}.png`, alt: '', loading: 'lazy' }), el('b', { textContent: g.name }),
        el('span', { className: 'small' }, `Version ${v.n}${g.disc ? '' : ', '}`, ...(g.disc ? [] : [el('a', { href: `/pc/games/${g.id}/v${v.n}.c`, textContent: 'its program' })])));
    }));
    $('home').textContent = `They are kept in ${e.home}.`;
  }
  if (!touched) $('folder').value = e.folder;
  if (!touched && e.folder) $('discs').textContent = e.discs === 1 ? '1 game found' : `${e.discs} games found`;
}

$('pair').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const { result } = await post('code', $('code').value);
  $('answer').className = result === 'paired' ? '' : 'bad';
  $('answer').textContent = { paired: 'It’s linked.', wrong: 'That is not the right code.', wait: 'Too many tries: wait thirty seconds.', nobody: 'No Wii is waiting for a code. Open Wiimagine on the Wii.' }[result];
  $('code').value = '';
  refresh();
});
$('folder').addEventListener('input', () => { touched = true; });
$('keep').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const r = await post('folder', $('folder').value);
  $('discs').className = r.error ? 'bad' : '';
  $('discs').textContent = r.error ?? '';
  if (!r.error) { touched = false; refresh(); }
});
refresh();
setInterval(refresh, 1500);
