// SPDX-License-Identifier: GPL-3.0-only
// A sound goes in, a lump comes out. The outline is the loudness, walked once around.
// Rough sounds make rough lumps. Sudden moments leave craters. Shadows are blue, never grey.
const css = getComputedStyle(document.documentElement), hex = n => { const h = css.getPropertyValue('--' + n).trim() || '#000000'; return [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16)); };
const u32 = ([r, g, b], a = 255) => (a << 24 | b << 16 | g << 8 | r) >>> 0;
const RAMPS = [['bark', 'olive', 'tan', 'sand', 'cream'], ['pinkd', 'crim', 'pinkh', 'pink', 'pinkl'], ['navy', 'indigo', 'violet', 'lilac', 'cream'],
  ['maroon', 'blood', 'red', 'orange', 'yellow'], ['greend', 'green', 'green', 'mint', 'white']].map(r => r.map(n => u32(hex(n))));
const SHADOW = u32([0x9f, 0xc3, 0xee]), SPOON = u32([0xff, 0xff, 0xf5]), BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
const DAYS = ['sunday', 'monday', 'tuesday', 'wednesday', 'thursday', 'friday', 'saturday'];
export const rng = s => () => { s |= 0; s = s + 0x6D2B79F5 | 0; let t = Math.imul(s ^ s >>> 15, 1 | s); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
let born = 0;

export class Lump {
  constructor(buf, rate, o = {}) {
    this.id = ++born; this.buf = buf; this.rate = rate; this.kind = o.kind || 'star'; this.back = !!o.back; this.x = o.x ?? .5; this.y = o.y ?? .5; this.hop = 0; this.fall = 0; this.cache = new Map();
    const r = this.rnd = rng(this.id * 7919 + 11), n = buf.length; this.secs = n / rate;
    // Loudness, 64 steps, joined at the seam so the outline closes.
    let env = Array.from({ length: 64 }, (_, i) => { let s = 0, a = Math.floor(i * n / 64), b = Math.max(a + 1, Math.floor((i + 1) * n / 64)); for (let j = a; j < b; j += 2) s += buf[j] * buf[j]; return Math.sqrt(s * 2 / (b - a)); });
    const pk = Math.max(1e-6, ...env); env = env.map(v => Math.sqrt(v / pk)); for (let i = 56; i < 64; ++i) env[i] += (env[0] - env[i]) * (i - 55) / 9;
    let zc = 0, hf = 0, e = 1e-9; for (let i = 1; i < n; ++i) { zc += (buf[i] >= 0) !== (buf[i - 1] >= 0); hf += (buf[i] - buf[i - 1]) ** 2; e += buf[i] ** 2; }
    this.bright = Math.min(1, zc / n * rate / 7000); this.rough = Math.min(1, Math.sqrt(hf / e) * 1.1);
    let on = 0; this.craters = []; for (let i = 1; i < 64; ++i) if (env[i] - env[i - 1] > .22 && on++ < 4) this.crater(r);
    if (!this.craters.length && r() < .7) this.crater(r); this.hits = on;
    this.mass = (.72 + .34 * Math.min(1, this.secs / 1.2)) * (o.mass || 1);
    this.ramp = RAMPS[o.ramp ?? Math.min(4, Math.floor(this.bright * 5.2))];
    this.name = o.name || this.christen();
    if (!o.kind) this.kind = this.bright > .62 ? 'crackle' : this.secs < .22 ? 'snap' : this.bright < .1 && this.secs > .4 ? 'hum' : 'star';
    const spike = this.rough * .20, ph = r() * 7;
    this.out = Float32Array.from({ length: 256 }, (_, i) => { const t = i / 4, a = Math.floor(t) % 64, f = t - Math.floor(t), v = env[a] + (env[(a + 1) % 64] - env[a]) * f;
      return .74 + .26 * v + .05 * Math.sin(i / 256 * Math.PI * 4 + ph) + spike * (Math.sin(i * .6 + ph) * .5 + Math.sin(i * 1.7 + ph * 3) * .5); });
    const m = Math.max(...this.out); this.out = this.out.map(v => v / m); this.grid = Float32Array.from({ length: 32 * 32 }, () => r() - .5);
  }
  crater(r) { const a = r() * 6.28, d = r() * .55; this.craters.push([Math.cos(a) * d, Math.sin(a) * d * .9, .15 + r() * .17]); }
  christen() { return this.secs < .22 ? 'a snap' : this.hits > 2 ? 'a racket' : this.bright < .12 ? 'a hum' : this.bright > .62 ? 'a hiss' : 'a sound'; }
  edge(dx, dy) { return this.out[Math.floor((Math.atan2(dy, dx) / 6.283185 + 1) * 256) & 255]; }
  bump(x, y) { const i = Math.floor(x), j = Math.floor(y), u = x - i, v = y - j, g = (a, b) => this.grid[(b & 31) * 32 + (a & 31)]; return (g(i, j) * (1 - u) + g(i + 1, j) * u) * (1 - v) + (g(i, j + 1) * (1 - u) + g(i + 1, j + 1) * u) * v; }
  // Pictures for a given radius, in big pixels. Drawn once per size and kept.
  look(R) {
    R = Math.max(4, Math.round(R)); let c = this.cache.get(R); if (c) return c;
    const S = R * 2 + 3, o = R + 1, body = make(S, S), sw = Math.ceil(R * 3.6), sh = Math.ceil(R * .95), shade = make(sw, sh), flip = this.back ? -1 : 1;
    const L = [-.58 * flip, -.62, .53], f = 5.5, k = .3 + this.rough * 1.5, h = (x, y) => this.bump(x * f + 9, y * f + 9) + .5 * this.bump(x * f * 2.1 + 3, y * f * 2.1);
    for (let y = 0; y < S; ++y) for (let x = 0; x < S; ++x) {
      const dx = (x - o) / R, dy = (y - o) / R, d = Math.hypot(dx, dy), q = d / this.edge(dx, dy); if (q > 1) continue;
      let nz = Math.sqrt(1 - q * q * .96), nx = d ? dx / d * q : 0, ny = d ? dy / d * q : 0, rim = 0;
      const b0 = h(dx, dy); nx -= (h(dx + .05, dy) - b0) / .05 * k * .11; ny -= (h(dx, dy + .05) - b0) / .05 * k * .11;
      for (const [cx, cy, cr] of this.craters) { const ux = (dx - cx) / cr, uy = (dy - cy) / cr, cd = Math.hypot(ux, uy); if (cd < 1) { nx -= ux * 1.0; ny -= uy * 1.0; if (cd > .78) rim = .16; } }
      const n = Math.hypot(nx, ny, nz), l = (nx * L[0] + ny * L[1] + nz * L[2]) / n + rim, t = l * 4.1 + .55 + (BAYER[(y & 3) * 4 + (x & 3)] / 16 - .47) * .95;
      body.d[y * S + x] = this.ramp[q > 1 - 1.1 / R && l < .5 ? 0 : t < 0 ? 0 : t > 4.99 ? 4 : t | 0];
    }
    if (R >= 27 && this.craters.length) this.spoon(body, S, o, R);
    for (let y = 0; y < sh; ++y) for (let x = 0; x < sw; ++x) {                  // the outline, laid on the ground
      const up = y / sh * 1.9 * R, dx = x - R - up * .82; if (Math.hypot(dx, (R * .82 - up)) <= R * this.edge(dx, R * .82 - up) && (R * .82 - up) > -R) shade.d[y * sw + (flip > 0 ? x : sw - 1 - x)] = SHADOW;
    }
    c = { R, o, body: body.done(), shade: shade.done(), sx: flip > 0 ? -R : R - sw, sy: Math.round(R * .62) };
    if (this.cache.size > 24) this.cache.clear(); this.cache.set(R, c); return c;
  }
  spoon(b, S, o, R) {                                                           // come close enough and there it is
    const [cx, cy] = this.craters[0], X = Math.round(o + cx * R), Y = Math.round(o + cy * R);
    ['.##.', '####', '####', '.##.', '.#..', '.#..', '.#..'].forEach((r, j) => [...r].forEach((c, i) => { if (c === '#') b.d[(Y + j - 3) * S + X + i - 2] = SPOON; }));
  }
  voice(ctx) {                                                                  // once, with soft ends
    if (this.audio) return this.audio;
    const a = ctx.createBuffer(1, this.buf.length, this.rate), d = a.getChannelData(0); d.set(this.buf); if (this.back) d.reverse();
    const k = Math.min(200, d.length >> 2); for (let i = 0; i < k; ++i) { d[i] *= i / k; d[d.length - 1 - i] *= i / k; }
    return this.audio = a;
  }
}
function make(w, h) {
  const c = document.createElement('canvas'); c.width = w; c.height = h; const g = c.getContext('2d'), im = g.createImageData(w, h);
  return { d: new Uint32Array(im.data.buffer), done() { g.putImageData(im, 0, 0); return c; } };
}

// Real sounds, recorded at Synthfarm 2026 and cut by tools/samples.py. One small MP3 holds many; a tick near the start says where zero is.
const shelf = {};
export const sounds = name => shelf[name] ||= (async () => {
  const get = async u => { const r = await fetch(u); if (!r.ok) throw new Error(u + ' ' + r.status); return r; };
  const [info, bytes] = await Promise.all([get('sounds/sounds.json').then(r => r.json()), get(`sounds/${name}.mp3`).then(r => r.arrayBuffer())]);
  const d = (await new OfflineAudioContext(1, 1, 32000).decodeAudioData(bytes)).getChannelData(0); let t = 0; for (let i = 0; i < 8000; ++i) if (Math.abs(d[i]) > Math.abs(d[t])) t = i;
  return info[name].map(c => { const a = t + Math.round(c.at * 32000); return { name: c.kind, pad: c.pad, kind: c.kind, back: c.back, rate: 32000, buf: d.slice(a, a + Math.round(c.len * 32000)) }; });
})().catch(e => { delete shelf[name]; throw e; });

// If those can't be fetched: ten made from scratch.
export function attic() {
  const R = 32000, TAU = Math.PI * 2, mk = (s, f) => { const r = rng(Math.round(s * 1e4) + 3), n = s * R | 0, o = new Float32Array(n); let a = 0, b = 0; const st = { r, lp: (x, k) => a += (x - a) * k, lp2: (x, k) => b += (x - b) * k };
    for (let i = 0; i < n; ++i) o[i] = f(i / R, st, i / n, i); const pk = o.reduce((m, v) => Math.max(m, Math.abs(v)), 1e-6); return o.map(v => v / pk * .8); };
  const win = u => Math.min(1, u * 14, (1 - u) * 5), say = (t, hz, f1, f2) => { let s = 0; for (let h = 1; h < 16; ++h) { const f = hz * h; s += (Math.exp(-(((f - f1) / 170) ** 2)) + .5 * Math.exp(-(((f - f2) / 260) ** 2)) + .04) / Math.sqrt(h) * Math.sin(TAU * h * t); } return s; };
  let ph = 0; const run = hz => (ph += hz / R) % 1;
  return [
    ['a spoon', mk(1.1, t => Math.exp(-t * 4) * (Math.sin(TAU * 1870 * t) + .6 * Math.sin(TAU * 3240 * t) * Math.exp(-t * 4) + .4 * Math.sin(TAU * 5130 * t) * Math.exp(-t * 9))), 4],
    ['the fridge', mk(1.8, (t, s, u) => win(u) * (.7 + .3 * Math.sin(TAU * 7 * t)) * [1, 2, 3, 4, 6].reduce((a, h) => a + Math.sin(TAU * 98 * h * t) / h, 0)), 2],
    ['pressure cooker', mk(1.3, (t, s, u) => { const n = s.r() * 2 - 1, f = 1700 + 900 * Math.min(1, t * 2) + 60 * s.lp(n, .01) * 40; return win(u) * (.8 * Math.sin(TAU * run(f)) + .5 * n); }), 3],
    ['a goat', mk(.95, (t, s, u) => win(u) * (.6 + .4 * Math.sin(TAU * 9.5 * t)) * say(run(290 + 45 * Math.sin(TAU * 9.5 * t) - 40 * u), 290, 780, 1900)), 0],
    ['an uncle, sawing', mk(1.2, (t, s) => { const n = s.r() * 2 - 1, k = (t * 3.3) % 1; return (n - s.lp(n, k < .5 ? .35 : .2)) * Math.sin(Math.PI * k) ** .6 * (k < .5 ? 1 : .6); }), 0],
    ['toast', mk(.5, (t, s) => (s.r() < .006 ? 1 : 0) * (s.r() * 2 - 1) * 3 + s.lp(s.r() * 2 - 1, .5) * .5 * Math.exp(-t * 9)), 0],
    ['the second toast', mk(.3, (t, s) => (s.r() < .012 ? 1 : 0) * (s.r() * 2 - 1) * 3 + s.lp(s.r() * 2 - 1, .4) * .6 * Math.exp(-t * 14)), 0],
    ['my sister', mk(1.1, (t, s, u) => { const hz = 262 + 90 * Math.sin(Math.PI * u); return win(u) * say(run(hz), hz, 420 + 420 * u, 1900 - 700 * u); }), 1, true],
    ['a pencil', mk(.28, (t, s, u) => { const n = s.r() * 2 - 1; return (s.lp(n, .6) - s.lp2(n, .15)) * win(u) * (.5 + .5 * Math.abs(Math.sin(TAU * 11 * t))); }), 3],
    ['the moon', mk(1.6, (t, s) => Math.exp(-t * 2.6) * (Math.sin(TAU * (62 * t + 10 * (1 - Math.exp(-t * 9)))) + .8 * s.lp(s.r() * 2 - 1, .06) * Math.exp(-t * 3) * 4)), 2],
  ].map(([name, buf, ramp, back], i) => ({ name, buf, rate: R, ramp, back, kind: ['bell', 'hum', 'horn', 'hen', 'scrape', 'crackle', 'crackle', 'star', 'scrape', 'hum'][i] }));
}

// Find the last thing that happened in what the ears remember.
export function lastThing(d, rate) {
  const H = Math.round(rate * .01), n = Math.floor(d.length / H), env = []; let mean = 0; for (const v of d) mean += v; mean /= d.length || 1;
  for (let i = 0; i < n; ++i) { let s = 0; for (let j = 0; j < H; ++j) s += (d[i * H + j] - mean) ** 2; env.push(Math.sqrt(s / H)); }
  if (n < 12) return null;
  const floor = [...env].sort((a, b) => a - b)[Math.floor(n * .2)], pk = Math.max(...env), th = Math.max(floor * 3, pk * .12, .004);
  let b = n - 1; while (b >= 0 && env[b] < th) --b; if (b < 0) return null;
  let a = b, quiet = 0; while (a > 0 && quiet < 25 && b - a < 250) { --a; quiet = env[a] < th ? quiet + 1 : 0; } a += quiet;
  a = Math.max(0, a - 3); b = Math.min(n, b + 6); if (b - a < 5) return null;
  const o = d.slice(a * H, b * H); let m = 1e-6; for (let i = 0; i < o.length; ++i) { o[i] -= mean; m = Math.max(m, Math.abs(o[i])); } for (let i = 0; i < o.length; ++i) o[i] *= .85 / m;
  return o;
}
