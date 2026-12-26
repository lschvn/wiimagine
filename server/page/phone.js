const $ = (id) => document.getElementById(id);
let code = (location.pathname.match(/^\/t\/([a-z0-9]{4})$/i)?.[1] ?? '').toUpperCase();
const show = (id) => { for (const k of ['enter', 'tell', 'done']) $(k).hidden = k !== id; };
const count = () => { const n = [...$('idea').value].length; $('n').value = `${n}/240`; $('send').disabled = !$('idea').value.trim(); };

async function open() {
  if (!code) return show('enter');
  const r = await fetch(`/t/${code}/send`).catch(() => null);
  if (!r?.ok) {
    $('wrong').textContent = !r ? 'The PC does not answer.' : r.status === 429 ? 'Too many tries. Wait a minute.' : 'This code is no longer valid. Look at your TV.';
    return show('enter');
  }
  const { type, name, sent } = await r.json();
  $('title').textContent = type === 'new' ? 'Describe your game' : type === 'improve' ? `Improve ${name || 'your game'}` : `Change ${name || 'this game'}`;
  $('question').textContent = type === 'new' ? 'Your idea' : 'What you want to change';
  $('paired').textContent = `Linked to your Wii, code ${code}`;
  show(sent ? 'done' : 'tell');
}
$('enter').addEventListener('submit', (e) => { e.preventDefault(); code = $('code').value.trim().toUpperCase(); open(); });
$('idea').addEventListener('input', count);
$('tell').addEventListener('submit', async (e) => {
  e.preventDefault();
  $('send').disabled = true;
  const r = await fetch(`/t/${code}/send`, { method: 'POST', body: $('idea').value }).catch(() => null);
  if (r?.ok) return show('done');
  $('paired').className = 'bad';
  $('paired').textContent = r?.status === 404 ? 'The Wii is no longer waiting for your idea. Open the code again on the TV.' : 'It could not be sent. Check that your phone is on the same network.';
  count();
});
open();
