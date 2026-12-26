const $ = (id) => document.getElementById(id);
const post = (path, body) => fetch('/pc/' + path, { method: 'POST', body }).then((r) => r.json());
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
let shelf = '', shown = -1, touched = false;

async function refresh() {
  const e = await fetch('/pc/etat').then((r) => r.json()).catch(() => null);
  if (!e) { $('etat').textContent = 'Le programme Wiimagine est arrêté.'; $('etat').className = 'non'; return; }
  const wrong = !e.docker ? 'Docker n’est pas lancé : ouvre Docker, Wiimagine continuera tout seul.' : !e.agent ? 'Hermès n’est pas installé sur cet ordinateur.' : '';
  $('etat').className = wrong ? 'non' : '';
  $('etat').textContent = wrong || (e.pret ? 'Prêt. Laisse cet ordinateur allumé pendant qu’un jeu se crée.' : e.quoi ? e.quoi + '...' : 'Préparation...');
  $('relie').textContent = e.attend ? 'Ta Wii attend : tape ici les quatre chiffres affichés sur la télé.' : e.wiis.length
    ? 'Ta Wii est reliée. Pour en relier une autre, ouvre Wiimagine dessus et tape son code ici.' : 'Ouvre Wiimagine sur la Wii et tape ici les quatre chiffres affichés sur la télé.';

  const j = e.travail;
  $('atelier').hidden = !j;
  if (j) {
    $('nom').textContent = j.nom || 'Un nouveau jeu';
    $('dit').textContent = j.etat === 'pret' ? 'Il est prêt, sur ta Wii.' : j.etat === 'echec' ? j.raison : `Étape ${j.etape} sur 5. ${j.dit}`;
    $('dit').className = j.etat === 'echec' ? 'non' : '';
    $('log').textContent = j.log.join('\n');
    if (j.apercu !== shown) {
      shown = j.apercu;
      $('apercu').hidden = !shown;
      if (shown) { $('apercu').onerror = () => { $('apercu').hidden = true; }; $('apercu').src = '/pc/apercu?' + shown; }
    }
  }

  const now = JSON.stringify(e.jeux);
  if (now !== shelf) {
    shelf = now;
    $('aucun').hidden = e.jeux.length > 0;
    $('jeux').replaceChildren(...e.jeux.map((g) => {
      const v = g.versions.at(-1);
      return el('li', {}, g.disque ? el('div', { className: 'rien' }) : el('img', { src: `/pc/jeux/${g.id}/v${v.n}.png`, alt: '', loading: 'lazy' }), el('b', { textContent: g.nom }),
        el('span', { className: 'petit' }, `Version ${v.n}${g.disque ? '' : ', '}`, ...(g.disque ? [] : [el('a', { href: `/pc/jeux/${g.id}/v${v.n}.c`, textContent: 'son programme' })])));
    }));
    $('chez').textContent = `Ils sont rangés dans ${e.chez}.`;
  }
  if (!touched) $('dossier').value = e.dossier;
  if (!touched && e.dossier) $('disques').textContent = e.disques === 1 ? '1 jeu trouvé' : `${e.disques} jeux trouvés`;
}

$('relier').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const { resultat } = await post('code', $('code').value);
  $('reponse').className = resultat === 'relie' ? '' : 'non';
  $('reponse').textContent = { relie: 'C’est relié.', faux: 'Ce n’est pas le bon code.', attends: 'Trop d’essais : attends trente secondes.', personne: 'Aucune Wii n’attend de code. Ouvre Wiimagine sur la Wii.' }[resultat];
  $('code').value = '';
  refresh();
});
$('dossier').addEventListener('input', () => { touched = true; });
$('ranger').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const r = await post('dossier', $('dossier').value);
  $('disques').className = r.erreur ? 'non' : '';
  $('disques').textContent = r.erreur ?? '';
  if (!r.erreur) { touched = false; refresh(); }
});
refresh();
setInterval(refresh, 1500);
