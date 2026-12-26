// The Wii screens, as HTML. `tools/bake.mjs` photographs them for the Wii.
//
//   data-w="name"            an element the pointer can touch: it leaves the background and becomes a sprite
//   data-s="focus,on"        the states to photograph on top of the resting one ("a+b" = both classes)
//   data-t="name"            text written by the Wii: only its box, size, weight and colour are kept
//   data-a="right|center"    alignment of that text       data-v="middle"  vertical centring
//   data-z="name"            a bare rectangle the Wii needs to know

const LINES = {
  left: '<path d="M14.5 5.5L8 12l6.5 6.5"/>', right: '<path d="M9.5 5.5L16 12l-6.5 6.5"/>',
  check: '<path d="M5 12.8l4.6 4.6L19 7.5" stroke-width="3.2"/>',
  blow: '<path d="M3 9h10.5a2.8 2.8 0 1 0-2.8-2.8M3 13h15a3 3 0 1 1-3 3M3 17h7"/>',
  plus: '<path d="M12 5v14M5 12h14"/>', minus: '<path d="M5 12h14"/>',
};
const SOLIDS = {
  play: '<path d="M7 4.6v14.8c0 1 1.100 1.600 2 1.100l11.600-7.400c.8-.5.8-1.700 0-2.200L9 3.500c-.9-.5-2 .1-2 1.100z"/>',
  pencil: '<path d="M4 20l1.200-5L15.800 4.400a2 2 0 0 1 2.800 0l1 1a2 2 0 0 1 0 2.800L9 18.800z"/>',
  wrench: '<path d="M21.500 6.300a6 6 0 0 1-7.900 7.200L7.200 20a2.300 2.300 0 0 1-3.300-3.300l6.500-6.400a6 6 0 0 1 7.200-7.900l-3.500 3.500.6 3.300 3.300.6z"/>',
  home: '<path d="M12.900 2.900l8.700 7.700c.9.800.4 2-.8 2H19.400v7.200c0 .8-.6 1.400-1.400 1.400h-3.700v-5.700H9.700v5.700H6c-.8 0-1.400-.6-1.400-1.400v-7.200H3.200c-1.200 0-1.700-1.200-.8-2l8.700-7.700c.5-.5 1.300-.5 1.800 0z"/>',
};
const line = (n, t = 24, e = 3.4, vb = '0 0 24 24', w = t) =>
  `<svg width="${w}" height="${t}" viewBox="${vb}" fill="none" stroke="currentColor" stroke-width="${e}" stroke-linecap="round" stroke-linejoin="round" style="flex:none;display:block">${LINES[n]}</svg>`;
const solid = (n, t = 24) => `<svg width="${t}" height="${t}" viewBox="0 0 24 24" fill="currentColor" style="flex:none;display:block">${SOLIDS[n]}</svg>`;
const arrowL = line('left', 24, 3.4, '6.3 0 9.9 24', 9.9), arrowR = line('right', 24, 3.4, '7.8 0 9.9 24', 9.9);

const art = (n, css = '') => `<img src="art/${n}.webp" alt="" style="${css}">`;
const pose = (n, css) => art(n, 'position:absolute;' + css);
const icon = (n, box, size, css = '') => `<span class="ic" style="width:${box}px;height:${box}px;${css}">${art('icon-' + n, `width:${size}px;height:${size}px`)}</span>`;
const grass = (n = 'day', bottom = -44) => pose('grass-' + n, `left:0;bottom:${bottom}px;width:854px;height:115px`);
const button = (w, text, { cls = '', css = '', before = '', after = '', states = 'focus' } = {}) =>
  `<span class="b f ${cls}" data-w="${w}" data-s="${states}" style="${css}">${before}<span>${text}</span>${after}</span>`;
const back = (text = 'Back') => button('back', text, { before: arrowL });
const screen = (background, body) => `<div class="e ${background}">${body}</div>`;
const panel = (title, right, body, foot) => `${grass()}
<div class="panel"><div class="head">${title.startsWith('<') ? title : `<h1>${title}</h1>`}${right}</div><div class="line"></div>${body}</div>
<div class="foot">${foot}</div>`;
const sideText = (t, sample) => `<span class="right" data-t="${t}" data-a="right">${sample}</span>`;

// ---------------------------------------------------------------- the screens

const title = () => screen('title', `
${pose('dandelion', 'left:-14px;top:42px;height:470px')}
${pose('grass-day', 'left:0;bottom:-58px;width:854px;height:115px')}
<img class="abs" src="art/logo.svg" alt="" style="left:305px;top:98px;width:514px">
<p class="abs" style="left:312px;top:288px;width:500px;text-align:center;font-size:24px;font-weight:700;letter-spacing:-.015em;color:var(--night)">Blow an idea, play your game.</p>
<span class="abs f" data-w="a" data-s="focus" style="left:402px;top:344px;width:320px;height:58px;border-radius:29px;border:3px solid #7CC4E4;--tr:#6FA9C4;background:linear-gradient(#fff,#fff 48%,#E6F1F6);display:flex;align-items:center;justify-content:center;gap:12px;font-size:20px;font-weight:800;color:var(--deep)"><span>Press</span><span class="round" style="width:36px;height:36px"><b style="font-size:19px;line-height:1">A</b></span></span>
<p class="abs" style="left:402px;bottom:14px;width:320px;text-align:center;font-size:16px;font-weight:700;color:#fff;text-shadow:0 1px 2px rgba(15,61,6,.95),0 0 6px rgba(15,61,6,.7)">Not affiliated with Nintendo</p>`);

const menuCard = (w, x, image, css, gradient, edge, colour, name, say) => `
<div class="abs f" data-w="${w}" data-s="focus" style="left:${x}px;top:92px;width:373px;height:222px;border:5px solid #fff;border-radius:42px/36px;overflow:hidden;background:radial-gradient(circle at 50% 20%,#fff,rgba(255,255,255,0) 60%),linear-gradient(${gradient})">
${pose(image, css)}${w === 'blank' ? pose('seed-blue', 'left:276px;top:2px;height:84px;rotate:24deg') : ''}
<span class="abs" style="left:0;right:0;bottom:0;height:64px;padding:0 20px;background:linear-gradient(rgba(255,255,255,.96),rgba(243,249,250,.96));border-top:2px solid ${edge};display:flex;flex-direction:column;justify-content:center"><span style="font-size:24px;line-height:1.15;font-weight:800;color:${colour}">${name}</span><span style="font-size:16px;line-height:1.25">${say}</span></span></div>`;
const smallCard = 'border:4px solid #fff;border-radius:32px/28px;background:repeating-linear-gradient(180deg,rgba(176,208,222,.17) 0 2px,transparent 2px 4px),linear-gradient(#fff,#E8F3F8)';

const menu = () => screen('day', `
${pose('grass-day', 'left:0;bottom:-66px;width:854px;height:115px')}
<img class="abs" src="art/logo.svg" alt="" style="left:42px;top:10px;width:183px">
<div class="abs" style="right:48px;top:28px;height:44px;width:262px;padding:0 18px 0 8px;border-radius:22px;background:rgba(255,255,255,.92);box-shadow:0 3px 8px rgba(8,70,120,.25);display:flex;align-items:center;gap:10px;font-size:18px;font-weight:700">${icon('pc', 32, 38)}<span data-t="link" style="flex:1;white-space:nowrap">PC linked</span><span style="width:2px;height:22px;background:#C3D3DB"></span><span data-t="clock" data-a="center" style="font-size:24px;font-weight:800;color:var(--deep);width:72px">14:32</span></div>
${menuCard('blank', 44, 'menu-blank', 'left:44px;top:-6px;height:172px', '#59C2F0,#CDF1FC 62%,#fff', '#BFE4F3', 'var(--deep)', 'Blank page', 'A brand new game, from your idea')}
${menuCard('disc', 437, 'menu-disc', 'left:50px;top:-8px;height:172px', '#9BD84A,#E3F7BE 62%,#fff', '#CDE8A6', '#2B7A10', 'Start from a game', 'Change a Wii game from your PC')}
<div class="abs f" data-w="library" data-s="focus" style="left:44px;top:334px;width:452px;height:106px;${smallCard}">
<span class="abs" style="left:17px;top:21px;font-size:24px;line-height:1.25;font-weight:800;color:var(--deep)">My games</span><span class="abs" data-t="count" style="left:17px;top:52px;width:112px;font-size:16px">4 games</span>
${[0, 1, 2, 3].map((i) => `<span class="abs" data-z="thumb${i}" style="left:${148 + i * 64}px;top:11px;width:54px;height:76px"></span>`).join('')}
<span class="abs" style="right:14px;top:36px;color:var(--sky)">${line('right', 26, 3)}</span></div>
<div class="abs f" data-w="now" data-s="focus" style="left:516px;top:334px;width:172px;height:106px;${smallCard}">
<span class="abs" data-t="now_name" data-a="center" style="left:6px;right:6px;top:16px;height:22px;font-size:18px;line-height:1.2;font-weight:800;color:var(--deep);white-space:nowrap">Turbo Otter</span><span class="abs" data-t="now_say" data-a="center" style="left:4px;right:4px;top:40px;font-size:16px;line-height:1.2;white-space:nowrap">Growing, 4/5</span><span class="abs" data-z="now_points" style="left:29px;top:69px;width:106px;height:14px"></span></div>
<div class="abs f" data-w="options" data-s="focus" style="left:708px;top:334px;width:102px;height:106px;${smallCard};display:flex;flex-direction:column;align-items:center;justify-content:center;gap:5px;font-size:16px;font-weight:700">${icon('options', 50, 60)}<span>Settings</span></div>`);

const points = (n, total = 3) => `<span style="display:flex;gap:6px">${Array.from({ length: total }, (_, i) => `<i style="width:${i + 1 === n ? 32 : 14}px;height:14px;border-radius:7px;${i + 1 === n ? 'background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8' : i + 1 < n ? 'background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8' : 'background:#C6D6DE;box-shadow:inset 0 2px 0 #A9BFCA'}"></i>`).join('')}</span>`;
const badge = (css) => `<span class="abs round green only-on" style="width:32px;height:32px;${css}">${line('check', 18, 3.4)}</span>`;

const genres = [['platformer', 'Platformer'], ['racing', 'Racing'], ['shooter', 'Shooter'], ['puzzle', 'Puzzle'], ['adventure', 'Adventure'], ['surprise', 'Surprise me']];
const genre = () => screen('day', panel('What kind of game?', points(1), `
<div style="display:grid;grid-template-columns:repeat(3,1fr);gap:14px 16px">${genres.map(([id, name]) => `
<div class="f tile" data-w="${id}" data-s="focus,on,on+focus" style="position:relative;height:129px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;font-size:20px;font-weight:800">${icon(id, 80, 88)}<span>${name}</span>${badge('right:-7px;top:-9px')}</div>`).join('')}</div>`,
  back()));

const moods = [['cute', 'Cute'], ['funny', 'Funny'], ['dark', 'Dark'], ['retro', 'Retro'], ['nature', 'Nature'], ['space', 'Space']];
const rail = (z) => `<div class="abs" data-z="${z}" style="left:0;right:0;top:0;height:34px"></div>`;
const mood = () => screen('day', panel('Set the mood', points(2), `
${moods.map(([id, name], i) => `
<div class="abs f tile" data-w="${id}" data-s="focus,on,on+focus" style="left:${26 + (i % 3) * 144}px;top:${84 + Math.floor(i / 3) * 140}px;width:128px;height:124px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;font-size:20px;font-weight:800">${icon(id, 72, 82)}<span>${name}</span>${badge('right:-7px;top:-9px')}</div>`).join('')}
<b class="abs" style="left:472px;top:82px;font-size:20px;font-weight:800;color:var(--deep)">Players</b>
${[1, 2, 3, 4].map((n, i) => `<span class="abs f tile" data-w="j${n}" data-s="focus,on,on+focus" style="left:${472 + i * 72.7}px;top:124px;width:58px;height:70px;border-radius:20px;display:grid;place-items:center;font-size:28px;font-weight:800">${n}${badge('right:-8px;top:-9px;width:28px;height:28px')}</span>`).join('')}
<b class="abs" style="left:472px;top:222px;font-size:20px;font-weight:800;color:var(--deep)">Difficulty</b>
<span class="abs" style="left:472px;top:268px;width:276px;height:60px">${rail('difficulty')}<span class="abs" style="left:0;top:35px;font-size:16px;color:var(--second)">Easy</span><span class="abs" style="right:0;top:35px;font-size:16px;color:var(--second)">Hard</span></span>`,
  `${back()}${button('next', 'Continue', { cls: 'green', after: arrowR })}`));

// One base for three screens: a new idea, an idea added to a disc game, an improvement.
const idea = () => screen('day', panel('<h1 data-t="title" style="width:470px">Describe your game</h1>', '<span class="right" data-t="right" data-a="right" style="color:var(--slate)">Turbo Otter, version 3</span>', `
<div style="display:flex;gap:23px"><div style="width:542px"><div class="field" style="height:78px;position:relative"><span class="abs" data-t="text" style="left:18px;right:18px;top:8px;height:60px;font-size:18px;line-height:1.35;font-weight:700"></span><span class="abs" data-t="count" data-a="right" style="right:15px;width:90px;bottom:10px;font-size:16px;color:var(--second)">0/240</span></div>
<div data-z="keyboard" style="margin-top:14px;height:189px"></div></div>
<div class="f tile" data-w="phone" data-s="focus" style="width:158px;height:281px;display:flex;flex-direction:column;align-items:center;justify-content:center;text-align:center;font-size:18px;line-height:1.2;font-weight:800;color:var(--deep)">${icon('phone', 80, 96)}<span style="margin-top:18px">Write with<br>your phone</span><span style="margin-top:10px;font-size:16px;font-weight:500;color:var(--second)">It’s faster</span></div></div>`,
  `${back()}${button('next', 'Continue', { cls: 'green', after: arrowR, states: 'focus,off' })}`));

const overlay = (body) => `<div class="e">${body}</div>`;
const modal = 'border:4px solid #fff;border-radius:36px/32px;background:linear-gradient(#FFF,#EBF4F8);box-shadow:0 0 0 2px #A9C8D6,0 10px 30px rgba(6,40,80,.35)';
const qr = () => overlay(`<div class="abs" data-w="frame" style="left:147px;top:58px;width:560px;height:352px;${modal}"><h1 class="abs" style="left:28px;top:20px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:var(--deep)">Scan with your phone</h1>
<div class="abs" data-z="qr" style="left:28px;top:76px;width:188px;height:188px"></div>
<p class="abs" style="left:244px;top:84px;font-size:18px">Or type this address:</p><p class="abs" data-t="address" style="left:244px;top:110px;width:290px;font-size:20px;line-height:1.3;font-weight:800;color:var(--deep);white-space:nowrap">wiimagine.local</p>
<p class="abs" style="left:244px;top:164px;font-size:18px">Code</p><p class="abs" data-t="code" style="left:244px;top:186px;width:290px;font-size:40px;line-height:1.2;font-weight:800;color:var(--deep)">7K3P</p></div>
<span class="abs b f" data-w="close" data-s="focus" style="left:363px;top:340px">Close</span>`);

const chips4 = (y) => [0, 1, 2, 3].map((i) => `<div class="abs chip" style="left:${26 + (i % 2) * 245}px;top:${y + (i >> 1) * 54}px;width:233px"><span class="abs" data-z="icon${i}" style="left:9px;top:2px;width:34px;height:34px"></span><span class="abs" data-t="chip${i}" style="left:50px;top:8px;width:172px;font-weight:700;white-space:nowrap">Racing</span></div>`).join('');
const dandelionFrame = (name, css) => `<div class="abs" style="left:530px;top:84px;width:218px;height:272px;border:4px solid #fff;border-radius:28px/25px;overflow:hidden;background:url(art/background-day.webp) 6% 34%/auto 215%;box-shadow:0 0 0 2px #A9C8D6,0 6px 14px rgba(6,60,110,.28)">${pose(name, css)}${pose('grass-day', 'left:-120px;bottom:-34px;width:520px;height:70px')}</div>`;
const hint = (y) => `<p class="abs" style="left:26px;top:${y}px;width:480px;font-size:18px;line-height:1.45">Hermes, the assistant on your PC, takes care of it in a few minutes. Keep the PC on. You can turn off the Wii.</p>`;
const blow = button('blow', 'Blow', { cls: 'green big', before: line('blow', 28, 2.8), css: 'width:218px;padding:0' });

const summary = () => screen('day', panel('Blow to make your game', '', `
<div class="abs f tile" data-w="edit" data-s="focus" style="left:26px;top:84px;width:478px;height:82px"><span class="abs" data-t="text" data-v="middle" style="left:18px;width:400px;top:4px;height:68px;font-size:18px;line-height:1.4;font-weight:700"></span><span class="abs" style="right:16px;top:25px;color:var(--sky)">${solid('pencil', 26)}</span></div>
${chips4(184)}${hint(295)}${dandelionFrame('dandelion', 'left:6px;top:14px;height:286px')}`, `${back()}${blow}`));

const discSummary = () => screen('day', panel('Blow to change this game', '', `
<div class="abs tile" style="left:26px;top:84px;width:478px;height:88px"><span class="abs" data-z="disc" style="left:14px;top:5px;width:70px;height:70px"></span><span class="abs" data-t="name" style="left:102px;top:17px;width:360px;font-size:20px;font-weight:800;white-space:nowrap">My game</span><span class="abs" style="left:102px;top:43px;font-size:16px;color:var(--second)">The original stays on your PC</span></div>
${chips4(188)}${hint(299)}${dandelionFrame('dandelion', 'left:6px;top:14px;height:286px')}`, `${back()}${blow}`));

const steps = ['Idea understood', 'Code written', 'Game built', 'Test on the PC', 'Sent to the Wii'];
const growing = () => screen('night', `
${pose('dandelion-night', 'left:-26px;top:36px;height:470px')}${grass('night', -58)}
<h1 class="abs" data-t="title" style="left:304px;top:32px;width:500px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:#fff;white-space:nowrap">Turbo Otter is growing...</h1>
<div class="abs" style="left:342px;top:110px;width:424px;height:4px;border-radius:2px;background:rgba(160,195,220,.45)"></div>
${steps.map((e, i) => `<span class="abs" data-z="step${i}" style="left:${322 + i * 106}px;top:92px;width:40px;height:40px"></span><span class="abs" data-t="step_name${i}" data-a="center" style="left:${292 + i * 106}px;top:141px;width:100px;height:44px;font-size:16px;line-height:1.2;font-weight:700;color:#fff">${e}</span>`).join('')}
<div class="abs" style="left:304px;top:206px;width:288px;height:167px;border:6px solid #fff;border-radius:18px/16px;background:#0B3B66;box-shadow:0 8px 20px rgba(0,20,50,.4)"></div><span class="abs" data-z="preview" style="left:310px;top:212px;width:276px;height:155px"></span>
<div class="abs" style="left:608px;top:206px;width:200px;height:167px;border-radius:18px/16px;border:2px solid rgba(255,255,255,.26);background:linear-gradient(rgba(12,52,94,.86),rgba(6,30,62,.86))"><p data-t="say" data-v="middle" style="margin:0 12px 0 14px!important;height:163px;font-size:16px;line-height:1.4;font-weight:700;color:#fff">Hermes plays your game and fixes the bugs. You can turn off the Wii, not the PC.</p></div>
<span class="abs b f" data-w="back" data-s="focus" style="left:304px;bottom:27px">${arrowL}<span>Back to home</span></span>`);

const ready = () => screen('dawn', `${grass('dawn', -30)}
<span class="abs" data-z="cover" style="left:96px;top:56px;width:238px;height:333px"></span>
<h1 class="abs" style="left:402px;top:84px;font-size:40px;line-height:1.25;font-weight:800;letter-spacing:-.015em;color:var(--deep);-webkit-text-stroke:12px #fff;paint-order:stroke fill;white-space:nowrap">Your game is ready!</h1>
<p class="abs" data-t="say" style="left:402px;top:146px;width:420px;font-size:24px;line-height:1.35;font-weight:700;white-space:nowrap">Turbo Otter is on your Wii.</p>
<span class="abs" data-z="chips" style="left:402px;top:192px;width:420px;height:42px"></span>
<span class="abs b f green" data-w="play" data-s="focus" style="left:402px;top:270px;width:194px;height:70px;border-radius:35px;font-size:28px;padding:0">${solid('play', 30)}<span>Play</span></span>
<span class="abs b f" data-w="later" data-s="focus" style="left:620px;top:279px;width:146px;padding:0">Later</span>`);

const roundArrows = (y) => ['left', 'right'].map((c) => `<span class="abs f round" data-w="${c}" data-s="focus" style="${c === 'left' ? 'left' : 'right'}:48px;top:${y}px;width:48px;height:48px;box-shadow:0 2px 6px rgba(6,60,110,.38)">${line(c, 26, 3.4, c === 'left' ? '1 0 24 24' : '-1 0 24 24')}</span>`).join('');

const discs = () => screen('day', panel('Pick a game to change', sideText('count', '8 games found on your PC'), `
<div style="display:grid;grid-template-columns:repeat(4,1fr);gap:14px;margin:0 42px">${[0, 1, 2, 3].map((i) => `
<div class="f tile" data-w="t${i}" data-s="focus" style="position:relative;height:240px"><span class="abs" data-z="disc${i}" style="left:18px;top:9px;width:106px;height:106px"></span><span class="abs" data-t="name${i}" data-a="center" data-v="middle" style="left:3px;right:3px;top:118px;height:76px;font-size:18px;line-height:1.2;font-weight:800;letter-spacing:-.02em">A game</span><span class="abs" data-t="verdict${i}" data-a="center" style="left:0;right:0;top:199px;font-size:16px;font-weight:700;color:var(--second)">Not guaranteed</span></div>`).join('')}</div>
<p style="margin:12px 0 0;font-size:16px;text-align:center;color:var(--second)">Your games stay on your PC. Only the changes reach the Wii.</p>`, back()) + roundArrows(204));

const sliderTile = (ic, name, z, a, b) => `<div class="tile" style="border-radius:20px;height:98px;padding:5px 18px 6px 11px;position:relative">${icon(ic, 42, 50, 'position:absolute;left:11px;top:25px')}<span class="abs" style="left:66px;top:6px;font-weight:800">${name}</span><span class="abs" style="left:66px;right:18px;top:29px;height:60px">${rail(z)}<span class="abs" style="left:0;top:35px;font-size:16px;color:var(--second)">${a}</span><span class="abs" style="right:0;top:35px;font-size:16px;color:var(--second)">${b}</span></span></div>`;
const toggle = (w, ic, name) => `<div class="f tile" data-w="${w}" data-s="focus" style="position:relative;border-radius:20px;height:60px">${icon(ic, 42, 50, 'position:absolute;left:11px;top:6px')}<span class="abs" style="left:66px;top:6px;font-weight:800">${name}</span><span class="abs" data-t="${w}_say" style="left:66px;top:28px;width:190px;font-size:16px;line-height:1.2;color:var(--second)">As they are</span><span class="abs" data-z="${w}_on" style="right:14px;top:11px;width:62px;height:32px"></span></div>`;
const changes = () => screen('day', panel('What should change?', `<span data-z="disc" style="position:absolute;right:26px;top:12px;width:42px;height:42px"></span><span class="right" data-t="name" data-a="right" style="margin-right:52px;color:var(--slate)">My game</span>`, `
<div style="display:grid;grid-template-columns:1fr 1fr;gap:12px 20px"><div style="display:flex;flex-direction:column;justify-content:space-between">${sliderTile('speed', 'Speed', 'speed', 'Snail', 'Rocket')}${sliderTile('gravity', 'Gravity', 'gravity', 'Moon', 'Jupiter')}</div>
<div style="display:flex;flex-direction:column;gap:14px">${toggle('tracks', 'tracks', 'Tracks')}${toggle('colours', 'colours', 'Colours and textures')}${toggle('music', 'music', 'Music')}</div></div>
<div class="f tile" data-w="words" data-s="focus" style="border-radius:20px;margin-top:14px;height:50px;padding:0 18px 0 19px;display:flex;align-items:center;gap:21px;font-weight:700;color:var(--deep)"><span style="color:var(--sky)">${solid('pencil', 26)}</span><span data-t="words" style="flex:1;white-space:nowrap">Add an idea in your own words</span></div>`,
  `${back()}${button('next', 'Continue', { cls: 'green', after: arrowR })}`));

const library = () => screen('day', panel('My games', sideText('count', '5 games'), `
<div data-z="scene" style="height:258px;margin:-10px -26px 0;background:linear-gradient(rgba(200,233,246,0),rgba(170,222,243,.5) 72%,rgba(222,241,249,.75) 84%,rgba(255,255,255,0))"></div>
<span class="abs" data-t="name" data-a="center" style="left:26px;right:26px;top:333px;height:30px;font-size:24px;font-weight:800;color:var(--deep);white-space:nowrap">Turbo Otter</span><span class="abs" data-t="info" data-a="center" style="left:26px;right:26px;top:338px;font-size:18px;white-space:nowrap">Racing, 2 players, version 3</span>
<p class="abs" data-t="empty" data-a="center" data-v="middle" style="left:120px;right:120px;top:120px;height:120px;font-size:24px;line-height:1.4;font-weight:700"></p>`,
  `${back('Home')}${button('open', 'Open', { cls: 'green', after: arrowR, states: 'focus,off' })}`) + roundArrows(196));

const card = () => screen('day', panel('<h1 data-t="name" style="width:470px">Turbo Otter</h1>', sideText('date', 'Made on December 23'), `
<span class="abs" data-z="cover" style="left:29px;top:84px;width:186px;height:260px"></span>
<p class="abs" data-t="idea" style="left:252px;top:82px;width:496px;height:76px;font-size:18px;line-height:1.4">An otter in a kart.</p>
<span class="abs" data-z="chips" style="left:252px;top:162px;width:496px;height:42px"></span>
<h2 class="abs" style="left:252px;top:231px;font-size:20px;line-height:1.3;font-weight:800;color:var(--deep)">Choose your version</h2>
${[0, 1, 2].map((i) => `<div class="abs f tile" data-w="v${i}" data-s="focus,on,on+focus" style="left:${252 + i * 169}px;top:266px;width:157px;height:72px;border-radius:20px"><span class="abs" data-t="v${i}_n" data-a="center" style="left:8px;top:14px;width:30px;font-size:28px;line-height:1.25;font-weight:800">1</span><span class="abs" data-t="v${i}_say" data-v="middle" style="left:44px;top:6px;width:104px;height:54px;font-size:16px;line-height:1.2;font-weight:700">First version</span>${badge('right:-9px;top:-11px;width:28px;height:28px')}</div>`).join('')}`,
  `${back()}<span style="display:flex;gap:18px;align-items:center">${button('improve', 'Improve this game', { before: solid('pencil', 24), states: 'focus,off' })}${button('play', 'Play', { cls: 'green big', before: solid('play', 26), css: 'width:170px;padding:0', states: 'focus,off' })}</span>`));

const crashed = () => screen('day', `${grass()}<div class="panel"><div class="head"><h1 data-t="title" style="width:700px">Oops, Turbo Otter stopped</h1></div><div class="line"></div>
<p class="abs" style="left:288px;top:113px;font-size:24px;line-height:1.35;font-weight:700">Your Wii is fine.<br>Your game is still there.</p>
<p class="abs" style="left:288px;top:197px;width:450px;font-size:18px;line-height:1.45">Hermes can read what happened just before and prepare a repaired version.</p>
<span class="abs" data-z="moment" style="left:288px;top:270px;width:450px;height:58px"></span></div>
<div class="abs" style="left:66px;top:108px;width:232px;height:272px;border:4px solid #fff;border-radius:28px/25px;overflow:hidden;background:url(art/background-day.webp) 6% 34%/auto 215%;box-shadow:0 0 0 2px #A9C8D6,0 6px 14px rgba(6,60,110,.28)">${pose('dandelion-wilted', 'left:-34px;top:0;height:284px')}${pose('grass-day', 'left:-120px;bottom:-34px;width:520px;height:70px')}</div>
<div class="foot">${button('later', 'Later')}<span style="display:flex;gap:18px;align-items:center"><span class="b f" data-w="revert" data-s="focus" style="width:270px;padding:0"><span data-t="revert" data-a="center" style="width:260px">Go back to version 2</span></span>${button('repair', 'Repair it', { cls: 'green big', before: solid('wrench', 28), css: 'padding:0 26px' })}</span></div>`);

const pairing = () => screen('day', panel('Link your Wii to your PC', '', `
<div style="display:grid;grid-template-columns:300px 1fr;gap:24px;align-items:center"><div style="display:flex;flex-direction:column;gap:24px">${['Open Wiimagine on the PC', 'Type this code on the PC', 'It’s linked when<br>the seed arrives'].map((t, i) => `<div style="display:flex;align-items:center;gap:14px;font-size:18px;line-height:1.3;font-weight:700"><span style="flex:none;width:36px;height:36px;border-radius:50%;background:#DDF3FC;color:var(--deep);display:grid;place-items:center;font-size:20px;font-weight:800;line-height:1">${i + 1}</span><span>${t}</span></div>`).join('')}</div>
<div class="tile" style="height:274px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:20px"><div style="display:flex;gap:12px">${[2, 8, 1, 4].map((n, i) => `<span style="width:74px;height:98px;border-radius:14px;border:2px solid #9DB6C2;background:#fff;box-shadow:inset 0 4px 0 #DCE8EE;display:grid;place-items:center"><span data-t="c${i}" data-a="center" style="width:70px;font-size:62px;line-height:1;font-weight:800;color:var(--deep)">${n}</span></span>`).join('')}</div>
<div style="display:flex;align-items:center;gap:14px">${icon('wii', 48, 58)}<span data-z="path" style="position:relative;width:150px;height:40px"><span class="abs" style="left:4px;right:4px;top:19px;border-top:4px dotted #9CC9DD"></span></span>${icon('pc', 48, 58)}</div><span data-t="state" data-a="center" style="width:360px;font-size:18px;line-height:1.2;font-weight:700;color:var(--second)">Waiting for the PC...</span></div></div>`, back()));

const row = (ic, name, t, say, right, last) => `<div style="display:flex;align-items:center;gap:14px;height:54px;${last ? '' : 'border-bottom:2px solid #D3E2E9'}">${icon(ic, 40, 48)}<span style="width:236px;font-weight:800">${name}</span><span ${t ? `data-t="${t}"` : ''} style="flex:1;font-size:16px;color:var(--second);white-space:nowrap">${say}</span>${right}</div>`;
const small = (w, t) => `<span class="b f small" data-w="${w}" data-s="focus">${t}</span>`;
const options = () => screen('day', panel('Settings', '', `<div style="margin-top:-8px">
${row('pc', 'My PC', 'pc', 'Linked', small('change', 'Change'))}
${row('size', 'Picture size', '', 'So nothing is cut off on the TV', small('adjust', 'Adjust'))}
${row('keyboard', 'USB keyboard', 'keyboard', 'No keyboard plugged in', '')}
${row('backup', 'Backup', 'backup', 'Made on December 20', small('redo', 'Back up'))}
${row('rumble', 'Rumble', '', 'The Wiimote rumbles when you point', '<span data-z="rumble" style="width:62px;height:32px"></span>', true)}</div>`, back()));

// The picture size: four corners to push against the edges of the TV.
const size = () => screen('day', `${grass()}
${[['left:0;top:0', '0 0 40px 0'], ['right:0;top:0', '0 0 0 40px'], ['left:0;bottom:0', '0 40px 0 0'], ['right:0;bottom:0', '40px 0 0 0']].map(([p, r]) => `<span class="abs" style="${p};width:64px;height:64px;background:var(--pollen);border-radius:${r};box-shadow:0 0 0 4px #fff"></span>`).join('')}
<div class="abs" style="left:147px;top:86px;width:560px;height:290px;${modal}"><h1 class="abs" style="left:28px;top:20px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:var(--deep)">Picture size</h1><p class="abs" style="left:28px;top:66px;width:500px;font-size:18px;line-height:1.45">Make it bigger until the four yellow corners touch the edges of the TV.</p><span class="abs" data-t="value" data-a="center" style="left:200px;top:144px;width:152px;font-size:40px;line-height:1.2;font-weight:800;color:var(--deep)">100</span></div>
${[['minus', 252], ['plus', 540]].map(([c, x]) => `<span class="abs f round" data-w="${c}" data-s="focus" style="left:${x}px;top:230px;width:56px;height:56px;box-shadow:0 2px 6px rgba(6,60,110,.38)">${line(c, 30, 3.6)}</span>`).join('')}
<span class="abs b f green" data-w="ok" data-s="focus" style="left:352px;top:304px;width:150px;padding:0">Done</span>`);

const dialog = () => overlay(`<div class="abs" data-w="frame" style="left:147px;top:112px;width:560px;height:246px;${modal}"><h1 class="abs" data-t="title" style="left:28px;top:20px;width:500px;font-size:28px;line-height:1.2;font-weight:800;letter-spacing:-.015em;color:var(--deep);white-space:nowrap">Title</h1><p class="abs" data-t="say" style="left:28px;top:66px;width:496px;height:84px;font-size:18px;line-height:1.45">Text</p></div>
<span class="abs b f" data-w="no" data-s="focus" style="left:178px;top:284px;width:240px;padding:0"><span data-t="no" data-a="center" style="width:230px">No</span></span>
<span class="abs b f green" data-w="yes" data-s="focus" style="left:436px;top:284px;width:240px;padding:0"><span data-t="yes" data-a="center" style="width:230px">Yes</span></span>`);

// ---------------------------------------------------------------- shared pieces

const piece = (w, x, y, h, body, css = '', states = '') => `<span class="abs" data-w="${w}" data-s="${states}" style="left:${x}px;top:${y}px;${css}">${body}</span>`;
const roundStep = (w, x, y, cls, t, body, css = '') => `<span class="abs round ${cls}" data-w="${w}" style="left:${x}px;top:${y}px;width:${t}px;height:${t}px;${css}">${body}</span>`;
const common = () => {
  const out = [];
  for (let i = 0; i < 4; i++) out.push(piece('drop' + (i + 1), 10 + i * 70, 10, 52, art('drop-' + (i + 1), 'width:52px;height:52px;display:block')));
  ['white', 'white-folded', 'white-round', 'blue', 'blue-folded', 'blue-round'].forEach((g, i) => out.push(piece('seed' + i, 300 + i * 70, 10, 84, art('seed-' + g, 'height:84px;display:block'))));
  const ics = [...genres, ...moods].map(([id]) => id).concat('players', 'difficulty', 'speed', 'gravity', 'tracks', 'colours', 'music', 'alarm');
  ics.forEach((id, i) => out.push(piece('i_' + id, 10 + (i % 14) * 60, 110 + Math.floor(i / 14) * 60, 48, art('icon-' + id, 'width:48px;height:48px;display:block'))));
  out.push(piece('i_pencil', 730, 170, 48, `<span style="display:grid;place-items:center;width:48px;height:48px;color:var(--sky)">${solid('pencil', 32)}</span>`));
  ['checkers', 'landscape', 'explosion', 'unknown'].forEach((d, i) => out.push(piece('disc' + i, 10 + i * 120, 240, 106, art('disc-' + d, 'width:106px;height:106px;display:block'))));
  out.push(`<span class="abs chip" data-w="chip" style="left:500px;top:240px;width:200px"></span>`);
  out.push(`<span class="abs" data-w="moment" style="left:500px;top:290px;width:300px;height:58px;border-radius:29px;background:#fff;border:2px solid #C3D3DB"></span>`);
  [['letter', 49, ''], ['wide', 76, 'grey'], ['space', 131, 'grey']].forEach(([n, w, c], i) => out.push(`<span class="abs key ${c}" data-w="key_${n}" data-s="focus" style="left:${10 + i * 160}px;top:360px;width:${w}px"></span>`));
  out.push(`<span class="abs key grey" data-w="key_on" data-s="focus" style="left:560px;top:360px;width:76px;background:linear-gradient(#E3F7FF,#A5E2FB);border-color:#7CC4E4"></span>`);
  out.push(roundStep('step_done', 10, 420, 'green', 40, line('check', 22, 3.4)), roundStep('step_now', 60, 416, '', 48, ''), roundStep('step_next', 116, 420, '', 40, '', '--r1:#fff;--r2:#C5D3DC;--r3:#8FA6B4;'));
  out.push('<span class="abs" data-w="line_green" style="left:20px;top:476px;width:60px;height:4px;background:#6CC324"></span><span class="abs" data-w="point_past" style="left:166px;top:450px;width:14px;height:14px;border-radius:7px;background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8"></span>');
  out.push(`<span class="abs" data-w="point_done" style="left:166px;top:430px;width:14px;height:14px;border-radius:7px;background:linear-gradient(#B5E54E,#6CC324);box-shadow:inset 0 -2px 0 #4C9A1B"></span><span class="abs" data-w="point_now" style="left:190px;top:430px;width:32px;height:14px;border-radius:7px;background:linear-gradient(#6FD3FA,#1598DC);box-shadow:inset 0 -2px 0 #0A6FB8"></span><span class="abs" data-w="point_next" style="left:240px;top:430px;width:14px;height:14px;border-radius:7px;background:#C6D6DE;box-shadow:inset 0 2px 0 #A9BFCA"></span>`);
  out.push(`<span class="abs" data-w="rail_empty" style="left:280px;top:430px;width:300px;height:14px;border-radius:7px;border:2px solid #9DB6C2;background:linear-gradient(#fff,#E3ECF0)"></span><span class="abs" data-w="rail_full" style="left:280px;top:450px;width:300px;height:14px;border-radius:7px;border:2px solid #9DB6C2;background:linear-gradient(#6FD8FB,#1598DC)"></span><span class="abs" data-w="notch" style="left:600px;top:432px;width:9px;height:9px;border-radius:50%;background:#fff;border:1.5px solid rgba(10,95,150,.45)"></span>`);
  out.push(`<span class="abs round" data-w="knob" data-s="focus" style="left:640px;top:415px;width:34px;height:34px"></span>`);
  out.push(...[['toggle_no', 700, '#9DB6C2;background:linear-gradient(#CBD9E0,#EEF4F7)', 1], ['toggle_yes', 780, '#4C9A1B;background:linear-gradient(#8ED43C,#C9F05C)', 31]].map(([w, x, c, l]) => `<span class="abs toggle" data-w="${w}" data-s="focus" style="left:${x}px;top:416px;width:62px;height:32px;border-radius:16px;border:2px solid ${c}"><i class="abs" style="top:1px;left:${l}px;width:26px;height:26px;border-radius:50%;background:linear-gradient(#fff,#D5E2E9);box-shadow:0 1px 3px rgba(6,50,90,.5)"></i></span>`));
  // The box art: a rounded white frame to lay over the picture, with and without the focus ring.
  out.push(`<span class="abs f cover" data-w="cover_frame" data-s="focus" style="left:10px;top:480px;width:156px;height:218px;border:5px solid #fff;border-radius:12px;--tr:transparent;box-shadow:0 0 0 1px rgba(10,60,100,.25),0 6px 12px rgba(6,50,90,.35)"></span>`);
  out.push(`<span class="abs" data-w="shadow" style="left:200px;top:480px;width:156px;height:218px;border-radius:12px;background:rgba(6,50,90,.28);filter:blur(6px)"></span>`);
  out.push(`<span class="abs" data-w="white" style="left:400px;top:480px;width:32px;height:32px;background:#fff"></span>`);
  out.push(`<span class="abs" data-w="home" style="left:450px;top:480px;height:48px;padding:0 22px 0 6px;border-radius:24px;border:2px solid rgba(255,255,255,.34);background:linear-gradient(rgba(16,74,124,.92),rgba(7,38,74,.92));display:flex;align-items:center;gap:11px;font-weight:700;color:#fff;white-space:nowrap"><span class="round" style="width:36px;height:36px">${solid('home', 20)}</span><span>HOME: back to Wiimagine</span></span>`);
  return `<div class="e" style="height:760px">${out.join('')}</div>`;
};

export const SCREENS = { title, menu, genre, mood, idea, qr, summary, growing, ready, discs, changes, disc_summary: discSummary, library, card, crashed, pairing, options, size, dialog, common };

// Sizes and weights of the letters the Wii needs.
export const LETTERS = [[16, 500], [16, 700], [18, 500], [18, 700], [18, 800], [20, 700], [20, 800], [24, 700], [24, 800], [28, 800], [40, 800], [62, 800]];
