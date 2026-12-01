// SPDX-License-Identifier: GPL-3.0-only
// The playground. Poke a lump and it sounds. Near you it looms and goes low; far off it's a crumb and goes high.
// Push lumps together and they become a band. Nothing goes back.
import { Lump, attic, sounds, lastThing } from './lumps.js';
import { svg } from './icons.js';
import { $, $$, calm, wake, ears, say, sign, thump, noEars, feed, sound, volume } from './sim.js';
import { did } from './coach.js';
const cv = $('#ground'), g = cv.getContext('2d'), tags = $('#tags'), lumps = [];
let S = 3, W = innerWidth, H = innerHeight, tool = 'poke', dirty = true, caught = 0, busy = false;
const PENT = [-17, -15, -12, -10, -8, -5, -3, 0, 2, 4, 7, 9, 12, 14, 16, 19], cap = () => W < 900 ? 18 : 28;
const near = () => W < 900 ? Math.max(19, Math.min(68, (H - 400) * .135, W * .165)) : Math.min(112, .125 * H);
const top = () => W < 900 ? Math.max(H < 620 ? 150 : 172, H * .21) : Math.max(H * (W < 1181 ? .22 : .26), 172), low = () => H - (W < 900 ? 256 : 176) - near() * .95, right = () => W < 900 ? W : W - 400;
const px = l => [l.x * right(), top() + l.y * (low() - top())];
const radius = l => { const a = W < 900 ? Math.min(11, near() * .42) : 13; return (a + (near() - a) * Math.max(0, Math.min(1, l.y)) ** 1.25) * l.mass; };
const semis = l => { const want = (0.5 - l.y) * 32; return PENT.reduce((a, b) => Math.abs(b - want) < Math.abs(a - want) ? b : a); };
const alive = () => lumps.filter(l => !l.fall);

function add(l) {
  l.tag = document.createElement('button'); l.tag.className = 'tag'; l.tag.innerHTML = svg(l.kind); l.tag.dataset.t = l.kind === 'star' ? 'sound' : l.kind; l.tag.setAttribute('aria-label', l.name);
  l.tag.addEventListener('click', e => { if (e.detail === 0) use(l); });     // keyboards and screen readers poke here
  tags.append(l.tag); lumps.push(l); dirty = true; tags.classList.toggle('few', alive().length <= 12);
  const on = alive(); if (on.length > cap()) lose(on.find(q => !q.in) || on[0], true);
  return l;
}
function lose(l, quiet) { if (l.fall) return; l.fall = .001; l.tag.remove(); dirty = true; if (!quiet) { play(l, 0, .5, -24); thump('tap'); did('lose'); say(l.name + ' is gone'); } }
function name(l) { l.tag.classList.add('said'); clearTimeout(l.nt); l.nt = setTimeout(() => l.tag.classList.remove('said'), 2200); }
function play(l, when = 0, vol = .8, slide = 0) {
  const ctx = wake(); if (!ctx || sound.hush) return;
  const t = Math.max(when, ctx.currentTime), s = ctx.createBufferSource(), a = ctx.createGain(), r = 2 ** (semis(l) / 12);
  s.buffer = l.voice(ctx); s.playbackRate.setValueAtTime(r, t); if (slide) s.playbackRate.exponentialRampToValueAtTime(r * 2 ** (slide / 12), t + .6);
  a.gain.setValueAtTime(vol * Math.min(1, .5 + l.mass * .5), t); if (slide) a.gain.linearRampToValueAtTime(0, t + .6);
  let out = a; if (ctx.createStereoPanner) { out = ctx.createStereoPanner(); out.pan.value = Math.max(-.8, Math.min(.8, l.x * 1.6 - .8)); a.connect(out); }
  s.connect(a); out.connect(sound.play); s.start(t); s.stop(slide ? t + .6 : t + Math.min(8, l.secs / r + .05));
  s.onended = () => { a.disconnect(); if (out !== a) out.disconnect(); };
  setTimeout(() => { l.hop = 1; dirty = true; name(l); }, Math.max(0, (t - ctx.currentTime) * 1000));
}
// Split: one lump becomes a few.
function wreck(l) {
  if (l.secs < .09) { play(l); thump('no'); l.shiver = 1; return; }
  const n = l.secs > .6 ? 4 : 3, k = Math.floor(l.buf.length / n); play(l, 0, .9, -9); l.fall = 1; l.tag.remove();
  for (let i = 0; i < n; ++i) {
    const a = i / n * 6.28 + .6, q = new Lump(l.buf.slice(i * k, (i + 1) * k), l.rate, { name: l.name.startsWith('bit of') ? l.name : 'bit of ' + l.name, kind: l.kind, mass: .62 * l.mass, back: i === 2, x: l.x, y: l.y });
    q.ramp = l.ramp; q.vx = Math.cos(a) * 1.1; q.vy = Math.sin(a) * 1.1; add(q);
  }
  say('crumbs'); thump('wreck'); did('wreck'); quake(); dirty = true;
}
function use(l) {
  wake(); if (tool === 'wreck') return wreck(l); if (tool === 'lose') return lose(l); play(l); name(l); thump('tap'); did('poke'); say(l.name);
}

// --- the band: lumps that touch keep time together ---
let bands = [], beat = 0, next = 0; const STEP = .125;
function huddle() {
  const on = alive().filter(l => !l.fly), seen = new Set(), was = bands.length; bands = [];
  const touch = (a, b) => { const [x, y] = px(a), [u, v] = px(b); return Math.hypot(x - u, (y - v) * 1.15) < (radius(a) + radius(b)) * 1.0 + 3; };
  for (const l of on) {
    if (seen.has(l)) continue; const q = [l], b = []; seen.add(l);
    while (q.length) { const a = q.pop(); b.push(a); for (const o of on) if (!seen.has(o) && touch(a, o)) { seen.add(o); q.push(o); } }
    if (b.length > 1) bands.push(b.sort((a, c) => a.x - c.x));
  }
  tags.classList.toggle('few', on.length <= 12); on.forEach(l => { l.in = bands.some(b => b.includes(l)); }); 
  if (bands.length > was && sound.ctx) { thump('band'); did('band'); say('a band'); }
}
setInterval(() => {
  const ctx = sound.ctx; if (!ctx || ctx.state !== 'running' || document.hidden || sound.hush || !$('#real').paused) return;
  huddle(); if (next < ctx.currentTime) next = ctx.currentTime + .05;
  for (; next < ctx.currentTime + .16; next += STEP, beat = (beat + 1) % 16) for (const b of bands) b.forEach((l, i) => {     // small ones are busy, big ones take their time
    const every = l.y < .3 ? 4 : l.y < .62 ? 8 : 16, off = Math.round(i / b.length * 16) + (l.back ? 1 : 0);
    if (beat % every === off % every) play(l, next, .6 / Math.sqrt(Math.sqrt(b.length - 1)));
  });
}, 40);

// --- hands, as many as you have ---
const grabs = new Map(); let over = null;
const at = (x, y) => alive().sort((a, b) => b.y - a.y).find(l => { const [u, v] = px(l); return Math.hypot(x - u, y - v) < Math.max(26, radius(l) * 1.02); });
// On the watch means: your finger is on it, or the lump mostly is. The strap and the buttons count.
const overWatch = (x, y, l) => {
  const hit = (e, pad) => { const r = e.getBoundingClientRect(); if (!r.width) return false; if (x > r.left - pad && x < r.right + pad && y > r.top - pad && y < r.bottom + pad) return true;
    const [u, v] = px(l), d = Math.hypot(u - Math.max(r.left, Math.min(r.right, u)), v - Math.max(r.top, Math.min(r.bottom, v))); return d < radius(l) * .7; };
  return hit($('#watch .case'), 14) || (W >= 900 && (hit($('#watch'), 14) || hit($('#watchdeck'), 6)));
};
cv.addEventListener('pointerdown', e => {
  wake(); if (onCard(e.clientX, e.clientY)) return holdCard(e); const l = at(e.clientX, e.clientY); if (!l) return; delete l.fly;
  const [u, v] = px(l); grabs.set(e.pointerId, { l, dx: e.clientX - u, dy: e.clientY - v, x: e.clientX, y: e.clientY, moved: false, said: 0, quiet: document.body.dataset.at !== 'playground' }); document.body.classList.add('dragging');
  try { cv.setPointerCapture(e.pointerId); } catch {} e.preventDefault();
});
addEventListener('pointermove', e => {                    // on the window: nothing that opens over the playground can steal a drag
  const q = grabs.get(e.pointerId); if (!q) { if (e.target !== cv) return; if (onCard(e.clientX, e.clientY)) { cv.style.cursor = 'pointer'; return; } const l = at(e.clientX, e.clientY); cv.style.cursor = l ? (tool === 'poke' ? 'grab' : 'crosshair') : ''; if (l && l !== over && e.pointerType === 'mouse') name(l); over = l; return; }
  if (!q.moved && Math.hypot(e.clientX - q.x, e.clientY - q.y) < 7) return;
  q.moved = true; cv.style.cursor = 'grabbing'; q.l.vx = q.l.vy = 0; const was = semis(q.l);
  q.l.x = (e.clientX - q.dx) / right(); q.l.y = Math.max(0, Math.min(1, (e.clientY - q.dy - top()) / (low() - top())));
  if (semis(q.l) !== was && performance.now() - q.said > 170) { q.said = performance.now(); play(q.l, 0, .4); thump('tick'); }
  $('#watch').classList.toggle('hungry', overWatch(e.clientX, e.clientY, q.l)); dirty = true;
});
for (const n of ['pointerup', 'pointercancel']) addEventListener(n, e => {
  const q = grabs.get(e.pointerId); if (!q) return; grabs.delete(e.pointerId); if (!grabs.size) document.body.classList.remove('dragging'); cv.style.cursor = ''; $('#watch').classList.remove('hungry'); wake();
  if (q.l.fall) return; if (!q.moved) { if (n === 'pointerup' && !q.quiet) use(q.l); return; }
  did('drag'); if (overWatch(e.clientX, e.clientY, q.l)) { did('feed'); q.l.fall = 1; q.l.tag.remove(); dirty = true; feed(q.l); return; }
  if (e.clientX < 4 || e.clientX > W - 4 || e.clientY < 4 || e.clientY > H - 4) return lose(q.l);
  q.l.x = Math.max(.03, Math.min((W < 900 ? W - 12 : right()) / right(), q.l.x)); dirty = true;
});
$$('[data-tool]').forEach(b => b.addEventListener('click', () => { tool = b.dataset.tool; thump('tap'); $$('[data-tool]').forEach(q => q.setAttribute('aria-pressed', String(q === b))); }));
function quake() { if (!calm) cv.animate([{ translate: '0 0' }, { translate: '-4px 3px' }, { translate: '4px -2px' }, { translate: '-2px 1px' }, { translate: '0 0' }], { duration: 180 }); }

// --- the pink button: the ears remember five seconds and draw them, so you press after ---
const btn = $('#catch'), hg = $('#heard').getContext('2d'); let bars = [];
const nope = () => { thump('no'); btn.classList.remove('nope'); void btn.offsetWidth; btn.classList.add('nope'); };
function draw() {
  const w = 118, n = bars.length; hg.clearRect(0, 0, w, 20); hg.fillStyle = '#fff';
  for (let i = 0; i < n; ++i) { const h = Math.max(1, Math.round(Math.min(1, Math.sqrt(bars[i]) * 1.5) * 10)); hg.fillRect(w - n + i, 10 - h, 1, h * 2); }
  btn.classList.toggle('ripe', Math.max(0, ...bars) > .05);
}
function tune(on) { btn.dataset.t = on ? 'grab' : 'listen'; btn.classList.toggle('listening', on); btn.setAttribute('aria-label', on ? 'keep that sound' : 'listen'); $('#deaf').hidden = !on; bars = []; draw(); }
btn.addEventListener('click', async () => {
  if (busy) return; busy = true;
  try {
    if (!ears.on) {
      btn.classList.add('asking'); const ok = await ears.start(); btn.classList.remove('asking');
      if (ok) { tune(true); say('listening. make a noise, then press again.'); did('listen'); } else { noEars(); nope(); }
      return;
    }
    if (ears.forWatch) { ears.forWatch = false; tune(true); }
    const { heard, rate } = await ears.grab(), d = heard && lastThing(heard, rate); if (!d) { say('too quiet'); return nope(); }
    ears.node.port.postMessage('forget'); bars = []; draw();
    const l = new Lump(d, rate, { back: ++caught % 6 === 0 }); place(l); fly(l, btn); add(l); play(l, sound.ctx.currentTime + .05); did('keep'); say('kept ' + l.name);
  } finally { busy = false; }
});
$('#deaf').addEventListener('click', () => { ears.stop(); say('ears off'); });
ears.level = v => { if (!ears.on) return; if (!btn.classList.contains('listening') && !ears.forWatch) tune(true); bars.push(v); if (bars.length > 118) bars.shift(); draw(); };
ears.off = () => tune(false);

// --- the bag: more from Synthfarm, three at a time ---
let deck = [], spare = [], reach = false;
$('#bag').addEventListener('click', async () => {
  if (reach) return; reach = true; wake(); thump('tap'); $('#bag').classList.add('down'); btnWiggle($('#bag'));
  try {
    if (!deck.length) { deck = [...await sounds('bag'), ...spare]; for (let i = deck.length; --i > 0;) { const j = Math.random() * (i + 1) | 0; [deck[i], deck[j]] = [deck[j], deck[i]]; } }
    const got = deck.splice(0, 3); got.forEach((c, i) => setTimeout(() => { const l = new Lump(c.buf, c.rate, c); place(l); fly(l, $('#bag')); add(l); play(l, 0, .5); }, i * 260)); did('bag'); say('out came ' + got.map(c => c.name).join(', '));
  } catch (e) { console.warn(e); sign(['bag'], 1500, 'no'); thump('no'); }
  finally { $('#bag').classList.remove('down'); setTimeout(() => { reach = false; }, 800); }
});
$('#bag').addEventListener('pointerenter', () => sounds('bag').catch(() => {}));
function btnWiggle(e) { if (!calm) e.animate([{ rotate: '0deg' }, { rotate: '-9deg' }, { rotate: '9deg' }, { rotate: '-5deg' }, { rotate: '0deg' }], { duration: 320 }); }
function fly(l, el) { if (calm) { l.pop = 1; return; } const r = el.getBoundingClientRect(); l.fly = { t: 0, x: l.x, y: l.y, x0: (r.left + r.width / 2) / right(), y0: (r.top - top()) / (low() - top()) }; l.x = l.fly.x0; l.y = l.fly.y0; l.pop = 1; }
function place(l) {                                        // somewhere with room
  let best = [.5, .5], bd = -1e9;
  for (let i = 0; i < 40; ++i) {
    l.x = .08 + Math.random() * .84; l.y = .32 + Math.random() * .5; const [x, y] = px(l);
    const d = Math.min(W, ...alive().map(q => { const [u, v] = px(q); return Math.hypot(x - u, y - v) - radius(q); })); if (d > bd) { bd = d; best = [l.x, l.y]; }
  }
  [l.x, l.y] = best;
}

// --- picture ---
function size() { W = innerWidth; H = innerHeight; S = W < 900 ? 2 : 3; cv.width = Math.ceil(W / S); cv.height = Math.ceil(H / S); cv.style.width = cv.width * S + 'px'; cv.style.height = cv.height * S + 'px'; dirty = true; }
addEventListener('resize', size);
const dust = Array.from({ length: 46 }, (_, i) => [((i * 73 + 11) % 97) / 97, ((i * 41 + 7) % 89) / 89, i % 5 === 0 ? 2 : 1]);
let last = 0;
function frame(t) {
  requestAnimationFrame(frame); const dt = Math.min(.05, (t - last) / 1000); last = t; if (document.hidden) return;
  for (const l of lumps) {
    if (l.hop > 0) { l.hop = Math.max(0, l.hop - dt * 4.2); dirty = true; } if (l.pop > 0) { l.pop = Math.max(0, l.pop - dt * 4); dirty = true; } if (l.fall) { l.fall += dt * 2.4; dirty = true; } if (l.shiver > 0) { l.shiver = Math.max(0, l.shiver - dt * 3); dirty = true; }
    if (l.fly) { const f = l.fly; f.t = Math.min(1, f.t + dt * 2); const k = 1 - (1 - f.t) ** 3; l.x = f.x0 + (f.x - f.x0) * k; l.y = f.y0 + (f.y - f.y0) * k - Math.sin(f.t * Math.PI) * .12; if (f.t >= 1) { l.x = f.x; l.y = f.y; delete l.fly; } dirty = true; }
    if (l.vx || l.vy) { l.x = Math.max(.04, Math.min(.96, l.x + l.vx * dt)); l.y = Math.max(0, Math.min(1, l.y + l.vy * dt)); const k = .9 ** (dt * 60); l.vx *= k; l.vy *= k; if (Math.hypot(l.vx, l.vy) < .01) l.vx = l.vy = 0; dirty = true; }
  }
  for (let i = lumps.length; i--;) if (lumps[i].fall > 1) { lumps.splice(i, 1); dirty = true; }
  if (!dirty || (document.body.dataset.at !== 'playground' && W < 900)) return; dirty = false;
  g.clearRect(0, 0, cv.width, cv.height); g.fillStyle = '#bcd5f2'; for (const [u, v, s] of dust) g.fillRect(u * cv.width | 0, v * cv.height | 0, s, s);
  drawCard(false);
  const list = [...lumps].sort((a, b) => a.y - b.y).map(l => { const k = l.look(radius(l) / S * (1 - (l.pop || 0) * .7) * (l.fall ? Math.max(.12, 1 - l.fall) : 1)), [x, y] = px(l); return { l, k, x, y, up: calm ? 0 : Math.sin(l.hop * Math.PI) * k.R * .5 }; }).map(o => { if (o.l.shiver) o.x += Math.sin(o.l.shiver * 40) * 4 * o.l.shiver; return o; });
  for (const { l, k, x, y, up } of list) g.drawImage(k.shade, Math.round(x / S + k.sx + up * .8 * (l.back ? -1 : 1)), Math.round(y / S + k.sy + up * .25));
  let hung = false;
  for (const { l, k, x, y, up } of list) {
    if (!hung && l.y > card.y) { hung = true; drawCard(true); }
    g.drawImage(k.body, Math.round(x / S - k.o), Math.round(y / S - k.o - up));
    if (!l.fall) { const half = l.tag.offsetWidth / 2, tx = Math.max(half + 4, Math.min(W - half - 4, x)); l.tag.style.transform = `translate(${Math.round(tx - half)}px, ${Math.round(Math.max(2, y - radius(l) - l.tag.offsetHeight - 2 - up * S))}px)`; l.tag.classList.toggle('hot', l.hop > .3); }
  }
  if (!hung) drawCard(true);
}
// --- the film: a snapshot of the real one, left lying about. It moves. Tap it for the cinema ---
const card = { x: .5, y: 1, hover: 0 }, roll = document.createElement('video'), tint = document.createElement('canvas'), tg = tint.getContext('2d', { willReadFrequently: true });
Object.assign(roll, { muted: true, loop: true, playsInline: true, preload: 'auto', src: 'img/peek.mp4' }); roll.setAttribute('muted', ''); roll.setAttribute('playsinline', '');
const CW = 28, CH = 32, BAY = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]; tint.width = CW; tint.height = CH; let crayons = null, shown = false;
const cardBox = () => { const w = CW + 4, h = CH + 10, k = W < 900 ? 1 : 1.4, sc = S * Math.max(.6, k * (.62 + .38 * card.y)) * (W < 900 ? (H < 620 ? .72 : 1) : Math.min(1, near() / 108)), pw = w * sc, ph = h * sc, [u, v] = px(card); return { x: u - pw / 2, y: v - ph / 2, w: pw, h: ph }; };
const onCard = (x, y) => { const b = cardBox(); return x > b.x - 4 && x < b.x + b.w + 4 && y > b.y - 4 && y < b.y + b.h + 4 && !alive().some(l => { const [u, v] = px(l); return l.y > card.y && Math.hypot(x - u, y - v) < radius(l); }); };
export const cardAt = () => cardBox(); cardAt.hide = () => { card.off = dirty = true; };
function placeCard() { [card.x, card.y] = W < 900 ? [H < 620 ? .665 : .62, H < 620 ? 1 : .93] : [.585, .98]; roll.load(); if (!calm) roll.play().catch(() => {}); }
function develop() {                                       // the film, in the watch's crayons
  if (roll.readyState < 2) return false; crayons ||= [...document.querySelectorAll('#swatches i')].map(i => getComputedStyle(i).backgroundColor.match(/\d+/g).map(Number));
  tg.drawImage(roll, 0, 0, CW, CH); const im = tg.getImageData(0, 0, CW, CH), d = im.data;
  for (let i = 0; i < CW * CH; ++i) { const t = (BAY[(i / CW & 3) * 4 + (i % CW & 3)] / 16 - .47) * 34, r = d[i * 4] + t, q = d[i * 4 + 1] + t, b = d[i * 4 + 2] + t; let best = 0, bd = 1e9; crayons.forEach((c, k) => { const e = (c[0] - r) ** 2 * .9 + (c[1] - q) ** 2 * 1.2 + (c[2] - b) ** 2 * .8; if (e < bd) { bd = e; best = k; } }); [d[i * 4], d[i * 4 + 1], d[i * 4 + 2]] = crayons[best]; }
  tg.putImageData(im, 0, 0); return shown = true;
}
function drawCard(body) {
  if (card.off) return;
  const b = cardBox(), x = Math.round(b.x / S), y = Math.round(b.y / S), w = Math.round(b.w / S), h = Math.round(b.h / S), m = Math.max(1, Math.round(w / 16)), foot = Math.round(h * .2);
  if (!body) { g.fillStyle = '#9fc3ee'; for (let i = 0; i < h * .55; ++i) g.fillRect(Math.round(x + i * .9 + 2), Math.round(y + h - i * .42), w, 1); return; }
  g.fillStyle = '#14306b'; g.fillRect(x - 1, y - 1, w + 2, h + 2); g.fillStyle = card.hover ? '#ffe3ee' : '#fff'; g.fillRect(x, y, w, h);
  g.fillStyle = '#000'; g.fillRect(x + m, y + m, w - 2 * m, h - m - foot); g.imageSmoothingEnabled = false; if (shown) g.drawImage(tint, x + m, y + m, w - 2 * m, h - m - foot);
  const p = Math.max(5, foot - 3) | 1, cx = x + Math.round(w / 2 - p / 4), cy = y + h - Math.round(foot / 2) - (p >> 1); g.fillStyle = '#d90a5c'; for (let i = 0; i < p; ++i) g.fillRect(cx, cy + i, 1 + Math.min(i, p - 1 - i), 1);
  if (!card.tag) { card.tag = document.createElement('button'); card.tag.className = 'tag keep'; card.tag.dataset.t = 'preview'; card.tag.setAttribute('aria-label', 'preview: a film of the real watch'); card.tag.addEventListener('click', e => { if (e.detail === 0) location.hash = '#film'; }); tags.append(card.tag); }
  const half = card.tag.offsetWidth / 2; card.tag.style.transform = `translate(${Math.round(Math.max(2, Math.min(W - half * 2 - 2, b.x + b.w / 2 - half)))}px, ${Math.round(b.y + b.h + 3)}px)`;
}
setInterval(() => { if (document.hidden || calm && shown || document.body.dataset.at !== 'playground') return; if (develop()) dirty = true; }, 125);
let cardGrab = null;
// --- the one volume ---
$$('.volbox').forEach(v => { const pop = $('.volpop', v), b = $('.bVol', v), r = $('.vol', v); v.show = on => { pop.hidden = !on; b.setAttribute('aria-expanded', String(on)); };
  b.addEventListener('click', () => { thump('tap'); v.show(pop.hidden); if (!pop.hidden) r.focus({ preventScroll: true }); }); r.addEventListener('input', () => volume(+r.value)); });
addEventListener('pointerdown', e => { $$('.volbox').forEach(v => { if (!v.contains(e.target)) v.show(false); }); }, true);
function holdCard(e) { const b = cardBox(); cardGrab = { id: e.pointerId, x: e.clientX, y: e.clientY, dx: e.clientX - b.x - b.w / 2, dy: e.clientY - b.y - b.h / 2, moved: false, quiet: document.body.dataset.at !== 'playground' }; try { cv.setPointerCapture(e.pointerId); } catch {} e.preventDefault(); if (roll.paused && !calm) roll.play().catch(() => {}); }
addEventListener('pointermove', e => {
  if (cardGrab?.id === e.pointerId) { const q = cardGrab; if (!q.moved && Math.hypot(e.clientX - q.x, e.clientY - q.y) < 7) return; q.moved = true; card.x = Math.max(.04, Math.min((W < 900 ? W - 30 : right()) / right(), (e.clientX - q.dx) / right())); card.y = Math.max(0, Math.min(1, (e.clientY - q.dy - top()) / (low() - top()))); dirty = true; }
  else if (!grabs.size) { const on = e.target === cv && onCard(e.clientX, e.clientY) ? 1 : 0; if (on !== card.hover) { card.hover = on; dirty = true; } }
});
for (const n of ['pointerup', 'pointercancel']) addEventListener(n, e => { if (cardGrab?.id !== e.pointerId) return; const q = cardGrab; cardGrab = null; if (n === 'pointerup' && !q.moved && !q.quiet) { thump('tap'); location.hash = '#film'; } });

// --- laid out with care, one facing the wrong way ---
const wide = [[.08, .20], [.26, .04], [.47, .20], [.66, .02], [.90, .26], [.14, .58], [.40, .60], [.64, .56], [.88, .72], [.34, 1]],
  tall = [[.14, .02], [.48, .10], [.84, .22], [.20, .30], [.54, .36], [.84, .56], [.18, .64], [.5, .64], [.84, .97], [.30, 1]],
  seat = ['snap', 'bell', 'crackle', 'coin', 'knock', 'hen', 'scrape', 'squeak', 'glass', 'hum'], ramps = { hen: 3, bell: 1, knock: 0, glass: 4, crackle: 0, squeak: 2, hum: 2, snap: 1, coin: 3, scrape: 4 };
export async function begin() {
  size(); placeCard(); requestAnimationFrame(frame);
  let stuff; try { const s = await sounds('start'); stuff = seat.map(k => s.find(c => c.kind === k)).filter(Boolean); } catch (e) { console.warn(e); stuff = attic(); }
  // Six to start with; the rest wait in the bag
  const all = stuff.map((c, i) => [c, i]), go = stuff.length === 10 ? all.filter(([c]) => ['hen', 'bell', 'knock', 'crackle', 'squeak', 'hum'].includes(c.kind)) : all.slice(0, 6); spare = all.filter(q => !go.includes(q)).map(q => q[0]);
  go.forEach(([c, at], i) => setTimeout(() => { const [x, y] = (W < 900 ? tall : wide)[at], l = add(new Lump(c.buf, c.rate, { ramp: ramps[c.kind], ...c, x, y })); if (!calm) l.pop = 1; }, calm ? 0 : i * 60));
}
export const peek = () => ({ n: alive().length, bands: bands.map(b => b.length), list: alive().filter(l => !l.fly).map(l => ({ name: l.name, kind: l.kind, p: px(l), r: radius(l), semis: semis(l), back: l.back })) });
export const redraw = () => { dirty = true; };
