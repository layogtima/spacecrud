// SPDX-License-Identifier: GPL-3.0-only
// A ghost hand that shows you, instead of words that tell you. It leaves when you've got it.
import { $, calm, seen } from './sim.js';
import { icon } from './icons.js';
const g = $('#ghost'), done = new Set(), shown = {}; let peek = () => ({ list: [] }), quiet = 0, anim = null, lastScene = -1;
// The little list ticks itself off, then goes away
function tick(k) { const li = $(`[data-step="${k}"]`); if (!li || li.classList.contains('done')) return; li.classList.add('done'); icon(li, 'tick'); if (!$('[data-step]:not(.done)')) setTimeout(() => $('.steps').classList.add('gone'), 2500); }
const stop = () => { anim?.cancel(); anim = null; g.classList.remove('on'); };
export const did = k => { done.add(k); tick(k); if (k === 'keep') done.add('listen'); quiet = performance.now() + 900; stop(); };
const mid = (s, u = .5, v = .5) => { const r = $(s).getBoundingClientRect(); return [r.left + r.width * u, r.top + r.height * v]; };
const lump = () => { const L = peek().list, c = [innerWidth * .4, innerHeight * .5], d = l => Math.hypot(l.p[0] - c[0], l.p[1] - c[1]); return L.length ? L.reduce((a, b) => d(a) < d(b) ? a : b) : null; };
const pair = () => { const L = peek().list; let best = null, bd = 1e9; for (const a of L) for (const b of L) if (a !== b) { const d = Math.hypot(a.p[0] - b.p[0], a.p[1] - b.p[1]) - a.r - b.r; if (d < bd) { bd = d; best = [a, b]; } } return best; };
const steps = [
  ['poke', () => { const l = lump(); return l && [l.p]; }],
  ['drag', () => { const l = lump(); return l && [l.p, [l.p[0] + 50, Math.max(90, l.p[1] - innerHeight * .24)], l.p]; }],
  ['band', () => { const q = pair(); return q && [q[0].p, [q[0].p[0] + (q[1].p[0] - q[0].p[0]) * .7, q[0].p[1] + (q[1].p[1] - q[0].p[1]) * .7]]; }],
  ['listen', () => [mid('#catch')]],
  ['feed', () => { const l = lump(); return l && [l.p, mid('#watch .case')]; }],
  ['bag', () => [mid('#bag')]],
];
const glass = () => { const p = (u, v) => mid('#glass', u, v); return [[p(.25, .6), p(.75, .45), p(.3, .5)], [p(.3, .7), p(.7, .4), p(.3, .7)], [p(.3, .5), p(.7, .35), p(.4, .5)], [p(.5, .36), p(.64, .46), p(.6, .6), p(.42, .62), p(.36, .48)]][seen.scene]; };
function show(pts) {
  g.classList.add('on'); const at = ([x, y], down) => ({ transform: `translate(${Math.round(x - 20)}px, ${Math.round(y - 2)}px) scale(${down ? .86 : 1})` });
  if (calm) { g.style.transform = at(pts[0]).transform; anim = { cancel() {} }; return setTimeout(stop, 1800); }
  const k = [{ ...at([pts[0][0] + 16, pts[0][1] + 40]), opacity: 0 }, { ...at(pts[0]), opacity: 1 }, { ...at(pts[0], true), opacity: 1 }, ...pts.slice(1).map(p => ({ ...at(p, true), opacity: 1 })), { ...at(pts[pts.length - 1]), opacity: 1 }, { ...at(pts[pts.length - 1]), opacity: 0 }];
  anim = g.animate(k, { duration: 900 + pts.length * 450, easing: 'ease-in-out' }); anim.onfinish = () => { anim = null; g.classList.remove('on'); };
}
export function coach(peeker) {
  peek = peeker; quiet = performance.now() + 2200;
  for (const n of ['pointerdown', 'keydown']) addEventListener(n, () => { stop(); quiet = performance.now() + 2600; }, true);
  addEventListener('pointermove', e => { if (e.buttons) quiet = performance.now() + 2600; }, true);
  setInterval(() => {
    const now = performance.now(), at = document.body.dataset.at; if (anim || now < quiet || document.hidden) return;
    if (at === 'watch' || (seen.talking && seen.scene !== lastScene)) {       // on the glass: once or twice for each world
      const k = 'glass' + seen.scene; lastScene = seen.scene; if ((shown[k] = (shown[k] || 0) + 1) <= 2) { quiet = now + 3400; show(glass()); } return;
    }
    if (at !== 'playground') return;
    const s = steps.find(([k]) => !done.has(k) && (shown[k] || 0) < 4); if (!s) return;
    const pts = s[1](); if (pts) { shown[s[0]] = (shown[s[0]] || 0) + 1; quiet = now + 4200; show(pts); }
  }, 300);
}
