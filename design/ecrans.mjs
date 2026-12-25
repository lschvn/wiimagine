// The Wii screens, as HTML. `tools/bake.mjs` photographs them for the Wii.
//
//   data-w="name"            an element the pointer can touch: it leaves the background and becomes a sprite
//   data-s="vise,choisi"     the states to photograph on top of the resting one ("a+b" = both classes)
//   data-t="name"            text written by the Wii: only its box, size, weight and colour are kept
//   data-a="right|center"    alignment of that text       data-v="middle"  vertical centring
//   data-z="name"            a bare rectangle the Wii needs to know

const TRACES = {
  gauche: '<path d="M14.5 5.5L8 12l6.5 6.5"/>', droite: '<path d="M9.5 5.5L16 12l-6.5 6.5"/>',
  coche: '<path d="M5 12.8l4.6 4.6L19 7.5" stroke-width="3.2"/>',
  souffle: '<path d="M3 9h10.5a2.8 2.8 0 1 0-2.8-2.8M3 13h15a3 3 0 1 1-3 3M3 17h7"/>',
  plus: '<path d="M12 5v14M5 12h14"/>', moins: '<path d="M5 12h14"/>',
};
const PLEINS = {
  jouer: '<path d="M7 4.6v14.8c0 1 1.100 1.600 2 1.100l11.600-7.400c.8-.5.8-1.700 0-2.200L9 3.500c-.9-.5-2 .1-2 1.100z"/>',
  crayon: '<path d="M4 20l1.200-5L15.800 4.400a2 2 0 0 1 2.800 0l1 1a2 2 0 0 1 0 2.800L9 18.800z"/>',
  cle: '<path d="M21.500 6.300a6 6 0 0 1-7.900 7.200L7.200 20a2.300 2.300 0 0 1-3.300-3.300l6.500-6.400a6 6 0 0 1 7.200-7.900l-3.500 3.500.6 3.300 3.300.6z"/>',
  maison: '<path d="M12.900 2.900l8.700 7.700c.9.800.4 2-.8 2H19.400v7.200c0 .8-.6 1.400-1.400 1.400h-3.700v-5.700H9.700v5.700H6c-.8 0-1.400-.6-1.400-1.400v-7.200H3.200c-1.200 0-1.700-1.200-.8-2l8.700-7.700c.5-.5 1.300-.5 1.800 0z"/>',
};
const trait = (n, t = 24, e = 3.4, vb = '0 0 24 24', w = t) =>
  `<svg width="${w}" height="${t}" viewBox="${vb}" fill="none" stroke="currentColor" stroke-width="${e}" stroke-linecap="round" stroke-linejoin="round" style="flex:none;display:block">${TRACES[n]}</svg>`;
const plein = (n, t = 24) => `<svg width="${t}" height="${t}" viewBox="0 0 24 24" fill="currentColor" style="flex:none;display:block">${PLEINS[n]}</svg>`;
const flecheG = trait('gauche', 24, 3.4, '6.3 0 9.9 24', 9.9), flecheD = trait('droite', 24, 3.4, '7.8 0 9.9 24', 9.9);

const art = (n, css = '') => `<img src="art/${n}.webp" alt="" style="${css}">`;
const pose = (n, css) => art(n, 'position:absolute;' + css);
const icone = (n, boite, taille, css = '') => `<span class="ic" style="width:${boite}px;height:${boite}px;${css}">${art('icone-' + n, `width:${taille}px;height:${taille}px`)}</span>`;
const herbe = (n = 'jour', bas = -44) => pose('herbe-' + n, `left:0;bottom:${bas}px;width:854px;height:115px`);
const bouton = (w, texte, { cls = '', css = '', avant = '', apres = '', etats = 'vise' } = {}) =>
  `<span class="b f ${cls}" data-w="${w}" data-s="${etats}" style="${css}">${avant}<span>${texte}</span>${apres}</span>`;
const retour = (texte = 'Retour') => bouton('retour', texte, { avant: flecheG });
// A French "?" or "!" stands a thin space away from its word.
const fin = (t) => t.replace(/ ([?!])/g, '<span style="margin-left:.18em">$1</span>');
const ecran = (fond, corps) => `<div class="e ${fond}">${corps}</div>`;
const panneau = (titre, droite, corps, bas) => `${herbe()}
<div class="panneau"><div class="tete">${titre.startsWith('<') ? titre : `<h1>${fin(titre)}</h1>`}${droite}</div><div class="trait"></div>${corps}</div>
<div class="bas">${bas}</div>`;
const texteDroite = (t, exemple) => `<span class="droite" data-t="${t}" data-a="right">${exemple}</span>`;

// ---------------------------------------------------------------- écrans

const titre = () => ecran('titre', `
${pose('pissenlit', 'left:-14px;top:42px;height:470px')}
${pose('herbe-jour', 'left:0;bottom:-58px;width:854px;height:115px')}
<img class="abs" src="art/logo.svg" alt="" style="left:305px;top:98px;width:514px">
<p class="abs" style="left:312px;top:288px;width:500px;text-align:center;font-size:24px;font-weight:700;letter-spacing:-.015em;color:var(--nuit)">Souffle une idée, joue à ton jeu.</p>
<span class="abs f" data-w="a" data-s="vise" style="left:402px;top:344px;width:320px;height:58px;border-radius:29px;border:3px solid #7CC4E4;--tr:#6FA9C4;background:linear-gradient(#fff,#fff 48%,#E6F1F6);display:flex;align-items:center;justify-content:center;gap:12px;font-size:20px;font-weight:800;color:var(--profond)"><span>Appuie sur</span><span class="rond" style="width:36px;height:36px"><b style="font-size:19px;line-height:1">A</b></span></span>
<p class="abs" style="left:402px;bottom:14px;width:320px;text-align:center;font-size:16px;font-weight:700;color:#fff;text-shadow:0 1px 2px rgba(15,61,6,.95),0 0 6px rgba(15,61,6,.7)">Projet amateur, sans lien avec Nintendo</p>`);

const carteAccueil = (w, x, image, css, degrade, filet, couleur, nom, dit) => `
<div class="abs f" data-w="${w}" data-s="vise" style="left:${x}px;top:92px;width:373px;height:222px;border:5px solid #fff;border-radius:42px/36px;overflow:hidden;background:radial-gradient(circle at 50% 20%,#fff,rgba(255,255,255,0) 60%),linear-gradient(${degrade})">
${pose(image, css)}${w === 'feuille' ? pose('graine-bleue', 'left:276px;top:2px;height:84px;rotate:24deg') : ''}
<span class="abs" style="left:0;right:0;bottom:0;height:64px;padding:0 20px;background:linear-gradient(rgba(255,255,255,.96),rgba(243,249,250,.96));border-top:2px solid ${filet};display:flex;flex-direction:column;justify-content:center"><span style="font-size:24px;line-height:1.15;font-weight:800;color:${couleur}">${nom}</span><span style="font-size:16px;line-height:1.25">${dit}</span></span></div>`;
const petiteCarte = 'border:4px solid #fff;border-radius:32px/28px;background:repeating-linear-gradient(180deg,rgba(176,208,222,.17) 0 2px,transparent 2px 4px),linear-gradient(#fff,#E8F3F8)';

const accueil = () => ecran('jour', `
${pose('herbe-jour', 'left:0;bottom:-66px;width:854px;height:115px')}
<img class="abs" src="art/logo.svg" alt="" style="left:42px;top:10px;width:183px">
<div class="abs" style="right:48px;top:28px;height:44px;width:262px;padding:0 18px 0 8px;border-radius:22px;background:rgba(255,255,255,.92);box-shadow:0 3px 8px rgba(8,70,120,.25);display:flex;align-items:center;gap:10px;font-size:18px;font-weight:700">${icone('pc', 32, 38)}<span data-t="lien" style="flex:1;white-space:nowrap">PC relié</span><span style="width:2px;height:22px;background:#C3D3DB"></span><span data-t="heure" data-a="center" style="font-size:24px;font-weight:800;color:var(--profond);width:72px">14:32</span></div>
${carteAccueil('feuille', 44, 'accueil-feuille', 'left:44px;top:-6px;height:172px', '#59C2F0,#CDF1FC 62%,#fff', '#BFE4F3', 'var(--profond)', 'Feuille blanche', 'Un jeu tout neuf, à partir de ton idée')}
${carteAccueil('partir', 437, 'accueil-disque', 'left:50px;top:-8px;height:172px', '#9BD84A,#E3F7BE 62%,#fff', '#CDE8A6', '#2B7A10', 'Partir d’un jeu', 'Change un jeu Wii de ton PC')}
<div class="abs f" data-w="mesjeux" data-s="vise" style="left:44px;top:334px;width:452px;height:106px;${petiteCarte}">
<span class="abs" style="left:17px;top:21px;font-size:24px;line-height:1.25;font-weight:800;color:var(--profond)">Mes jeux</span><span class="abs" data-t="nombre" style="left:17px;top:52px;width:112px;font-size:16px">4 jeux</span>
${[0, 1, 2, 3].map((i) => `<span class="abs" data-z="vignette${i}" style="left:${135 + i * 64}px;top:11px;width:54px;height:76px"></span>`).join('')}
<span class="abs" style="right:14px;top:36px;color:var(--ciel)">${trait('droite', 26, 3)}</span></div>
<div class="abs f" data-w="encours" data-s="vise" style="left:516px;top:334px;width:172px;height:106px;${petiteCarte}">
<span class="abs" data-t="encours_nom" data-a="center" style="left:6px;right:6px;top:16px;height:22px;font-size:18px;line-height:1.2;font-weight:800;color:var(--profond);white-space:nowrap">Loutre Turbo</span><span class="abs" data-t="encours_dit" data-a="center" style="left:4px;right:4px;top:40px;font-size:16px;line-height:1.2;white-space:nowrap">En création, 4/5</span><span class="abs" data-z="encours_points" style="left:29px;top:69px;width:106px;height:14px"></span></div>
<div class="abs f" data-w="reglages" data-s="vise" style="left:708px;top:334px;width:102px;height:106px;${petiteCarte};display:flex;flex-direction:column;align-items:center;justify-content:center;gap:5px;font-size:16px;font-weight:700">${icone('reglages', 50, 60)}<span>Réglages</span></div>`);

const points = (n, total = 3) => `<span style="display:flex;gap:6px">${Array.from({ length: total }, (_, i) => `<i style="width:${i + 1 === n ? 32 : 14}px;height:14px;border-radius:7px;${i + 1 === n ? 'background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8' : i + 1 < n ? 'background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8' : 'background:#C6D6DE;box-shadow:inset 0 2px 0 #A9BFCA'}"></i>`).join('')}</span>`;
const badge = (css) => `<span class="abs rond vert seulement-choisi" style="width:32px;height:32px;${css}">${trait('coche', 18, 3.4)}</span>`;

const genres = [['plateforme', 'Plateforme'], ['course', 'Course'], ['tir', 'Tir'], ['reflexion', 'Réflexion'], ['aventure', 'Aventure'], ['surprise', 'Surprends-moi']];
const genre = () => ecran('jour', panneau('Quel genre de jeu ?', points(1), `
<div style="display:grid;grid-template-columns:repeat(3,1fr);gap:14px 16px">${genres.map(([id, nom]) => `
<div class="f tuile" data-w="${id}" data-s="vise,choisi,choisi+vise" style="position:relative;height:129px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;font-size:20px;font-weight:800">${icone(id, 80, 88)}<span>${nom}</span>${badge('right:-7px;top:-9px')}</div>`).join('')}</div>`,
  retour()));

const ambiances = [['mignon', 'Mignon'], ['rigolo', 'Rigolo'], ['sombre', 'Sombre'], ['retro', 'Rétro'], ['nature', 'Nature'], ['espace', 'Espace']];
const rail = (z) => `<div class="abs" data-z="${z}" style="left:0;right:0;top:0;height:34px"></div>`;
const ambiance = () => ecran('jour', panneau('Règle l’ambiance', points(2), `
${ambiances.map(([id, nom], i) => `
<div class="abs f tuile" data-w="${id}" data-s="vise,choisi,choisi+vise" style="left:${26 + (i % 3) * 144}px;top:${84 + Math.floor(i / 3) * 140}px;width:128px;height:124px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;font-size:20px;font-weight:800">${icone(id, 72, 82)}<span>${nom}</span>${badge('right:-7px;top:-9px')}</div>`).join('')}
<b class="abs" style="left:472px;top:82px;font-size:20px;font-weight:800;color:var(--profond)">Joueurs</b>
${[1, 2, 3, 4].map((n, i) => `<span class="abs f tuile" data-w="j${n}" data-s="vise,choisi,choisi+vise" style="left:${472 + i * 72.7}px;top:124px;width:58px;height:70px;border-radius:20px;display:grid;place-items:center;font-size:28px;font-weight:800">${n}${badge('right:-8px;top:-9px;width:28px;height:28px')}</span>`).join('')}
<b class="abs" style="left:472px;top:222px;font-size:20px;font-weight:800;color:var(--profond)">Difficulté</b>
<span class="abs" style="left:472px;top:268px;width:276px;height:60px">${rail('difficulte')}<span class="abs" style="left:0;top:35px;font-size:16px;color:var(--second)">Tranquille</span><span class="abs" style="right:0;top:35px;font-size:16px;color:var(--second)">Corsé</span></span>`,
  `${retour()}${bouton('suite', 'Continuer', { cls: 'vert', apres: flecheD })}`));

// One base for three screens: a new idea, an idea added to a disc game, an improvement.
const idee = () => ecran('jour', panneau('<h1 data-t="titre" style="width:470px">Raconte ton jeu</h1>', '<span class="droite" data-t="droite" data-a="right" style="color:var(--ardoise)">Loutre Turbo, version 3</span>', `
<div style="display:flex;gap:23px"><div style="width:542px"><div class="champ" style="height:78px;position:relative"><span class="abs" data-t="texte" style="left:18px;right:18px;top:8px;height:60px;font-size:18px;line-height:1.35;font-weight:700"></span><span class="abs" data-t="compte" data-a="right" style="right:15px;width:90px;bottom:10px;font-size:16px;color:var(--second)">0/240</span></div>
<div data-z="clavier" style="margin-top:14px;height:189px"></div></div>
<div class="f tuile" data-w="telephone" data-s="vise" style="width:158px;height:281px;display:flex;flex-direction:column;align-items:center;justify-content:center;text-align:center;font-size:18px;line-height:1.2;font-weight:800;color:var(--profond)">${icone('telephone', 80, 96)}<span style="margin-top:18px">Écrire avec<br>ton téléphone</span><span style="margin-top:10px;font-size:16px;font-weight:500;color:var(--second)">C’est plus rapide</span></div></div>`,
  `${retour()}${bouton('suite', 'Continuer', { cls: 'vert', apres: flecheD, etats: 'vise,eteint' })}`));

const voile = (corps) => `<div class="e">${corps}</div>`;
const modale = 'border:4px solid #fff;border-radius:36px/32px;background:linear-gradient(#FFF,#EBF4F8);box-shadow:0 0 0 2px #A9C8D6,0 10px 30px rgba(6,40,80,.35)';
const qr = () => voile(`<div class="abs" data-w="cadre" style="left:147px;top:58px;width:560px;height:352px;${modale}"><h1 class="abs" style="left:28px;top:20px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:var(--profond)">Scanne avec ton téléphone</h1>
<div class="abs" data-z="qr" style="left:28px;top:76px;width:188px;height:188px"></div>
<p class="abs" style="left:244px;top:84px;font-size:18px">Ou tape cette adresse :</p><p class="abs" data-t="adresse" style="left:244px;top:110px;width:290px;font-size:20px;line-height:1.3;font-weight:800;color:var(--profond);white-space:nowrap">wiimagine.local</p>
<p class="abs" style="left:244px;top:164px;font-size:18px">Code</p><p class="abs" data-t="code" style="left:244px;top:186px;width:290px;font-size:40px;line-height:1.2;font-weight:800;color:var(--profond)">7K3P</p></div>
<span class="abs b f" data-w="fermer" data-s="vise" style="left:363px;top:340px">Fermer</span>`);

const chips4 = (y) => [0, 1, 2, 3].map((i) => `<div class="abs puce" style="left:${26 + (i % 2) * 245}px;top:${y + (i >> 1) * 54}px;width:233px"><span class="abs" data-z="icone${i}" style="left:9px;top:2px;width:34px;height:34px"></span><span class="abs" data-t="puce${i}" style="left:50px;top:8px;width:172px;font-weight:700;white-space:nowrap">Course</span></div>`).join('');
const cadrePissenlit = (nom, css) => `<div class="abs" style="left:530px;top:84px;width:218px;height:272px;border:4px solid #fff;border-radius:28px/25px;overflow:hidden;background:url(art/fond-jour.webp) 6% 34%/auto 215%;box-shadow:0 0 0 2px #A9C8D6,0 6px 14px rgba(6,60,110,.28)">${pose(nom, css)}${pose('herbe-jour', 'left:-120px;bottom:-34px;width:520px;height:70px')}</div>`;
const consigne = (y) => `<p class="abs" style="left:26px;top:${y}px;width:480px;font-size:18px;line-height:1.45">Hermès, l’assistant de ton PC, s’en occupe. Laisse le PC allumé plusieurs minutes. Tu peux éteindre la Wii.</p>`;
const souffler = bouton('souffler', 'Souffler', { cls: 'vert grand', avant: trait('souffle', 28, 2.8), css: 'width:218px;padding:0' });

const recap = () => ecran('jour', panneau('Souffle pour créer ton jeu', '', `
<div class="abs f tuile" data-w="modifier" data-s="vise" style="left:26px;top:84px;width:478px;height:82px"><span class="abs" data-t="texte" data-v="middle" style="left:18px;width:400px;top:4px;height:68px;font-size:18px;line-height:1.4;font-weight:700"></span><span class="abs" style="right:16px;top:25px;color:var(--ciel)">${plein('crayon', 26)}</span></div>
${chips4(184)}${consigne(295)}${cadrePissenlit('pissenlit', 'left:6px;top:14px;height:286px')}`, `${retour()}${souffler}`));

const recapjeu = () => ecran('jour', panneau('Souffle pour changer ce jeu', '', `
<div class="abs tuile" style="left:26px;top:84px;width:478px;height:88px"><span class="abs" data-z="disque" style="left:14px;top:5px;width:70px;height:70px"></span><span class="abs" data-t="nom" style="left:102px;top:17px;width:360px;font-size:20px;font-weight:800;white-space:nowrap">Mon jeu</span><span class="abs" style="left:102px;top:43px;font-size:16px;color:var(--second)">L’original ne bouge pas de ton PC</span></div>
${chips4(188)}${consigne(299)}${cadrePissenlit('pissenlit', 'left:6px;top:14px;height:286px')}`, `${retour()}${souffler}`));

const etapes = ['Idée comprise', 'Code écrit', 'Jeu assemblé', 'Essai sur le PC', 'Envoi à la Wii'];
const creation = () => ecran('nuit', `
${pose('pissenlit-nuit', 'left:-26px;top:36px;height:470px')}${herbe('nuit', -58)}
<h1 class="abs" data-t="titre" style="left:304px;top:32px;width:500px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:#fff;white-space:nowrap">Loutre Turbo pousse...</h1>
<div class="abs" style="left:342px;top:110px;width:424px;height:4px;border-radius:2px;background:rgba(160,195,220,.45)"></div>
${etapes.map((e, i) => `<span class="abs" data-z="etape${i}" style="left:${322 + i * 106}px;top:92px;width:40px;height:40px"></span><span class="abs" data-t="etape_nom${i}" data-a="center" style="left:${292 + i * 106}px;top:141px;width:100px;height:44px;font-size:16px;line-height:1.2;font-weight:700;color:#fff">${e}</span>`).join('')}
<div class="abs" style="left:304px;top:206px;width:288px;height:167px;border:6px solid #fff;border-radius:18px/16px;background:#0B3B66;box-shadow:0 8px 20px rgba(0,20,50,.4)"></div><span class="abs" data-z="apercu" style="left:310px;top:212px;width:276px;height:155px"></span>
<div class="abs" style="left:608px;top:206px;width:200px;height:167px;border-radius:18px/16px;border:2px solid rgba(255,255,255,.26);background:linear-gradient(rgba(12,52,94,.86),rgba(6,30,62,.86))"><p data-t="dit" data-v="middle" style="margin:0 12px 0 14px!important;height:163px;font-size:16px;line-height:1.4;font-weight:700;color:#fff">Hermès joue à ton jeu et corrige les bugs. Tu peux éteindre la Wii, pas le PC.</p></div>
<span class="abs b f" data-w="retour" data-s="vise" style="left:304px;bottom:27px">${flecheG}<span>Retour à l’accueil</span></span>`);

const pret = () => ecran('aube', `${herbe('aube', -30)}
<span class="abs" data-z="jaquette" style="left:96px;top:56px;width:238px;height:333px"></span>
<h1 class="abs" style="left:402px;top:84px;font-size:40px;line-height:1.25;font-weight:800;letter-spacing:-.015em;color:var(--profond);-webkit-text-stroke:12px #fff;paint-order:stroke fill;white-space:nowrap">${fin('Ton jeu est prêt !')}</h1>
<p class="abs" data-t="dit" style="left:402px;top:146px;width:420px;font-size:24px;line-height:1.35;font-weight:700;white-space:nowrap">Loutre Turbo est sur ta Wii.</p>
<span class="abs" data-z="puces" style="left:402px;top:192px;width:420px;height:42px"></span>
<span class="abs b f vert" data-w="jouer" data-s="vise" style="left:402px;top:270px;width:194px;height:70px;border-radius:35px;font-size:28px;padding:0">${plein('jouer', 30)}<span>Jouer</span></span>
<span class="abs b f" data-w="plustard" data-s="vise" style="left:620px;top:279px;width:146px;padding:0">Plus tard</span>`);

const flechesRondes = (y) => ['gauche', 'droite'].map((c) => `<span class="abs f rond" data-w="${c}" data-s="vise" style="${c === 'gauche' ? 'left' : 'right'}:48px;top:${y}px;width:48px;height:48px;box-shadow:0 2px 6px rgba(6,60,110,.38)">${trait(c, 26, 3.4, c === 'gauche' ? '1 0 24 24' : '-1 0 24 24')}</span>`).join('');

const choix = () => ecran('jour', panneau('De quel jeu on part ?', texteDroite('nombre', '8 jeux trouvés sur ton PC'), `
<div style="display:grid;grid-template-columns:repeat(4,1fr);gap:14px;margin:0 42px">${[0, 1, 2, 3].map((i) => `
<div class="f tuile" data-w="t${i}" data-s="vise" style="position:relative;height:240px"><span class="abs" data-z="disque${i}" style="left:18px;top:9px;width:106px;height:106px"></span><span class="abs" data-t="nom${i}" data-a="center" data-v="middle" style="left:3px;right:3px;top:118px;height:76px;font-size:18px;line-height:1.2;font-weight:800;letter-spacing:-.02em">Un jeu</span><span class="abs" data-t="avis${i}" data-a="center" style="left:0;right:0;top:199px;font-size:16px;font-weight:700;color:var(--second)">Pas garanti</span></div>`).join('')}</div>
<p style="margin:12px 0 0;font-size:16px;text-align:center;color:var(--second)">Tes jeux restent sur ton PC. Seuls les changements arrivent sur la Wii.</p>`, retour()) + flechesRondes(204));

const reglette = (ic, nom, z, a, b) => `<div class="tuile" style="border-radius:20px;height:98px;padding:5px 18px 6px 11px;position:relative">${icone(ic, 42, 50, 'position:absolute;left:11px;top:25px')}<span class="abs" style="left:66px;top:6px;font-weight:800">${nom}</span><span class="abs" style="left:66px;right:18px;top:29px;height:60px">${rail(z)}<span class="abs" style="left:0;top:35px;font-size:16px;color:var(--second)">${a}</span><span class="abs" style="right:0;top:35px;font-size:16px;color:var(--second)">${b}</span></span></div>`;
const bascule = (w, ic, nom) => `<div class="f tuile" data-w="${w}" data-s="vise" style="position:relative;border-radius:20px;height:60px">${icone(ic, 42, 50, 'position:absolute;left:11px;top:6px')}<span class="abs" style="left:66px;top:6px;font-weight:800">${nom}</span><span class="abs" data-t="${w}_dit" style="left:66px;top:28px;width:190px;font-size:16px;line-height:1.2;color:var(--second)">On les garde</span><span class="abs" data-z="${w}_va" style="right:14px;top:11px;width:62px;height:32px"></span></div>`;
const changer = () => ecran('jour', panneau('Que veux-tu changer ?', `<span data-z="disque" style="position:absolute;right:26px;top:12px;width:42px;height:42px"></span><span class="droite" data-t="nom" data-a="right" style="margin-right:52px;color:var(--ardoise)">Mon jeu</span>`, `
<div style="display:grid;grid-template-columns:1fr 1fr;gap:12px 20px"><div style="display:flex;flex-direction:column;justify-content:space-between">${reglette('vitesse', 'Vitesse', 'vitesse', 'Escargot', 'Fusée')}${reglette('gravite', 'Gravité', 'gravite', 'Lune', 'Jupiter')}</div>
<div style="display:flex;flex-direction:column;gap:14px">${bascule('circuits', 'circuits', 'Circuits')}${bascule('couleurs', 'couleurs', 'Couleurs et textures')}${bascule('musiques', 'musiques', 'Musiques')}</div></div>
<div class="f tuile" data-w="mots" data-s="vise" style="border-radius:20px;margin-top:14px;height:50px;padding:0 18px 0 19px;display:flex;align-items:center;gap:21px;font-weight:700;color:var(--profond)"><span style="color:var(--ciel)">${plein('crayon', 26)}</span><span data-t="mots" style="flex:1;white-space:nowrap">Ajoute une idée avec tes mots</span></div>`,
  `${retour()}${bouton('suite', 'Continuer', { cls: 'vert', apres: flecheD })}`));

const mesjeux = () => ecran('jour', panneau('Mes jeux', texteDroite('nombre', '5 jeux'), `
<div data-z="scene" style="height:258px;margin:-10px -26px 0;background:linear-gradient(rgba(200,233,246,0),rgba(170,222,243,.5) 72%,rgba(222,241,249,.75) 84%,rgba(255,255,255,0))"></div>
<span class="abs" data-t="nom" data-a="center" style="left:26px;right:26px;top:333px;height:30px;font-size:24px;font-weight:800;color:var(--profond);white-space:nowrap">Loutre Turbo</span><span class="abs" data-t="info" data-a="center" style="left:26px;right:26px;top:338px;font-size:18px;white-space:nowrap">Course, 2 joueurs, version 3</span>
<p class="abs" data-t="vide" data-a="center" data-v="middle" style="left:120px;right:120px;top:120px;height:120px;font-size:24px;line-height:1.4;font-weight:700"></p>`,
  `${retour('Accueil')}${bouton('ouvrir', 'Ouvrir', { cls: 'vert', apres: flecheD, etats: 'vise,eteint' })}`) + flechesRondes(196));

const fiche = () => ecran('jour', panneau('<h1 data-t="nom" style="width:470px">Loutre Turbo</h1>', texteDroite('date', 'Fait le 23 décembre'), `
<span class="abs" data-z="jaquette" style="left:29px;top:84px;width:186px;height:260px"></span>
<p class="abs" data-t="idee" style="left:252px;top:82px;width:496px;height:76px;font-size:18px;line-height:1.4">Une loutre en kart.</p>
<span class="abs" data-z="puces" style="left:252px;top:162px;width:496px;height:42px"></span>
<h2 class="abs" style="left:252px;top:231px;font-size:20px;line-height:1.3;font-weight:800;color:var(--profond)">Choisis ta version</h2>
${[0, 1, 2].map((i) => `<div class="abs f tuile" data-w="v${i}" data-s="vise,choisi,choisi+vise" style="left:${252 + i * 169}px;top:266px;width:157px;height:72px;border-radius:20px"><span class="abs" data-t="v${i}_n" data-a="center" style="left:8px;top:14px;width:30px;font-size:28px;line-height:1.25;font-weight:800">1</span><span class="abs" data-t="v${i}_dit" data-v="middle" style="left:44px;top:6px;width:104px;height:54px;font-size:16px;line-height:1.2;font-weight:700">Première version</span>${badge('right:-9px;top:-11px;width:28px;height:28px')}</div>`).join('')}`,
  `${retour()}<span style="display:flex;gap:18px;align-items:center">${bouton('ameliorer', 'Améliorer ce jeu', { avant: plein('crayon', 24), etats: 'vise,eteint' })}${bouton('jouer', 'Jouer', { cls: 'vert grand', avant: plein('jouer', 26), css: 'width:170px;padding:0', etats: 'vise,eteint' })}</span>`));

const panne = () => ecran('jour', `${herbe()}<div class="panneau"><div class="tete"><h1 data-t="titre" style="width:700px">Oups, Loutre Turbo s’est arrêté</h1></div><div class="trait"></div>
<p class="abs" style="left:288px;top:113px;font-size:24px;line-height:1.35;font-weight:700">Ta Wii va bien.<br>Ton jeu est toujours là.</p>
<p class="abs" style="left:288px;top:197px;width:450px;font-size:18px;line-height:1.45">Hermès peut lire ce qui s’est passé juste avant et préparer une version réparée.</p>
<span class="abs" data-z="moment" style="left:288px;top:270px;width:450px;height:58px"></span></div>
<div class="abs" style="left:66px;top:108px;width:232px;height:272px;border:4px solid #fff;border-radius:28px/25px;overflow:hidden;background:url(art/fond-jour.webp) 6% 34%/auto 215%;box-shadow:0 0 0 2px #A9C8D6,0 6px 14px rgba(6,60,110,.28)">${pose('pissenlit-fane', 'left:-34px;top:0;height:284px')}${pose('herbe-jour', 'left:-120px;bottom:-34px;width:520px;height:70px')}</div>
<div class="bas">${bouton('plustard', 'Plus tard')}<span style="display:flex;gap:18px;align-items:center"><span class="b f" data-w="revenir" data-s="vise" style="width:270px;padding:0"><span data-t="revenir" data-a="center" style="width:260px">Revenir à la version 2</span></span>${bouton('reparer', 'Faire réparer', { cls: 'vert grand', avant: plein('cle', 28), css: 'padding:0 26px' })}</span></div>`);

const appairage = () => ecran('jour', panneau('Relie ta Wii à ton PC', '', `
<div style="display:grid;grid-template-columns:300px 1fr;gap:24px;align-items:center"><div style="display:flex;flex-direction:column;gap:24px">${['Ouvre Wiimagine sur le PC', 'Tape ce code sur le PC', 'C’est relié quand<br>la graine arrive'].map((t, i) => `<div style="display:flex;align-items:center;gap:14px;font-size:18px;line-height:1.3;font-weight:700"><span style="flex:none;width:36px;height:36px;border-radius:50%;background:#DDF3FC;color:var(--profond);display:grid;place-items:center;font-size:20px;font-weight:800;line-height:1">${i + 1}</span><span>${t}</span></div>`).join('')}</div>
<div class="tuile" style="height:274px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:20px"><div style="display:flex;gap:12px">${[2, 8, 1, 4].map((n, i) => `<span style="width:74px;height:98px;border-radius:14px;border:2px solid #9DB6C2;background:#fff;box-shadow:inset 0 4px 0 #DCE8EE;display:grid;place-items:center"><span data-t="c${i}" data-a="center" style="width:70px;font-size:62px;line-height:1;font-weight:800;color:var(--profond)">${n}</span></span>`).join('')}</div>
<div style="display:flex;align-items:center;gap:14px">${icone('wii', 48, 58)}<span data-z="chemin" style="position:relative;width:150px;height:40px"><span class="abs" style="left:4px;right:4px;top:19px;border-top:4px dotted #9CC9DD"></span></span>${icone('pc', 48, 58)}</div><span data-t="etat" data-a="center" style="width:360px;font-size:18px;line-height:1.2;font-weight:700;color:var(--second)">En attente du PC...</span></div></div>`, retour()));

const ligne = (ic, nom, t, dit, droite, dernier) => `<div style="display:flex;align-items:center;gap:14px;height:54px;${dernier ? '' : 'border-bottom:2px solid #D3E2E9'}">${icone(ic, 40, 48)}<span style="width:236px;font-weight:800">${nom}</span><span ${t ? `data-t="${t}"` : ''} style="flex:1;font-size:16px;color:var(--second);white-space:nowrap">${dit}</span>${droite}</div>`;
const petit = (w, t) => `<span class="b f petit" data-w="${w}" data-s="vise">${t}</span>`;
const reglages = () => ecran('jour', panneau('Réglages', '', `<div style="margin-top:-8px">
${ligne('pc', 'Mon PC', 'pc', 'Relié', petit('changer', 'Changer'))}
${ligne('taille', 'Taille de l’image', '', 'Pour que rien ne dépasse de la télé', petit('regler', 'Régler'))}
${ligne('clavier', 'Clavier USB', 'clavier', 'Aucun clavier branché', '')}
${ligne('copie', 'Copie de secours', 'copie', 'Faite le 20 décembre', petit('refaire', 'Refaire'))}
${ligne('vibration', 'Vibration', '', 'La Wiimote vibre quand tu vises', '<span data-z="vibration" style="width:62px;height:32px"></span>', true)}</div>`, retour()));

// The picture size: four corners to push against the edges of the TV.
const taille = () => ecran('jour', `${herbe()}
${[['left:0;top:0', '0 0 40px 0'], ['right:0;top:0', '0 0 0 40px'], ['left:0;bottom:0', '0 40px 0 0'], ['right:0;bottom:0', '40px 0 0 0']].map(([p, r]) => `<span class="abs" style="${p};width:64px;height:64px;background:var(--pollen);border-radius:${r};box-shadow:0 0 0 4px #fff"></span>`).join('')}
<div class="abs" style="left:147px;top:86px;width:560px;height:290px;${modale}"><h1 class="abs" style="left:28px;top:20px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:var(--profond)">Taille de l’image</h1><p class="abs" style="left:28px;top:66px;width:500px;font-size:18px;line-height:1.45">Agrandis jusqu’à ce que les quatre coins jaunes touchent les bords de la télé.</p><span class="abs" data-t="valeur" data-a="center" style="left:200px;top:144px;width:152px;font-size:40px;line-height:1.2;font-weight:800;color:var(--profond)">100</span></div>
${[['moins', 252], ['plus', 540]].map(([c, x]) => `<span class="abs f rond" data-w="${c}" data-s="vise" style="left:${x}px;top:230px;width:56px;height:56px;box-shadow:0 2px 6px rgba(6,60,110,.38)">${trait(c, 30, 3.6)}</span>`).join('')}
<span class="abs b f vert" data-w="ok" data-s="vise" style="left:352px;top:304px;width:150px;padding:0">C’est bon</span>`);

const boite = () => voile(`<div class="abs" data-w="cadre" style="left:147px;top:112px;width:560px;height:246px;${modale}"><h1 class="abs" data-t="titre" style="left:28px;top:20px;width:500px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:var(--profond);white-space:nowrap">Titre</h1><p class="abs" data-t="dit" style="left:28px;top:66px;width:496px;height:84px;font-size:18px;line-height:1.45">Texte</p></div>
<span class="abs b f" data-w="non" data-s="vise" style="left:178px;top:284px;width:240px;padding:0"><span data-t="non" data-a="center" style="width:230px">Non</span></span>
<span class="abs b f vert" data-w="oui" data-s="vise" style="left:436px;top:284px;width:240px;padding:0"><span data-t="oui" data-a="center" style="width:230px">Oui</span></span>`);

// ---------------------------------------------------------------- pièces communes

const piece = (w, x, y, h, corps, css = '', etats = '') => `<span class="abs" data-w="${w}" data-s="${etats}" style="left:${x}px;top:${y}px;${css}">${corps}</span>`;
const etapeRonde = (w, x, y, cls, t, corps, css = '') => `<span class="abs rond ${cls}" data-w="${w}" style="left:${x}px;top:${y}px;width:${t}px;height:${t}px;${css}">${corps}</span>`;
const commun = () => {
  const sortie = [];
  for (let i = 0; i < 4; i++) sortie.push(piece('goutte' + (i + 1), 10 + i * 70, 10, 52, art('goutte-' + (i + 1), 'width:52px;height:52px;display:block')));
  ['blanche', 'blanche-pliee', 'blanche-ronde', 'bleue', 'bleue-pliee', 'bleue-ronde'].forEach((g, i) => sortie.push(piece('graine' + i, 300 + i * 70, 10, 84, art('graine-' + g, 'height:84px;display:block'))));
  const ics = [...genres, ...ambiances].map(([id]) => id).concat('joueurs', 'difficulte', 'vitesse', 'gravite', 'circuits', 'couleurs', 'musiques', 'reveil');
  ics.forEach((id, i) => sortie.push(piece('i_' + id, 10 + (i % 14) * 60, 110 + Math.floor(i / 14) * 60, 48, art('icone-' + id, 'width:48px;height:48px;display:block'))));
  sortie.push(piece('i_crayon', 730, 170, 48, `<span style="display:grid;place-items:center;width:48px;height:48px;color:var(--ciel)">${plein('crayon', 32)}</span>`));
  ['damier', 'paysage', 'explosion', 'inconnu'].forEach((d, i) => sortie.push(piece('disque' + i, 10 + i * 120, 240, 106, art('disque-' + d, 'width:106px;height:106px;display:block'))));
  sortie.push(`<span class="abs puce" data-w="puce" style="left:500px;top:240px;width:200px"></span>`);
  sortie.push(`<span class="abs" data-w="moment" style="left:500px;top:290px;width:300px;height:58px;border-radius:29px;background:#fff;border:2px solid #C3D3DB"></span>`);
  [['lettre', 49, ''], ['large', 76, 'gris'], ['espace', 131, 'gris']].forEach(([n, w, c], i) => sortie.push(`<span class="abs touche ${c}" data-w="touche_${n}" data-s="vise" style="left:${10 + i * 160}px;top:360px;width:${w}px"></span>`));
  sortie.push(`<span class="abs touche gris" data-w="touche_choisie" data-s="vise" style="left:560px;top:360px;width:76px;background:linear-gradient(#E3F7FF,#A5E2FB);border-color:#7CC4E4"></span>`);
  sortie.push(etapeRonde('etape_faite', 10, 420, 'vert', 40, trait('coche', 22, 3.4)), etapeRonde('etape_encours', 60, 416, '', 48, ''), etapeRonde('etape_avenir', 116, 420, '', 40, '', '--r1:#fff;--r2:#C5D3DC;--r3:#8FA6B4;'));
  sortie.push('<span class="abs" data-w="trait_vert" style="left:20px;top:476px;width:60px;height:4px;background:#6CC324"></span><span class="abs" data-w="point_passe" style="left:166px;top:450px;width:14px;height:14px;border-radius:7px;background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8"></span>');
  sortie.push(`<span class="abs" data-w="point_fait" style="left:166px;top:430px;width:14px;height:14px;border-radius:7px;background:linear-gradient(#B5E54E,#6CC324);box-shadow:inset 0 -2px 0 #4C9A1B"></span><span class="abs" data-w="point_encours" style="left:190px;top:430px;width:32px;height:14px;border-radius:7px;background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8"></span><span class="abs" data-w="point_avenir" style="left:240px;top:430px;width:14px;height:14px;border-radius:7px;background:#C6D6DE;box-shadow:inset 0 2px 0 #A9BFCA"></span>`);
  sortie.push(`<span class="abs" data-w="rail_vide" style="left:280px;top:430px;width:300px;height:14px;border-radius:7px;border:2px solid #9DB6C2;background:linear-gradient(#fff,#E3ECF0)"></span><span class="abs" data-w="rail_plein" style="left:280px;top:450px;width:300px;height:14px;border-radius:7px;border:2px solid #9DB6C2;background:linear-gradient(#6FD8FB,#1598DC)"></span><span class="abs" data-w="cran" style="left:600px;top:432px;width:9px;height:9px;border-radius:50%;background:#fff;border:1.5px solid rgba(10,95,150,.45)"></span>`);
  sortie.push(`<span class="abs rond" data-w="bille" data-s="vise" style="left:640px;top:415px;width:34px;height:34px"></span>`);
  sortie.push(...[['bascule_non', 700, '#9DB6C2;background:linear-gradient(#CBD9E0,#EEF4F7)', 1], ['bascule_oui', 780, '#4C9A1B;background:linear-gradient(#8ED43C,#C9F05C)', 31]].map(([w, x, c, l]) => `<span class="abs bascule" data-w="${w}" data-s="vise" style="left:${x}px;top:416px;width:62px;height:32px;border-radius:16px;border:2px solid ${c}"><i class="abs" style="top:1px;left:${l}px;width:26px;height:26px;border-radius:50%;background:linear-gradient(#fff,#D5E2E9);box-shadow:0 1px 3px rgba(6,50,90,.5)"></i></span>`));
  // The box art: a rounded white frame to lay over the picture, with and without the focus ring.
  sortie.push(`<span class="abs f jaquette" data-w="cadre_jaquette" data-s="vise" style="left:10px;top:480px;width:156px;height:218px;border:5px solid #fff;border-radius:12px;--tr:transparent;box-shadow:0 0 0 1px rgba(10,60,100,.25),0 6px 12px rgba(6,50,90,.35)"></span>`);
  sortie.push(`<span class="abs" data-w="ombre" style="left:200px;top:480px;width:156px;height:218px;border-radius:12px;background:rgba(6,50,90,.28);filter:blur(6px)"></span>`);
  sortie.push(`<span class="abs" data-w="blanc" style="left:400px;top:480px;width:32px;height:32px;background:#fff"></span>`);
  sortie.push(`<span class="abs" data-w="maison" style="left:450px;top:480px;height:48px;padding:0 22px 0 6px;border-radius:24px;border:2px solid rgba(255,255,255,.34);background:linear-gradient(rgba(16,74,124,.92),rgba(7,38,74,.92));display:flex;align-items:center;gap:11px;font-weight:700;color:#fff;white-space:nowrap"><span class="rond" style="width:36px;height:36px">${plein('maison', 20)}</span><span>HOME : revenir à Wiimagine</span></span>`);
  return `<div class="e" style="height:760px">${sortie.join('')}</div>`;
};

export const ECRANS = { titre, accueil, genre, ambiance, idee, qr, recap, creation, pret, choix, changer, recapjeu, mesjeux, fiche, panne, appairage, reglages, taille, boite, commun };

// Sizes and weights of the letters the Wii needs.
export const LETTRES = [[16, 500], [16, 700], [18, 500], [18, 700], [18, 800], [20, 700], [20, 800], [24, 700], [24, 800], [28, 800], [40, 800], [62, 800]];
