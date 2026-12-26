const $ = (id) => document.getElementById(id);
let code = (location.pathname.match(/^\/t\/([a-z0-9]{4})$/i)?.[1] ?? '').toUpperCase();
const show = (id) => { for (const k of ['entrer', 'raconter', 'fini']) $(k).hidden = k !== id; };
const count = () => { const n = [...$('idee').value].length; $('n').value = `${n}/240`; $('envoyer').disabled = !$('idee').value.trim(); };

async function open() {
  if (!code) return show('entrer');
  const r = await fetch(`/t/${code}/envoi`).catch(() => null);
  if (!r?.ok) {
    $('faux').textContent = !r ? 'Le PC ne répond pas.' : r.status === 429 ? 'Trop d’essais. Attends une minute.' : 'Ce code n’est plus valable. Regarde ta télé.';
    return show('entrer');
  }
  const { type, nom, envoye } = await r.json();
  $('titre').textContent = type === 'neuf' ? 'Raconte ton jeu' : type === 'ameliore' ? `Améliore ${nom || 'ton jeu'}` : `Change ${nom || 'ce jeu'}`;
  $('question').textContent = type === 'neuf' ? 'Ton idée' : 'Ce que tu veux changer';
  $('relie').textContent = `Relié à ta Wii, code ${code}`;
  show(envoye ? 'fini' : 'raconter');
}
$('entrer').addEventListener('submit', (e) => { e.preventDefault(); code = $('code').value.trim().toUpperCase(); open(); });
$('idee').addEventListener('input', count);
$('raconter').addEventListener('submit', async (e) => {
  e.preventDefault();
  $('envoyer').disabled = true;
  const r = await fetch(`/t/${code}/envoi`, { method: 'POST', body: $('idee').value }).catch(() => null);
  if (r?.ok) return show('fini');
  $('relie').className = 'non';
  $('relie').textContent = r?.status === 404 ? 'La Wii n’attend plus ton idée. Rouvre le code sur la télé.' : 'L’envoi n’a pas marché. Vérifie que ton téléphone est sur le même réseau.';
  count();
});
open();
