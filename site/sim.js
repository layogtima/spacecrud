// SPDX-License-Identifier: GPL-3.0-only
// The watch in the page. Screens, gestures and sound are the firmware itself, compiled to WebAssembly;
// this file only passes hands in and paints pixels out.
import { svg, icon } from './icons.js';
import { sounds } from './lumps.js';
export const $ = (s, r = document) => r.querySelector(s), $$ = (s, r = document) => [...r.querySelectorAll(s)];
export const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
// Words go to screen readers; everybody else gets pictures.
export const say = t => { $('#says').textContent = t; };
let signT = 0; export const sign = (icons, ms = 1600, mood = '') => { const e = $('#sign'); clearTimeout(signT); e.className = ''; void e.offsetWidth; e.innerHTML = [].concat(icons).map(svg).join(''); e.className = 'on ' + mood; signT = setTimeout(() => { e.className = ''; }, ms); };
// A little thump for hands that can feel it. Never while the mic is open: it would record its own thump.
const THUMP = { tap: 10, tick: 5, band: [14, 50, 14], wreck: [34, 24, 18, 18, 10], keep: [12, 34, 28], no: [22, 46, 22] };
let iosTick = null;
export function thump(kind) {
  if (ears.on) return;
  if (navigator.vibrate) return void navigator.vibrate(THUMP[kind]);
  if (!matchMedia('(pointer: coarse)').matches) return;   // iPhone: no vibrate(), but its switches tick when flipped
  if (!iosTick) { const l = document.createElement('label'); l.className = 'sr'; l.setAttribute('aria-hidden', 'true'); l.innerHTML = '<input type="checkbox" switch tabindex="-1">'; document.body.append(l); iosTick = l; }
  iosTick.click();
}
const glass = $('#glass'), watch = $('#watch'), PW = 410, PH = 502, seed = (Math.random() * 2 ** 31) | 1;
let x, pack, fbCtx, img, pal32, W, H, bytes, node = null, vol = null, starting = null, talking = false;
const hand = { down: false, x: 0, y: 0, boot: false, pwr: false, ax: 0, ay: 0, az: 1 };
export const sound = { ctx: null, master: null, play: null, level: .8, hush: false };
// One volume for everything: playground, synth and film. Sliding record/volume on the watch moves the same number.
export function volume(v, fromWatch) {
  sound.level = v; if (sound.play) sound.play.gain.value = (v / .8) ** 2; if (x && !fromWatch) x.sim_set(6, v); $('#real').volume = Math.min(1, v / .8);
  $$('.vol').forEach(e => { if (+e.value !== v) e.value = v; }); $$('.bVol').forEach(e => { e.dataset.t = v < .01 ? 'hush' : 'volume'; icon(e, v < .01 ? 'hush' : 'loud'); });
}

export async function load() {
  bytes = await (await fetch('spacecrud.wasm')).arrayBuffer();
  x = (await WebAssembly.instantiate(bytes, {})).instance.exports;
  x._initialize(); x.sim_init(seed, 32000); x.sim_set(6, sound.level);
  pack = new Float64Array(x.memory.buffer, x.sim_pack(), 32);
  W = x.sim_info(0); H = x.sim_info(1);
  const p = new Uint8Array(x.memory.buffer, x.sim_palette(), 24 * 3);
  pal32 = new Uint32Array(256).map((_, i) => i < 24 ? (255 << 24 | p[i * 3 + 2] << 16 | p[i * 3 + 1] << 8 | p[i * 3]) >>> 0 : 0xff000000);
  glass.width = W; glass.height = H; fbCtx = glass.getContext('2d'); img = fbCtx.createImageData(W, H);
  document.documentElement.classList.add('live');
  hands(); pickers(); explainers(); requestAnimationFrame(tick);
}
function blit(ptr, c, im, w, h, stride) {
  const src = new Uint8Array(x.memory.buffer, ptr, stride * h), d = new Uint32Array(im.data.buffer);
  for (let y = 0; y < h; ++y) for (let i = 0; i < w; ++i) d[y * w + i] = pal32[src[y * stride + i]];
  c.putImageData(im, 0, 0);
}
// --- time: gestures every 8 ms like the watch, pictures at about 30 a second ---
let t0 = 0, simNow = 0, drawAt = 0, owed = 0;
function tick(t) {
  requestAnimationFrame(tick);
  const dt = Math.min(100, t - (t0 || t)); t0 = t;
  for (owed += dt; owed >= 8; owed -= 8) {
    simNow += 8;
    x.sim_step(simNow, hand.down, hand.x, hand.y, hand.boot, hand.pwr, simNow % 24 === 0, hand.ax, hand.ay, hand.az, (Math.random() * 2 ** 32) >>> 0);
    if (!node && !starting) x.sim_audio(256);       // asleep: the engine still plays, to nobody
  }
  if (node) node.port.postMessage({ controls: controls() });
  if (t - drawAt > 30 && !document.hidden) { drawAt = t; blit(x.sim_frame(), fbCtx, img, W, H, W); readout(); }
}
// A press on record only reaches the engine once the browser's microphone is really open.
const START = 9; let allowed = 0, denied = 0, asking = false;
function controls() {
  const n = x.sim_get_controls(), c = pack.slice(0, n), want = c[START] - denied;
  if (want !== allowed) { if (ears.on) allowed = want; else if (!asking) askEars(); }
  c[START] = allowed; return c;
}
async function askEars() {
  asking = true; $('#bBoot').classList.add('asking'); sign(['ear'], 20000, 'ask'); say('asking to use the microphone');
  const ok = await ears.start(); asking = false; $('#bBoot').classList.remove('asking');
  if (ok) { ears.forWatch = true; sign(['ear', 'rec'], 900); say('recording'); return; }
  x.sim_get_controls(); denied = pack[START] - allowed; noEars();
}
export function noEars() { sign(['deaf'], 2600, 'no'); say('no microphone. allow it for this page, or drop a lump on the watch.'); thump('no'); $('#bBoot').classList.add('nope'); setTimeout(() => $('#bBoot').classList.remove('nope'), 500); }
let lastKey = -1, ate = '', lastCap = 0, mum = 0;
function readout() {
  x.sim_get_controls(); const scene = pack[7], raw = pack[6], lv = Math.round(Math.sqrt(pack[4]) * 100) / 100; if (Math.abs(lv - sound.level) > .006) volume(lv, true);
  x.sim_get_status(); const cap = pack[0], tape = pack[1] > 8000, b = $('#bBoot');
  b.classList.toggle('on', cap === 1 || cap === 2); b.setAttribute('aria-label', cap ? 'stop recording' : 'record'); b.dataset.t = cap === 1 || cap === 2 ? 'stop' : 'record';
  if (cap !== lastCap) {
    const rec = cap === 1 || cap === 2; sound.hush = rec; if (sound.master) sound.master.gain.setTargetAtTime(rec ? 0 : .8, sound.ctx.currentTime, .02);   // the whole page hushes, like the watch does
    if (lastCap && !rec && ears.forWatch) { ears.forWatch = false; ears.stop(); }
    lastCap = cap;
  }
  const key = scene + cap * 8 + tape * 64 + (raw && scene === 2) * 128;
  if (key === lastKey) return; lastKey = key;
  $$('[data-scene]').forEach(q => q.setAttribute('aria-pressed', String(+q.dataset.scene === scene)));
  if (talking && performance.now() > mum) say(cap === 3 ? 'folding it up' : cap ? 'recording' : ['drift', 'grain', 'mangle', 'scrap'][scene]); seen.scene = scene; seen.tape = tape;
}

export const seen = { scene: 0, tape: false, get talking() { return talking; } };

// --- sound ---
export function wake() {
  if (!sound.ctx && window.AudioContext) {
    const c = sound.ctx = new AudioContext({ latencyHint: 'interactive' }), m = sound.master = c.createGain(), k = c.createDynamicsCompressor();
    sound.play = c.createGain(); sound.play.gain.value = (sound.level / .8) ** 2; sound.play.connect(m); m.gain.value = .8; k.threshold.value = -9; k.ratio.value = 12; k.attack.value = .003; k.release.value = .12; m.connect(k);
    const half = c.createGain(), soft = c.createWaveShaper(); half.gain.value = .5; soft.curve = Float32Array.from({ length: 2049 }, (_, i) => .95 * Math.tanh((i / 1024 - 1) * 2));   // however many lumps jam, it never clips
    k.connect(half); half.connect(soft); soft.connect(c.destination);
  }
  if (sound.ctx && sound.ctx.state !== 'running' && !document.hidden) sound.ctx.resume();
  return sound.ctx;
}
document.addEventListener('visibilitychange', () => { if (sound.ctx) document.hidden ? sound.ctx.suspend() : sound.ctx.resume(); });
export function power() {
  const c = wake(); if (node) return Promise.resolve(node);
  return starting ||= (async () => {
    if (!c || !window.AudioWorkletNode) throw new Error('no audio worklet');
    await c.audioWorklet.addModule('worklet.js');
    const n = new AudioWorkletNode(c, 'spacecrud', { numberOfInputs: 1, outputChannelCount: [2], processorOptions: { wasm: bytes, seed } });
    n.onprocessorerror = () => { say('oops. reload the page.'); sign(['shake'], 4000, 'no'); };
    n.port.onmessage = ({ data }) => { pack.set(data.status); x.sim_set_status(); if (data.peaks) { new Uint8Array(x.memory.buffer, x.sim_peaks(), data.peaks.length).set(data.peaks); if (ate) { say('it ate ' + ate); ate = ''; mum = performance.now() + 2500; } } };
    vol = c.createGain(); vol.gain.value = 0; n.connect(vol); vol.connect(sound.master); node = n;
    n.port.postMessage({ demo: !ears.on }); n.port.postMessage({ controls: controls() });
    return n;
  })().catch(e => { starting = null; console.warn(e); return null; });
}
// The watch keeps quiet until you touch it.
export async function talk(on) {
  talking = on; $('#bSound').setAttribute('aria-pressed', String(on)); icon($('#bSound'), on ? 'pause' : 'play'); $('#bSound').dataset.t = on ? 'stop' : 'start'; lastKey = -1; if (on) $('#real').pause();
  if (on) await power(); if (vol) vol.gain.setTargetAtTime(talking ? 1 : 0, sound.ctx.currentTime, .08);
}
export const ears = {
  on: false, forWatch: false, level() {}, off() {},
  async start() {
    if (this.on) return true;
    try {
      if (!await power()) return false;
      const s = this.stream = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } });
      this.src = sound.ctx.createMediaStreamSource(s); this.node ||= new AudioWorkletNode(sound.ctx, 'ears', { numberOfOutputs: 0 });
      this.node.port.onmessage = ({ data }) => { if ('heard' in data) { this.got?.(data); this.got = null; } else this.level(data.level); };
      this.src.connect(this.node); this.src.connect(node); node.port.postMessage({ demo: false }); this.on = true;
    } catch (e) { if (!/NotAllowed|NotFound/.test(e.name)) console.warn(e); } return this.on;
  },
  stop() { if (!this.on) return; this.on = this.forWatch = false; this.src.disconnect(); this.stream.getTracks().forEach(t => t.stop()); this.node.port.postMessage('forget'); node.port.postMessage({ demo: true }); this.off(); },
  grab() { return new Promise(r => { this.got = r; this.node.port.postMessage('grab'); }); },
};
// Drop a lump on the watch and it eats it: the sound becomes its tape.
export async function feed(l) {
  watch.classList.add('chew'); setTimeout(() => watch.classList.remove('chew'), 900); thump('keep'); unforce(); if (!await power()) return false;
  const n = Math.floor(l.buf.length * 32000 / l.rate), one = new Int16Array(n), src = l.back ? Float32Array.from(l.buf).reverse() : l.buf;
  for (let i = 0; i < n; ++i) { const t = i * l.rate / 32000, k = Math.floor(t), a = src[k] || 0; one[i] = Math.max(-1, Math.min(1, a + ((src[k + 1] || 0) - a) * (t - k))) * 32000; }
  const gap = n + 4000, times = Math.max(1, Math.ceil(96000 / gap)), tape = new Int16Array(Math.min(320000, gap * times)); for (let i = 0; i < times; ++i) if (i * gap < tape.length) tape.set(one.subarray(0, tape.length - i * gap), i * gap);
  x.sim_set(0, 2); x.sim_set(1, 1);   // straight to Mangle's raw tape: the sound, just as it is
  x.sim_get_status(); if (pack[0] === 1 || pack[0] === 2) { x.sim_set(5, 0); node.port.postMessage({ controls: controls() }); }   // busy recording: stop first, then eat
  node.port.postMessage({ tape }); ate = l.name; talk(true); goWatch();
}

// --- hands ---
function hands() {
  const at = e => { const r = glass.getBoundingClientRect(); hand.x = Math.max(0, Math.min(PW - 1, (e.clientX - r.left) / r.width * PW)); hand.y = Math.max(0, Math.min(PH - 1, (e.clientY - r.top) / r.height * PH)); };
  let finger = null;
  glass.addEventListener('pointerdown', e => { if (finger !== null) return; finger = e.pointerId; try { glass.setPointerCapture(finger); } catch {} at(e); hand.down = true; unforce(); talk(true); e.preventDefault(); glass.focus({ preventScroll: true }); });
  glass.addEventListener('pointermove', e => { if (e.pointerId === finger) at(e); });
  for (const n of ['pointerup', 'pointercancel']) glass.addEventListener(n, e => { if (e.pointerId === finger) { finger = null; hand.down = false; wake(); } });
  // Side buttons. Press BOOT and drag onto the glass for volume, as a thumb and finger would.
  const side = (el, name) => {
    let id = null, over = false;
    const press = () => { hand[name] = true; thump('tap'); el.classList.add('down'); unforce(); talk(true); }, off = () => { hand[name] = false; el.classList.remove('down'); if (over) { over = false; hand.down = false; } };
    el.addEventListener('pointerdown', e => { id = e.pointerId; try { el.setPointerCapture(id); } catch {} press(); e.preventDefault(); });
    el.addEventListener('pointermove', e => { if (e.pointerId !== id || name !== 'boot') return; const r = glass.getBoundingClientRect();
      if (over || (e.clientX > r.left && e.clientX < r.right - 4 && e.clientY > r.top && e.clientY < r.bottom)) { over = true; at(e); hand.down = true; } });
    for (const n of ['pointerup', 'pointercancel']) el.addEventListener(n, e => { if (e.pointerId === id) { id = null; off(); } });
    el.addEventListener('keydown', e => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { press(); e.preventDefault(); } });
    el.addEventListener('keyup', e => { if (e.key === ' ' || e.key === 'Enter') { off(); e.preventDefault(); } });
    el.addEventListener('blur', off);
  };
  for (const q of ['#bBoot', '#sBoot']) side($(q), 'boot'); for (const q of ['#bPwr', '#sPwr']) side($(q), 'pwr');
  const tilt = { ArrowLeft: ['ax', -.5], ArrowRight: ['ax', .5], ArrowUp: ['ay', -.5], ArrowDown: ['ay', .5] };
  addEventListener('keydown', e => { if (document.activeElement !== glass || e.metaKey || e.ctrlKey || e.altKey) return; const k = e.key.toLowerCase();
    if ((k === 'r' || k === 'n') && !e.repeat) { hand[k === 'r' ? 'boot' : 'pwr'] = true; unforce(); talk(true); } if (tilt[e.key]) { hand[tilt[e.key][0]] = tilt[e.key][1]; e.preventDefault(); } });
  addEventListener('keyup', e => { const k = e.key.toLowerCase(); if (k === 'r') hand.boot = false; if (k === 'n') hand.pwr = false; if (tilt[e.key]) hand[tilt[e.key][0]] = 0; });
  addEventListener('blur', () => { hand.boot = hand.pwr = hand.down = false; hand.ax = hand.ay = 0; });
  const pad = $('#pad'), dot = $('#pad i'), lean = (u, v) => { hand.ax = u * .62; hand.ay = v * .62; dot.style.transform = `translate(${u * 16}px, ${v * 16}px)`; };
  let pid = null; const c = v => Math.max(-1, Math.min(1, v)), move = e => { const r = pad.getBoundingClientRect(); lean(c((e.clientX - r.left) / r.width * 2 - 1), c((e.clientY - r.top) / r.height * 2 - 1)); };
  pad.addEventListener('pointerdown', e => { pid = e.pointerId; try { pad.setPointerCapture(pid); } catch {} move(e); talk(true); e.preventDefault(); });
  pad.addEventListener('pointermove', e => { if (e.pointerId === pid) move(e); });
  for (const n of ['pointerup', 'pointercancel']) pad.addEventListener(n, () => { pid = null; lean(0, 0); });
  const bMotion = $('#bMotion'); if (window.DeviceMotionEvent && matchMedia('(pointer: coarse)').matches) bMotion.hidden = false;
  bMotion.addEventListener('click', async () => {
    try { if (DeviceMotionEvent.requestPermission && await DeviceMotionEvent.requestPermission() !== 'granted') throw 0; } catch { bMotion.hidden = true; return sign(['lean'], 1500, 'no'); }
    addEventListener('devicemotion', e => { const a = e.accelerationIncludingGravity; if (!a || a.x === null || pid !== null) return; hand.ax = a.x / 9.81; hand.ay = -a.y / 9.81; hand.az = a.z / 9.81; });
    bMotion.hidden = true; $('.row').classList.add('leaning'); sign(['lean', 'shake'], 2400);
  });
  $('#bShake').addEventListener('click', () => { talk(true); thump('wreck'); let n = 0; const j = setInterval(() => { hand.ax = n % 2 ? 2.6 : -2.6; if (++n > 14) { clearInterval(j); hand.ax = 0; } }, 26); if (!calm) { watch.classList.add('shake'); setTimeout(() => watch.classList.remove('shake'), 450); } });
  $('#bSound').addEventListener('click', () => talk(!talking));
}
// --- every face, on demand ---
let forceT = 0;
function unforce() { clearTimeout(forceT); x.sim_force(0); }
function hold(f, ms) { x.sim_force(f); forceT = setTimeout(unforce, ms); }
const show = {
  title: () => { x.sim_set(0, 0); hold(3, 4000); }, hint: () => { x.sim_set(0, 0); hold(4, 5000); }, volume: () => hold(2, 4000), weaving: () => hold(1, 3000), notape: () => { x.sim_set(0, 1); hold(5, 5000); },
  drift: () => x.sim_set(0, 0), grain: () => x.sim_set(0, 1), mangle: () => { x.sim_set(0, 2); x.sim_set(1, 0); }, raw: () => { x.sim_set(0, 2); x.sim_set(1, 1); },
  scrap: () => { x.sim_set(0, 3); x.sim_set(2, 0); x.sim_set(3, 1); }, texture: () => { x.sim_set(0, 3); x.sim_set(2, 1); x.sim_set(3, 0); },
  record: () => x.sim_set(4, 0),
};
function pickers() {
  $$('[data-scene]').forEach(b => b.addEventListener('click', () => { unforce(); x.sim_set(0, +b.dataset.scene); talk(true); thump('tap'); }));
  $$('[data-show]').forEach(b => b.addEventListener('click', () => { unforce(); goWatch(); talk(true); show[b.dataset.show](); }));
}
export function goWatch() { location.hash = innerWidth < 900 ? '#watch' : '#playground'; }

// --- explainers: real firmware code, one slider each, and you hear it as you slide ---
let heardAt = 0;
function hear(data, hz, cycles = 1) {                      // one loop of it, short and soft
  const now = performance.now(); if (now - heardAt < 110) return; const c = wake(); if (!c || sound.hush) return; heardAt = now;
  const b = c.createBuffer(1, data.length, 32000), s = c.createBufferSource(), g = c.createGain(), t = c.currentTime; b.getChannelData(0).set(data);
  s.buffer = b; s.loop = true; s.playbackRate.value = hz * data.length / cycles / 32000; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(.16, t + .02); g.gain.linearRampToValueAtTime(0, t + .34);
  s.connect(g); g.connect(sound.play); s.start(t); s.stop(t + .36); s.onended = () => g.disconnect();
}
export function explainers() {
  const trace = (c, data, col, mid = .5) => { const g = c.getContext('2d'), w = c.width, h = c.height; g.fillStyle = col;
    let py = null; for (let i = 0; i < w; ++i) { const y = Math.round(h * mid - data[Math.floor(i * data.length / w)] * h * .42), a = py === null ? y : Math.min(y, py), b = py === null ? y : Math.max(y, py); g.fillRect(i, a - 1, 1, b - a + 3); py = y; } };
  const clear = c => { const g = c.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, c.width, c.height); g.fillStyle = '#cfe1f4'; g.fillRect(0, c.height >> 1, c.width, 1); };
  const floats = (p, n) => new Float32Array(x.memory.buffer, p, n), slide = (els, f) => els.forEach(e => { e.addEventListener('input', () => { f(true); thump('tick'); }); });
  // A wiggle, and the numbers that stand for it
  const dots = $('#xDots'), dd = loud => {
    const c = $('#cDots'), n = Math.round(4 * 16 ** +dots.value), smooth = Float32Array.from({ length: 400 }, (_, i) => .8 * Math.sin(i / 400 * 6.2832) + .18 * Math.sin(i / 400 * 18.85 + 1)), step = smooth.map((_, i) => smooth[Math.floor(Math.floor(i / 400 * n) * 400 / n)]);
    clear(c); trace(c, smooth, '#a9c8ea'); trace(c, step, '#14306b'); const g = c.getContext('2d'); g.fillStyle = '#d4085a'; for (let i = 0; i < n; ++i) g.fillRect(Math.round(i * 400 / n) - 3, Math.round(c.height * (.5 - .42 * smooth[Math.floor(i * 400 / n)])) - 3, 7, 7);
    $('#oDots').textContent = n; if (loud) hear(step, 110);
  }; slide([dots], dd); dd();
  const wt = $('#xWave'), dw = loud => { const d = floats(x.sim_wave(+wt.value, 400), 400); clear($('#cWave')); trace($('#cWave'), d, '#d4085a'); if (loud) hear(d, 165); }; slide([wt], dw); dw();
  const cr = $('#xCrush'), dr = $('#xDrive');
  const dm = loud => { const c = $('#cMangle'), d = floats(x.sim_mangle(+cr.value, +dr.value, 400), 400); clear(c); trace(c, Array.from({ length: 400 }, (_, i) => .6 * Math.sin(i / 400 * 8 * Math.PI)), '#a9c8ea'); trace(c, d, '#d4085a'); if (loud) hear(d, 165, 4); }; slide([cr, dr], dm); dm();
  // Grains, out of a real Synthfarm sound
  const gc = $('#cGrain'), gp = $('#xPos'), gd = $('#xDens'); let tape = floats(x.sim_tape(400), 400).slice(), real = null, gs = [], gw = 0, playUntil = 0;
  sounds('start').then(a => { real = a.find(q => q.kind === 'hen') || a[0]; const b = real.buf; tape = Float32Array.from({ length: 400 }, (_, i) => b[Math.floor(i * b.length / 400)] * 1.6); if (calm) dg(); }).catch(() => {});
  const crumb = u => { const c = wake(); if (!c || !real || sound.hush) return; const b = c.createBuffer(1, real.buf.length, real.rate), s = c.createBufferSource(), g = c.createGain(), t = c.currentTime; b.getChannelData(0).set(real.buf); s.buffer = b; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(.3, t + .03); g.gain.linearRampToValueAtTime(0, t + .09); s.connect(g); g.connect(sound.play); s.start(t, Math.max(0, Math.min(real.buf.length / real.rate - .1, u * real.buf.length / real.rate)), .1); s.onended = () => g.disconnect(); };
  const dg = () => {
    const g = gc.getContext('2d'), w = gc.width, h = gc.height; g.fillStyle = '#fff'; g.fillRect(0, 0, w, h);
    g.fillStyle = '#a9c8ea'; for (let i = 0; i < w; ++i) { const a = Math.abs(tape[Math.floor(i * 400 / w)]) * h * .3; g.fillRect(i, h * .68 - a, 1, a * 2 + 1); }
    const den = 4 + 36 * gd.value ** 2; gw -= .04 * den;
    if (gw < 0 && gs.length < 16) { gw = .5 + Math.random(); const q = { x: Math.max(10, Math.min(w - 34, (+gp.value + (Math.random() - .5) * .1) * w)), l: 8 + Math.random() * 18, a: 0, n: 2 + Math.random() * 8 }; gs.push(q); if (performance.now() < playUntil) crumb(q.x / w); }
    gs = gs.filter(q => ++q.a < q.n + 8);
    for (const q of gs) { const u = q.a / (q.n + 8), am = .5 - .5 * Math.cos(2 * Math.PI * u); g.fillStyle = am > .6 ? '#d4085a' : am > .3 ? '#f6599a' : '#ffb3d1'; g.fillRect(q.x, h * .68 - 34 * am - 4, q.l, 4); g.globalAlpha = am; for (let i = 0; i < q.l; ++i) { const t = Math.abs(tape[Math.floor((q.x + i) * 400 / w)]) * h * .3; g.fillRect(q.x + i, h * .68 - t, 1, t * 2 + 1); } g.globalAlpha = 1; }
  };
  for (const e of [gp, gd]) e.addEventListener('input', () => { playUntil = performance.now() + 700; wake(); thump('tick'); if (calm) { dg(); crumb(+gp.value); } });
  if (calm) for (let i = 0; i < 30; ++i) dg();
  else { let vis = false; new IntersectionObserver(e => { vis = e[0].isIntersecting; }).observe(gc); setInterval(() => vis && !document.hidden && dg(), 40); }
  // Two brains: sound is due every 2 ms, pictures whenever
  const lane = (c, period, busy, col, t) => { const g = c.getContext('2d'), w = c.width, px = w / 40; g.fillStyle = '#e6f0fb'; g.fillRect(0, 0, w, 24); for (let k = Math.floor(t / period); k * period < t + 40; ++k) { const r = ((k * 7919) % 13) / 13; g.fillStyle = col; g.fillRect(Math.round((k * period - t) * px), 4, Math.max(2, Math.round(period * (busy[0] + (busy[1] - busy[0]) * r) * px)), 16); } };
  const lanes = t => { lane($('#cLane0'), 2, [.05, .35], '#d4085a', t); lane($('#cLane1'), 33, [.5, .8], '#14306b', t); }; lanes(0);
  if (!calm) setInterval(() => !document.hidden && $('#p-brain').classList.contains('on') && $('#inside').classList.contains('open') && lanes(performance.now() / 120), 40);
  // The kit
  const kc = $('#cKit'), kg = kc.getContext('2d'), ki = kg.createImageData(100, 60), kv = $('#xKit'); let part = 2;
  const dk = () => blit(x.sim_part(part, +kv.value), kg, ki, 100, 60, W);
  kv.addEventListener('input', () => { dk(); thump('tick'); });
  $$('[data-part]').forEach(b => { const g = $('canvas', b).getContext('2d'); blit(x.sim_part(+b.dataset.part, .4), g, g.createImageData(100, 60), 100, 60, W); b.addEventListener('click', () => { part = +b.dataset.part; $$('[data-part]').forEach(q => q.setAttribute('aria-pressed', String(q === b))); dk(); thump('tap'); }); });
  dk();
}

// --- credits, from credits.json ---
export async function credits() {
  const c = await (await fetch('credits.json')).json(), list = $('#people'), web = u => { try { const l = new URL(u); return /^https?:$/.test(l.protocol) ? l.href : null; } catch { return null; } };
  const real = (c.people || []).filter(p => !p.example && p.name);
  for (const p of real) { const li = document.createElement('li'), u = web(p.url), a = document.createElement(u ? 'a' : 'span'); a.textContent = p.name; if (u) { a.href = u; a.rel = 'noopener'; } li.append(a); list.append(li); }
  list.hidden = !real.length; $('#soon').hidden = real.length > 0;
  const by = web(c.by?.url); if (c.by?.name) $('#by').textContent = c.by.name; if (by) { $('#by').href = by; $('#by').rel = 'noopener'; }
  const src = web(c.links?.source); $$('[data-source]').forEach(a => { if (src) { a.href = src; a.hidden = false; } });
  if (src) { $('[data-clone]').textContent = `git clone ${src}`; $('#clone').hidden = false; $('#noclone').hidden = true; }
}
