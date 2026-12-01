// SPDX-License-Identifier: GPL-3.0-only
// Copies site/credits.json into readme.md, between the two CREDITS markers. Usage: node tools/credits.mjs
import { readFileSync, writeFileSync } from 'node:fs';
const root = new URL('../', import.meta.url).pathname, c = JSON.parse(readFileSync(root + 'site/credits.json', 'utf8'));
const esc = t => String(t).replace(/[\\`*_{}[\]<>|#]/g, '\\$&').replace(/\s+/g, ' ').trim(), okUrl = u => !u || /^https?:\/\/[^\s()<>|]+$/.test(u);
const people = (c.people || []).filter(p => !p.example), all = [c.by || {}, ...people];
const errors = all.flatMap((p, i) => [!p.name && 'has no name', !okUrl(p.url) && 'url must be a full https:// link'].filter(Boolean).map(e => `${i ? `person ${i}` : 'by'} (${p.name || '?'}): ${e}`));
if (errors.length) { console.error(errors.join('\n')); process.exit(1); }
const who = p => p.url ? `[${esc(p.name)}](${p.url})` : esc(p.name);
const body = `Programmed by ${who(c.by)}.\n\nCo-designed and playtested by ${people.length ? people.map(who).join(', ') : 'the Synthfarm 2026 batch (names land here soon)'}.\n`;
const f = root + 'readme.md', s = readFileSync(f, 'utf8'), A = '<!-- CREDITS START -->', B = '<!-- CREDITS END -->';
const i = s.indexOf(A), j = s.indexOf(B); if (i < 0 || j < i) { console.error('readme.md has no CREDITS markers'); process.exit(1); }
writeFileSync(f, s.slice(0, i + A.length) + '\n' + body + s.slice(j)); console.log(`${people.length} people written to readme.md`);
