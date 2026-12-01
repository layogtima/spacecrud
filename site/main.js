// SPDX-License-Identifier: GPL-3.0-only
// One playground, and drawers that slide over it.
import { icon } from './icons.js';
import { $, $$, say, load, credits, talk, sound, seen, ears } from './sim.js';
import { begin, peek, redraw, cardAt } from './ground.js';
import { Lump, sounds, attic } from './lumps.js';
import { coach } from './coach.js';
const places = ['playground', 'watch', 'inside', 'make', 'about', 'film'], narrow = matchMedia('(max-width: 899px)');
function go() {
  let at = location.hash.slice(1); if (at === 'us') at = 'about'; if (!places.includes(at)) at = 'playground'; if (at === 'watch' && !narrow.matches) at = 'playground';
  const was = document.body.dataset.at; document.body.dataset.at = at;
  $$('.nav a').forEach(a => a.hash === '#' + at ? a.setAttribute('aria-current', 'page') : a.removeAttribute('aria-current'));
  $$('.drawer').forEach(d => { const on = d.id === at; d.inert = !on; d.classList.toggle('open', on); if (on) d.scrollTop = 0; });
  $('#watchdeck').inert = narrow.matches && at !== 'watch'; $('.tools').inert = at !== 'playground'; $('#glass').tabIndex = narrow.matches && at !== 'watch' ? -1 : 0;
  if (narrow.matches && was === 'watch' && at !== 'watch') talk(false);
  $('#theatre').classList.toggle('open', at === 'film'); $('#theatre').inert = at !== 'film'; if (at !== 'film') $('#real').pause(); else if (was !== 'film') $('#real').play().catch(() => {});
  scrollTo(0, 0); redraw();
}
addEventListener('hashchange', go); narrow.addEventListener('change', go);
addEventListener('keydown', e => { if (e.key === 'Escape') close(); });
function close() { if (document.body.dataset.at !== 'playground') location.hash = '#playground'; }
// Press anywhere outside a drawer (or the film) and it shuts
addEventListener('pointerdown', e => { if (['inside', 'make', 'about', 'film'].includes(document.body.dataset.at) && !e.target.closest?.('.drawer, .frame, .nav')) close(); }, true);
addEventListener('dragstart', e => e.preventDefault());
$('#peek').addEventListener('click', () => { location.hash = '#watch'; talk(true); });
$$('.shut').forEach(b => b.addEventListener('click', () => { close(); }));
for (const d of $$('.drawer')) {                       // push it shut with a thumb
  const h = $('.shut', d); let y0 = null; h.addEventListener('pointerdown', e => { y0 = e.clientY; try { h.setPointerCapture(e.pointerId); } catch {} });
  h.addEventListener('pointermove', e => { if (y0 !== null && narrow.matches) d.style.transform = `translateY(${Math.max(0, e.clientY - y0)}px)`; });
  for (const n of ['pointerup', 'pointercancel']) h.addEventListener(n, e => { if (y0 !== null && e.clientY - y0 > 60) close(); y0 = null; d.style.transform = ''; });
}
const tabs = $$('[role=tab]');
const pick = (t, focus) => { tabs.forEach(q => { const on = q === t; q.setAttribute('aria-selected', String(on)); q.tabIndex = on ? 0 : -1; $('#' + q.getAttribute('aria-controls')).classList.toggle('on', on); }); t.scrollIntoView({ block: 'nearest', inline: 'center' }); if (focus) t.focus(); };
tabs.forEach((t, i) => { t.addEventListener('click', () => pick(t)); t.addEventListener('keydown', e => { const d = e.key === 'ArrowRight' ? 1 : e.key === 'ArrowLeft' ? -1 : 0; if (d) { pick(tabs[(i + d + tabs.length) % tabs.length], true); e.preventDefault(); } }); });
pick(tabs[0]);
for (const n of ['blk','maroon','blood','red','orange','yellow','pinkd','crim','pinkh','pink','pinkl','navy','indigo','violet','lilac','bark','olive','tan','sand','cream','greend','green','mint','white']) { const i = document.createElement('i'); i.style.background = `var(--${n})`; $('#swatches').append(i); }
const pitch = $('.pitch'); addEventListener('pointerdown', () => (pitch.classList.add('gone'), document.body.classList.add('started')), { once: true, capture: true });
// The cinema. The film is the loudest thing while it plays
const film = $('#real'), seek = $('#vAt'), face = () => { icon($('#vPlay'), film.paused ? 'play' : 'pause'); $('#vPlay').dataset.t = film.paused ? 'play' : 'pause'; $('#vPlay').setAttribute('aria-label', film.paused ? 'play' : 'pause'); };
const toggle = () => film.paused ? film.play().catch(() => {}) : film.pause(); $('#vPlay').addEventListener('click', toggle); film.addEventListener('click', toggle); $('#vShut').addEventListener('click', close); for (const n of ['play', 'pause', 'ended']) film.addEventListener(n, face);
film.addEventListener('timeupdate', () => { if (film.duration) seek.value = film.currentTime / film.duration; }); seek.addEventListener('input', () => { if (film.duration) film.currentTime = seek.value * film.duration; }); face();
$('#real').addEventListener('play', () => { talk(false); sound.ctx?.suspend(); }); $('#real').addEventListener('pause', () => sound.ctx?.resume());
// The manual: contents, computers, port, copy
$$('.toc a').forEach(a => a.addEventListener('click', e => { e.preventDefault(); const h = $(a.hash); h.tabIndex = -1; h.scrollIntoView({ block: 'start', behavior: 'smooth' }); h.focus({ preventScroll: true }); }));
const os = n => { $$('[data-os]').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.os === n))); $$('[data-for]').forEach(d => { d.hidden = d.dataset.for !== n; }); };
$$('[data-os]').forEach(b => b.addEventListener('click', () => os(b.dataset.os))); os(/win/i.test(navigator.platform) ? 'win' : /linux/i.test(navigator.platform) ? 'linux' : 'mac');
$('#port').addEventListener('input', e => $$('.cmd var').forEach(v => { v.textContent = e.target.value.trim() || 'PORT'; })); $('#port').addEventListener('focus', e => e.target.select());
$$('.copy').forEach(b => b.addEventListener('click', async () => { try { await navigator.clipboard.writeText($('code', b.parentNode).innerText.trim()); icon(b, 'tick'); setTimeout(() => icon(b, 'copy'), 1400); } catch { getSelection().selectAllChildren($('code', b.parentNode)); } }));
begin(); go(); coach(peek);
credits().catch(e => console.warn('credits', e));
load().catch(e => { document.documentElement.classList.add('nosim'); console.warn(e); });
window.spacecrud = { peek, card: cardAt, Lump, sounds, attic, seen, ears };
